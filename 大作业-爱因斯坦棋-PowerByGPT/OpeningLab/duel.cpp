// Paired games: same opposing layout, same die sequence, vary one side only.
#define EINSTEIN_V32
#include "common.h"
int simulateMove(GameState&,const Put&);
int play(int r,int b,const int dice[]){
    GameState s;
    int cells[]={1,2,3,6,7,11};
    for(int i=0;i<6;i++){
        int p=cells[i]-1;
        s.board[p/5][p%5]=1+perm[r][i];
        s.board[4-p/5][4-p%5]=perm[b][i]-6;
    }
    for(int k=0;k<96;k++){
        s.randomNum=dice[k];
        auto m=aiProgramByGPT2(s);
        Put a[6];int n=generateAllPut(s,a);bool ok=false,win=false;
        for(int i=0;i<n;i++){
            auto q=a[i];
            ok|=m.x1==q.x1&&m.x2==q.x2&&m.y1==q.y1&&m.y2==q.y2;
            win|=winnextstep(q,s)!=0;
        }
        if(!ok||(win&&!winnextstep(m,s)))std::abort();
        int result=simulateMove(s,m);
        if(result)return result>0?0:1;
    }
    std::abort();
}
#ifndef OPENING_HEAD_TO_HEAD
int main(int argc,char** argv){
    if(argc!=6)return 1;
    std::array<int,6> p={0,1,2,3,4,5};
    for(auto& a:perm){a=p;std::next_permutation(p.begin(),p.end());}
    Codes list[]={codes(argv[1]),codes(argv[2])};
    int n=std::stoi(argv[3]),seed=std::stoi(argv[4]);
    std::vector<std::string> rows(2*n);
    std::atomic<int> next{0};
    std::thread pool[12];
    for(auto& w:pool)w=std::thread([&](){
        for(int i;(i=next++)<2*n;){
            int s=i%2;
            std::mt19937 g(seed+i);
            int opp=g()%720,dice[96];
            for(int& d:dice)d=1+g()%6;
            rows[i]=std::to_string(s)+" "+std::to_string(opp);
            for(int id:list[s]){
                int winner=play(s?opp:id,s?id:opp,dice);
                rows[i]+=winner==s?" 1":" 0";
            }
        }
    });
    for(auto& w:pool)w.join();
    std::ofstream out(argv[5]);
    for(auto& row:rows)out<<row<<"\n";
    printf("%zu games\n",n*(list[0].size()+list[1].size()));
    return !out;
}

#else
// First game uses challenger red, second challenger blue, same rolls.
int main(int argc,char** argv){
    if(argc!=4)return 1;
    std::array<int,6> p={0,1,2,3,4,5};
    for(auto& a:perm){a=p;std::next_permutation(p.begin(),p.end());}
    int n=std::stoi(argv[1]),seed=std::stoi(argv[2]);
    std::vector<int> wins(n);
    std::thread pool[8];
    for(int k=0;k<8;k++)pool[k]=std::thread([&,k](){
        for(int i=k;i<n;i+=8){
            std::mt19937 g(seed+i);
            int dice[96];for(int& d:dice)d=1+g()%6;
            int red=play(604,602,dice)==0;
            int blue=play(0,108,dice)==1;
            wins[i]=2*red+blue;
        }
    });
    for(auto& w:pool)w.join();
    std::ofstream out(argv[3]);
    int cnt[4]={};
    for(int z:wins){out<<z/2<<" "<<z%2<<"\n";cnt[z]++;}
    printf("LL LB RL RB: %d %d %d %d\n",cnt[0],cnt[1],cnt[2],cnt[3]);
    return !out;
}
#endif
