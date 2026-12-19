// [PowerByGPT] Exact endgames (up to floating point rounding).
// Rotate so the pair is red. With only one piece its number never matters.
struct Endgames {
    signed char duel[26][26]={};
    unsigned char first[64]={},last[64]={},size[64]={};
    // Pack the 15 possible pairs of numbers into consecutive slots.
    float memo[15][2][25][25][25]={};
    unsigned char ready[15][2][25][25][25]={};
    Endgames(const Tables& t){
        for(int m=1;m<64;++m)for(int i=0;i<6;++i)if(m&(1<<i)){
            if(!size[m])first[m]=i;
            last[m]=i;
            ++size[m];
        }
        // p is our position and q is theirs, seen in the mover's frame.
        // After a move r, the next difference is unchanged up to advancement:
        // (26-q)-(26-r) = r-q > p-q.
        for(int diff=24;diff>=-24;--diff)for(int p=1;p<25;++p){
            int q=p-diff;
            if(q<2 || q>25 || q==p)continue;
            duel[p][q]=-1;
            const Routes& moves=t.moves[0][p];
            for(int i=0;i<moves.n;++i){
                int r=moves.to[i];
                if(r==25 || r==q || duel[26-q][26-r]==-1){duel[p][q]=1;break;}
            }
        }
    }
    float pairValue(int a,int b,int q,int turn,int lo,int hi,const Tables& t){
        int slot=hi*(hi-1)/2+lo;
        auto& hit=ready[slot][turn][a-1][b-1][q-1];
        float& value=memo[slot][turn][a-1][b-1][q-1];
        if(hit)return value;
        float best[2]={-1,-1};
        for(int i=0;i<(turn?1:2);++i){
            int p=turn?q:(i?b:a);
            const Routes& routes=t.moves[turn][p];
            for(int j=0;j<routes.n;++j){
                int r=routes.to[j];
                float v;
                if(turn){
                    if(r==1)v=1;
                    else if(r==a || r==b)v=-static_cast<float>(duel[r==a?b:a][r]);
                    else v=-pairValue(a,b,r,0,lo,hi,t);
                }else{
                    if(r==25 || r==q)v=1;
                    else if(r==(i?a:b))v=-static_cast<float>(duel[26-q][26-r]);
                    else v=-pairValue(i?a:r,i?r:b,q,1,lo,hi,t);
                }
                best[i]=std::max(best[i],v);
                if(v==1)break;
            }
        }
        // Dice between lo and hi may choose either piece.
        value=turn?best[0]:((lo+1)*best[0]+(6-hi)*best[1]+(hi-lo-1)*std::max(best[0],best[1]))/6;
        hit=1;
        return value;
    }
    float lookup(const Board& b,int side,const Tables& t){
        int pair=size[b.mask[1]]==2;
        int mask=b.mask[pair],lo=first[mask],hi=last[mask];
        int a=b.pos[6*pair+lo],c=b.pos[6*pair+hi],q=b.pos[6*(1-pair)+first[b.mask[1-pair]]];
        if(lo==hi)return side?duel[26-q][26-a]:duel[a][q];
        if(pair)return pairValue(26-a,26-c,26-q,1-side,lo,hi,t);
        return pairValue(a,c,q,side,lo,hi,t);
    }
};
Endgames& endings(const Tables& t){
    static thread_local std::unique_ptr<Endgames> data(new Endgames(t));
    return *data;
}


