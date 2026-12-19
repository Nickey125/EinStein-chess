// PowerByGPT: four surviving IDs are fixed until a capture. A capture
// permanently transitions to the existing three-piece exact solver.
namespace {
struct FourSolver {
    const Tables& t;
    int ids[4],limit;
    Clock::time_point deadline;
    unsigned calls=0;
    bool stopped=false;
    std::vector<float> memo;
    std::vector<unsigned char> seen;
    FourSolver(const Board& b,const Tables& data,Clock::time_point end)
        :t(data),limit(0),deadline(end),memo(2*25*25*25*25),seen(memo.size()){
        for(int i=0;i<12;i++)if(b.pos[i])ids[limit++]=i;
    }
    float value(const Board& b,int side){
        if(small(b))return endings(t).lookup(b,side,t);
        if((++calls&255)==0 && Clock::now()>=deadline){stopped=true;return 0;}
        int index=side;
        for(int id:ids)index=index*25+b.pos[id]-1;
        if(seen[index])return memo[index];
        float best[6]={-1,-1,-1,-1,-1,-1};
        for(int id:ids)if(id/6==side){
            const Routes& r=t.moves[side][b.pos[id]];
            float& score=best[id%6];
            for(int k=0;k<r.n;k++){
                Board c=b;
                float v=c.play(id,r.to[k],t)?1.f:-value(c,1-side);
                if(stopped)return 0;
                score=std::max(score,v);
                if(score==1.f)break;
            }
        }
        seen[index]=1;
        return memo[index]=t.dice[b.mask[side]].mean(best);
    }
};
Put solveFour(const GameState& s,Clock::time_point end){
    const Tables& t=tables();
    Board b,child[6];
    for(int p=1;p<=25;p++){
        int v=s.board[(p-1)/5][(p-1)%5];
        if(v)b.place(v>0?v-1:v+12,p,t);
    }
    Put moves[6]={};
    int n=generateAllPut(s,moves);
    for(int i=0;i<n;i++){
        Put& m=moves[i];
        child[i]=b;
        if(child[i].play(b.piece[5*(m.y1-1)+m.x1]-1,5*(m.y2-1)+m.x2,t)){
            m.grade=10000;return m;
        }
    }
    if(n<=1)return moves[0];
    FourSolver solver(b,t,end);
    float best=-2;
    Put answer=moves[0];
    for(int i=0;i<n;i++){
        float v=-solver.value(child[i],1-s.whoPut);
        if(solver.stopped)break; // retain only fully evaluated actions
        if(v>best){best=v;answer=moves[i];answer.grade=int(std::round(v*10000));}
    }
    return answer;
}
}
#ifndef HYBRID_SWITCH
#define HYBRID_SWITCH 6
#endif
Put aiV41(const GameState& s){
    if(s.whoPut<0||s.whoPut>1||s.randomNum<1||s.randomNum>6||haswin(s))return {};
    int n=0;
    for(const auto& row:s.board)for(int p:row)n+=(p!=0);
    if(n==4)return solveFour(s,Clock::now()+std::chrono::milliseconds(EINSTEIN_MS));
    if(n<=HYBRID_SWITCH)return search32(s);
    return search41(s);
}
