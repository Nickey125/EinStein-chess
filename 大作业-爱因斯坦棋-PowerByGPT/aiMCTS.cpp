// [PowerByGPT] Mode 5: single-thread UCT with explicit dice outcomes.
// A node represents a position AFTER a roll. Each edge stores the mover's wins.
#include "ai.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <random>

int generateAllPut(const GameState&,Put[]);
int simulateMove(GameState&,const Put&);
#ifndef EINSTEIN_MS
#define EINSTEIN_MS 700
#endif
namespace {
using Timer=std::chrono::steady_clock;
struct Edge {
    unsigned visits=0,wins=0;
    unsigned next[6]={}; // one child per chance outcome, 0 means unexpanded
};
struct Decision {
    Edge move[6];
    unsigned visits=0;
};
struct Tree {
    static constexpr unsigned block=1024, blocks=384; // about 74 MiB maximum
    std::unique_ptr<Decision[]> pool[blocks];
    unsigned size=0;
    std::mt19937 rng;
    explicit Tree(unsigned seed):rng(seed){}
    unsigned allocate(){
        if(size==block*blocks)return 0;
        if(size%block==0)pool[size/block].reset(new Decision[block]);
        return ++size;
    }
    Decision& at(unsigned handle){
        unsigned i=handle-1;
        return pool[i/block][i%block];
    }
    int randomBelow(int n){
        return std::uniform_int_distribution<int>(0,n-1)(rng);
    }
    int select(const Decision& node,int n){
        int pick=0;
        float best=-1;
        float logN=std::log(float(node.visits+1));
        for(int i=0;i<n;i++){
            const Edge& e=node.move[i];
            if(!e.visits)return i;
            float value=float(e.wins)/e.visits+0.8f*std::sqrt(logN/e.visits);
            if(value>best){best=value;pick=i;}
        }
        return pick;
    }
    // Stochastic rollout: prefer progress and captures, retain exploration.
    int rollout(GameState& s){
        for(;;){
            Put moves[6];
            int n=generateAllPut(s,moves),pick=0,total=0,weight[6];
            int goal=s.whoPut?1:5;
            for(int i=0;i<n;i++){
                auto& m=moves[i];
                if(winnextstep(m,s))return 1-2*s.whoPut;
                int target=s.board[m.y2-1][m.x2-1]*(1-2*s.whoPut);
                int before=std::max(std::abs(goal-m.x1),std::abs(goal-m.y1));
                int after=std::max(std::abs(goal-m.x2),std::abs(goal-m.y2));
                int w=2+4*(before-after)+(m.x1!=m.x2 && m.y1!=m.y2?2:0);
                weight[i]=target>0?1:(target<0?w+10:w);
                total+=weight[i];
            }
            int r=randomBelow(total);
            while(r>=weight[pick]){r-=weight[pick];++pick;}
            int result=simulateMove(s,moves[pick]);
            if(result)return result;
            s.randomNum=1+randomBelow(6);
        }
    }
    int visit(GameState& s,unsigned handle){
        Decision& node=at(handle);
        Put moves[6];
        int n=generateAllPut(s,moves),mover=1-2*s.whoPut;
        for(int i=0;i<n;i++)if(winnextstep(moves[i],s))return mover;
        int pick=select(node,n);
        Edge& e=node.move[pick];
        int result=simulateMove(s,moves[pick]);
        if(!result){
            s.randomNum=1+randomBelow(6);
            unsigned& child=e.next[s.randomNum-1];
            if(child)result=visit(s,child);
            else{
                child=allocate();
                result=rollout(s);
            }
        }
        ++node.visits;
        ++e.visits;
        if(result==mover)++e.wins;
        return result;
    }
};
}
Put aiMCTS(const GameState& s){
    auto deadline=Timer::now()+std::chrono::milliseconds(EINSTEIN_MS);
    if(s.whoPut<0 || s.whoPut>1 || s.randomNum<1 || s.randomNum>6 || haswin(s))return {};
    Put moves[6]={};
    int n=generateAllPut(s,moves);
    for(int i=0;i<n;i++)if(winnextstep(moves[i],s)){
        moves[i].grade=10000;return moves[i];
    }
    if(n<=1)return moves[0];
    unsigned seed=123791u+s.whoPut*6+s.randomNum;
    for(auto& row:s.board)for(int p:row)seed=seed*16777619u+unsigned(p+6);
    Tree tree(seed);
    unsigned root=tree.allocate();
    do{
        for(int j=0;j<16;j++){
            GameState copy=s;
            tree.visit(copy,root);
        }
    }while(Timer::now()<deadline);
    const Decision& node=tree.at(root);
    int pick=0;
    for(int i=1;i<n;i++)if(node.move[i].visits>node.move[pick].visits)pick=i;
    const Edge& e=node.move[pick];
    moves[pick].grade=int(10000.0*e.wins/e.visits);
    return moves[pick];
}

