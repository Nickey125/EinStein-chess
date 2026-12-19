#define EINSTEIN_V2
#define EINSTEIN_BITS 16
#include "aiProgramByGPT2.cpp"
#include <random>
#include <cstdio>
#include <thread>
#include <string>
// [PowerByGPT] Generate trajectories from short searches with exploration.
void generate(int worker) {
    std::mt19937 rng(8697811+worker);
    auto file = fopen(("x64/v3data"+std::to_string(worker)+".bin").c_str(),"wb");
    if(!file)std::abort();
    auto& t=tables();
    std::vector<Entry> cache(1<<16);
    Search search(Clock::time_point::max(),t,cache);
    for(int game=0;game<4000;game++){
        Board b,history[100];
        int squares[]={1,2,3,6,7,11};
        for(int s=0;s<2;s++){
            std::shuffle(squares,squares+6,rng);
            for(int i=0;i<6;i++) b.place(i+s*6,s?26-squares[i]:squares[i],t);
        }
        for(int ply=0;ply<100;ply++){
            history[ply]=b;
            int s=ply%2,d=rng()%6;
            auto dice=t.dice[b.mask[s]];
            float best=-3;
            Board chosen;
            bool win=false;
            for(int i:{dice.a[d],dice.b[d]}){
                int id=i+6*s;
                auto r=t.moves[s][b.pos[id]];
                for(int j=0;j<r.n;j++){
                    Board c=b;
                    bool end=c.play(id,r.to[j],t), exact=false;
                    float score=end?3.f:-search.expected(c,1-s,1,exact)+float(rng()%1000)*0.00006f;
                    if(!end && rng()%100<3)score=2;
                    if(score>best){chosen=c;best=score;win=end;}
                }
                if(dice.a[d]==dice.b[d]) break;
            }
            b=chosen;
            if(win){
                for(int k=0;k<=ply;k++){
                    unsigned char row[14]={};
                    std::copy_n(history[k].pos,12,row);
                    row[12]=k%2;row[13]=s;
                    // V3: sample before the roll. Last 500 games per worker are split into
                    // validation, then 250 test games (never used by SGD).
                    row[13]=game<3500?0:(game<3750?1:2);
                    bool solvedPosition=false;
                    int alive=0;
                    for(auto p:history[k].pos)alive+=p!=0;
                    float y=search.expected(history[k],k%2,alive<=5?5:3,solvedPosition);
                    if(fwrite(row,1,14,file)!=14 || fwrite(&y,4,1,file)!=1)std::abort();
                }
                break;
            }
        }
    }
    printf("worker %d rows %ld nodes %u\n",worker,ftell(file)/18,search.nodes); if(fclose(file))std::abort();
}
int main(){std::thread a(generate,0),b(generate,1),c(generate,2);generate(3);a.join();b.join();c.join();}


