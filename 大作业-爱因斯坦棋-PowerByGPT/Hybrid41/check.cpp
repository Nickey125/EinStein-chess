// Offline tests only. Independent reference enumerates each roll using local
// game rules. Memoize by full board and side. No engine endgame tables.
#include "aiV41.cpp"
#include <unordered_map>
#include <random>
#include <cstdio>
#include <cassert>
int simulateMove(GameState&,const Put&);
std::unordered_map<Key,float> values;
float reference(GameState s){
    Key key=Key(s.whoPut)<<60;
    for(int p=0;p<25;p++){
        int v=s.board[p/5][p%5];
        if(v)key|=Key(p+1)<<(5*(v>0?v-1:v+12));
    }
    auto hit=values.find(key);
    if(hit!=values.end())return hit->second;
    float total=0;
    for(int d=1;d<=6;d++){
        s.randomNum=d;
        Put moves[6];
        int n=generateAllPut(s,moves);
        assert(n>0);
        float best=-1;
        for(int j=0;j<n;j++){
            GameState c=s;
            float v=simulateMove(c,moves[j])?1.f:-reference(c);
            best=std::max(best,v);
            if(best==1)break;
        }
        total+=best;
    }
    return values[key]=total/6;
}
int main(){
    std::mt19937 rng(411117);
    int tested=0,states=0;
    double peak=0;
    const auto& t=tables();
    for(int k=0;k<120;k++){
        GameState s;
        for(auto& r:s.board)for(int& p:r)p=0;
        for(auto& r:s.ifOnBoard)for(int& p:r)p=0;
        Board b;
        for(int j=0;j<4;j++){
            int side=j>k%3,id,p;
            do{id=side*6+rng()%6;}while(b.pos[id]);
            do{p=2+rng()%23;}while(b.piece[p]);
            b.place(id,p,t);
            s.board[(p-1)/5][(p-1)%5]=side?id-12:id+1;
            s.ifOnBoard[side][id%6+1]=1;
            s.ifOnBoard[side][0]++;
        }
        values.clear();
        for(int side=0;side<2;side++){
            s.whoPut=side;
            auto begin=Clock::now();
            FourSolver solver(b,t,begin+std::chrono::milliseconds(700));
            float v=solver.value(b,side);
            peak=std::max(peak,std::chrono::duration<double,std::milli>(Clock::now()-begin).count());
            assert(!solver.stopped);
            float truth=reference(s);
            assert(std::abs(v-truth)<.00001f);
            for(int d=1;d<=6;d++){
                s.randomNum=d;
                Put moves[6];int n=generateAllPut(s,moves);
                auto chosen=aiV41(s);
                float best=-2,got=-3;
                bool direct=false;
                for(int i=0;i<n;i++){
                    auto a=moves[i];GameState c=s;
                    bool win=simulateMove(c,a)!=0;
                    direct|=win;
                    float q=win?1.f:-reference(c);
                    best=std::max(best,q);
                    if(a.x1==chosen.x1&&a.y1==chosen.y1&&a.x2==chosen.x2&&a.y2==chosen.y2)got=q;
                }
                assert(best-got<.00001f);
                assert(!direct||winnextstep(chosen,s));
                ++tested;
            }
        }
        states+=int(values.size());
    }
    printf("PASS 240 pre-roll values, %d moves, %d reference entries, solver max %.3f ms\n",tested,states,peak);
}
