// [PowerByGPT] Neural MCTS. Values are always relative to the player at this node.
namespace {
float logit(const Action& a){
    float h[8]={};
    for(int k=0;k<12;k++)for(int j=0;j<8;j++)h[j]+=a.x[k]*policy[8*k+j];
    float z=0;
    for(int j=0;j<8;j++)z+=std::max(0.f,h[j])*policy[96+j];
    return z;
}
struct Branch {
    int child[6],visits;
    unsigned char id,to;
    float q,prior;
    bool exact;
};
struct Decision {
    Key key;
    Branch edge[6];
    int n,visits;
    bool exact;
    int best()const{
        int k=0;
        for(int i=1;i<n;i++){
            const auto& a=edge[i];const auto& b=edge[k];
            if(!exact && a.visits!=b.visits ? a.visits>b.visits : a.q>b.q)k=i;
        }
        return k;
    }
    void update(){
        exact=true;
        for(int i=0;i<n;i++){
            if(edge[i].exact && edge[i].q==1){exact=true;return;}
            exact &= edge[i].exact;
        }
    }
};
struct Tree {
    static constexpr int block=1024,limit=496*block;
    static_assert(sizeof(Decision)*limit<=140u*1024*1024,"tree exceeds budget");
    std::unique_ptr<Decision[]> pool[limit/block];
    const Tables& t;
    // Full-key verification. A collision only evicts a lookup, never a live node.
    static constexpr int bits=19;
    std::unique_ptr<int[]> slot{new int[1<<bits]()};
    int used=0,hits=0;
    explicit Tree(const Tables& data):t(data){}
    Decision& at(int i){return pool[i/block][i%block];}
    int expand(const Board& b,int side,int die){
        // Rolls permitting exactly the same moves lead to the same decision.
        const Dice& d=t.dice[b.mask[side]];
        while(die>0 && d.a[die]==d.a[die-1] && d.b[die]==d.b[die-1])--die;
        Key key=b.key|(Key(side)<<60)|(Key(die)<<61);
        int& handle=slot[((key^(key>>31))*0x9e3779b97f4a7c15ULL)>>(64-bits)];
        if(handle && at(handle).key==key){++hits;return handle;}
        if(used%block==0)pool[used/block].reset(new Decision[block]);
        int index=used++;
        Decision& node=at(index);
        node.key=key;handle=index;
        Action a[6];
        node.n=actions(b,side,die,t,a);
        node.visits=0;
        float top=-1e9f,total=0;
        for(int i=0;i<node.n;i++){
            Branch& e=node.edge[i];
            e={{},0,(unsigned char)a[i].id,(unsigned char)a[i].to,a[i].x[0],logit(a[i]),a[i].exact};
            top=std::max(top,e.prior);
        }
        for(int i=0;i<node.n;i++){
            auto& p=node.edge[i].prior;
            p=std::exp(.75f*(p-top));
            total+=p;
        }
        for(int i=0;i<node.n;i++){
            auto& p=node.edge[i].prior;
            p=.9f*p/total+.1f/node.n;
        }
        node.update();
        return index;
    }
    float visit(Decision& node,Board b,int side){
        float scale=1.15f*std::sqrt(1.f+node.visits++),best=-1e9f;
        int k=0;
        for(int i=0;i<node.n;i++){
            const Branch& a=node.edge[i];
            float score=a.q+scale*a.prior/(1+a.visits);
            if(score>best){best=score;k=i;}
        }
        Branch& e=node.edge[k];
        ++e.visits;
        if(e.exact)return e.q;
        b.play(e.id,e.to,t);
        // Balance all six rolls. A solved roll needs no more simulations.
        int d=int(((b.key^(b.key>>29))%6+e.visits)%6);
        // With shared children a sibling may already have solved every roll.
        int skips=0;
        while(skips<6 && e.child[d] && at(e.child[d]).exact){d=(d+1)%6;++skips;}
        float v;
        if(skips==6)v=e.q;
        else if(!e.child[d]){
            e.child[d]=expand(b,1-side,d);
            auto& next=at(e.child[d]);
            v=-next.edge[next.best()].q;
        }else v=-visit(at(e.child[d]),b,1-side);
        // Average per die, retaining the frozen V3 estimate until the first full cycle.
        float sum=0;
        bool solvedAll=true;
        for(int idx:e.child){
            if(!idx){solvedAll=false;break;}
            const auto& c=at(idx);
            solvedAll &= c.exact;
            sum-=c.edge[c.best()].q;
        }
        if(solvedAll){
            e.q=sum/6;e.exact=true;node.update();
        }else if(e.visits>=6)e.q=sum/6;
        else e.q+=(v-e.q)/(e.visits+2);
        return e.q;
    }
};
}
Put search41(const GameState& s){
    if(s.whoPut<0||s.whoPut>1||s.randomNum<1||s.randomNum>6||haswin(s))return {};
    auto end=Clock::now()+std::chrono::milliseconds(EINSTEIN_MS);
    Tree tree(tables());
    Board b;
    for(int p=1;p<=25;p++){
        int v=s.board[(p-1)/5][(p-1)%5];
        if(v)b.place(v>0?v-1:v+12,p,tree.t);
    }
    if(!b.mask[0]||!b.mask[1])return {};
    Decision& root=tree.at(tree.expand(b,s.whoPut,s.randomNum-1));
    while(root.n>1&&!root.exact&&tree.used<Tree::limit){
        if((root.visits&31)==0 && Clock::now()>=end)break;
        tree.visit(root,b,s.whoPut);
    }
#ifdef HYBRID_STATS
    std::cerr<<tree.used<<" "<<tree.hits<<" "<<root.visits<<"\n";
#endif
    const Branch& e=root.edge[root.best()];
    int p=b.pos[e.id]-1,q=e.to-1;
    return {1+p%5,1+p/5,1+q%5,1+q/5,int(std::round(10000*e.q))};
}
