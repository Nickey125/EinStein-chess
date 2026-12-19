#include "ai.h"
#include <random>
#include <algorithm>
#include <cstdio>
#include <thread>
#include <chrono>
#include <cassert>
Put baseline(const GameState& s){GameState copy=s;copy.aiSide[0]=copy.aiSide[1]=2;return ai(copy);}
Put aiProgramByGPT2(const GameState&);
int simulateMove(GameState&,const Put&);
int generateAllPut(const GameState&,Put[]);
Put aiMCTS(const GameState&);
void match(int worker,int pairs,int mode){
#ifndef ARENA_SEED
#define ARENA_SEED 1753
#endif
    std::mt19937 rng(ARENA_SEED+worker);
    int wins[3]={},red=0,blue=0;
    double peak=0,ms[2]={}; int calls[2]={};
    for(int g=0;g<pairs;g++){
        GameState start;
        int ids[]={1,2,3,4,5,6};
        for(int s=0;s<2;s++){
            std::shuffle(ids,ids+6,rng);
            for(auto& row:start.board)for(int& p:row)
                if(p && (p<0)==s)p=ids[p+7*s-1]-7*s;
        }
        int dice[100];for(int& d:dice)d=1+rng()%6;
        int won=0;
        for(int color=0;color<2;color++){
            auto b=start;
            for(int k=0;k<100;k++){
                b.randomNum=dice[k];
                auto begin=std::chrono::steady_clock::now();
                auto first=mode==1?aiMCTS:aiProgramByGPT2;
                auto second=mode==0?aiMCTS:baseline;
                Put m=(b.whoPut==color?first:second)(b);
                int idx=b.whoPut!=color;ms[idx]+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();calls[idx]++;if(b.whoPut==color) peak=std::max(peak,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count());
                Put moves[6];int n=generateAllPut(b,moves);
                bool ok=false,win=false;
                for(int i=0;i<n;i++){
                    auto p=moves[i];
                    ok|=p.x1==m.x1 && p.x2==m.x2 && p.y1==m.y1 && p.y2==m.y2;
                    win|=winnextstep(p,b)!=0;
                }
                assert(ok && ((mode!=0 && b.whoPut!=color) || !win || winnextstep(m,b)));
                int result=simulateMove(b,m);
                if(result){
                    if(result==1-2*color){won++;if(color)blue++;else red++;}
                    break;
                }
                assert(k<99);
            }
        }
        wins[won]++;
    }
    printf("%d %d %d %d %d %.2f %d %.2f %d %.2f\n",red,blue,wins[0],wins[1],wins[2],ms[0],calls[0],ms[1],calls[1],peak);
}
int main(int argc,char** argv){if(argc!=4)return 1;match(atoi(argv[1]),atoi(argv[2]),atoi(argv[3]));}


