#define main generationEntry
#include "generate.cpp"
#undef main
void refine(int w){
    auto in=fopen(("x64/v5data"+std::to_string(w)+".bin").c_str(),"rb");
    auto out=fopen(("x64/v5deep"+std::to_string(w)+".bin").c_str(),"wb");
    assert(in&&out);
    const auto& t=tables();
    std::vector<Entry> cache(1<<EINSTEIN_BITS);
    Search search(Clock::time_point::max(),t,cache);
    Row row;
    int count=0;
    while(fread(&row,sizeof(row),1,in)==1){
        Board b;
        for(int id=0;id<12;id++)if(row.pos[id])b.place(id,row.pos[id],t);
        int s=row.side;
        // Iteration without previous-depth entries avoids relying on selective reductions.
        int depth=(row.hard==2||row.split)?4:3;
        Action a[6];
        int n=actions(b,s,row.die,t,a);
        assert(n==row.n);
        for(int i=0;i<n;i++){
            Board c=b;
            c.play(a[i].id,a[i].to,t);
            bool exact=false;
            row.q[i]=-search.expected(c,1-s,depth,exact);
        }
        row.depth=depth;
        if(fwrite(&row,sizeof(row),1,out)!=1)std::abort();
        if(++count%10000==0&&!w){printf("worker0 %d\n",count);fflush(stdout);}
    }
    fclose(in);if(fclose(out))std::abort();
}
int main(){
    std::thread pool[16];
    for(int i=0;i<16;i++)pool[i]=std::thread(refine,i);
    for(auto& th:pool)th.join();
}
