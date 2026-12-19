// PowerByGPT V5. CPU search labels, fixed game-level holdouts, no clock cutoffs.
#define EINSTEIN_BITS 18
#include "../Hybrid41/aiV41.cpp"
#include <cstdio>
#include <random>
#include <string>
#include <thread>
#include <cassert>
struct Row {
    unsigned char pos[12],side,die,n,split,depth,hard,win,ply;
    float q[6];
};
static_assert(sizeof(Row)==44,"binary row");
void generate(int worker){
    std::mt19937 rng(501923+worker);
    const Tables& t=tables();
    auto f=fopen(("x64/v5data"+std::to_string(worker)+".bin").c_str(),"wb");
    if(!f)std::abort();
    std::vector<Entry> cache(1<<EINSTEIN_BITS);
    Search search(Clock::time_point::max(),t,cache);
    Tree tree(t);
    int labels=0,hard=0;
    for(int game=0;game<4700;game++){
        Board b;
        int cells[]={1,2,3,6,7,11};
        for(int s=0;s<2;s++){
            std::shuffle(cells,cells+6,rng);
            for(int j=0;j<6;j++)b.place(j+6*s,s?26-cells[j]:cells[j],t);
        }
        Row rows[96]={};
        int count=0;
        for(int ply=0;ply<96;ply++){
            int side=ply%2,d=rng()%6;
            Action a[6];
            int n=actions(b,side,d,t,a);
            if(a[0].win||small(b)){
                if(!a[0].win){
                    int k=0;
                    for(int j=1;j<n;j++)if(a[j].x[0]>a[k].x[0])k=j;
                    b.play(a[k].id,a[k].to,t);
                    continue;
                }
                for(int i=0;i<count;i++)rows[i].win=(rows[i].side==side);
                if(fwrite(rows,sizeof(Row),count,f)!=size_t(count))std::abort();
                break;
            }
            Row& row=rows[count++];
            std::copy_n(b.pos,12,row.pos);
            row.side=side;row.die=d;row.n=n;row.ply=ply;
            row.split=game<4550?0:game<4625?1:2;
            Board child[6];
            for(int i=0;i<n;i++){child[i]=b;child[i].play(a[i].id,a[i].to,t);}
            auto score=[&](int depth){
                row.depth=depth;
                for(int i=0;i<n;i++){
                    bool exact=false;
                    row.q[i]=-search.expected(child[i],1-side,depth,exact);
                }
                return int(std::max_element(row.q,row.q+n)-row.q);
            };
            int k=score(2);
            if(n>1 && (rng()%12==0||row.split)){
                // Reset only the index for this short PUCT search. Preserve roll multiplicity.
                tree.used=0;
                std::fill_n(tree.slot.get(),1<<Tree::bits,0);
                Decision& root=tree.at(tree.expand(b,side,d));
                for(int i=0;i<64&&!root.exact;i++)tree.visit(root,b,side);
                row.hard=1+(root.best()!=k);
            }
            if(row.hard==2)hard++;
            if(row.split||row.hard==2||rng()%32==0)k=score(3);
            if(row.hard==2 && rng()%12==0)k=score(4);
            labels+=n;
            if(!row.split&&rng()%100<7)k=rng()%n;
            b=child[k];
        }
        if(game%500==499&&worker==0){printf("worker0 games %d labels %d hard %d\n",game+1,labels,hard);fflush(stdout);}
    }
    if(fclose(f))std::abort();
    printf("worker %d labels %d hard %d\n",worker,labels,hard);
}
int main(){
    std::thread pool[16];
    for(int i=0;i<16;i++)pool[i]=std::thread(generate,i);
    for(auto& th:pool)th.join();return 0;
}

