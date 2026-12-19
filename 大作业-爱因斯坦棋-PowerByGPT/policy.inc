// [PowerByGPT] Shared action features for policy training and PUCT.
struct Action {
    int id,to;
    float x[12];
    bool win,exact;
};
int actions(const Board& b,int side,int die,const Tables& t,Action out[]){
    const Dice& d=t.dice[b.mask[side]];
    int n=0;
    for(int k=0;k<2;k++){
        if(k && d.a[die]==d.b[die])break;
        int id=6*side+(k?d.b[die]:d.a[die]),p=b.pos[id];
        const Routes& r=t.moves[side][p];
        for(int j=0;j<r.n;j++){
            int q=r.to[j],victim=b.piece[q]-1;
            Board c=b;
            bool win=c.play(id,q,t), exact=win||small(c);
            float value=1;
            if(win){
                out[0]={id,q,{1},true,true};
                return 1;
            }
            if(exact)value=-endings(t).lookup(c,1-side,t);
            else{
                Features f(c,1-side,t);
                float h[width]={};
                value=-.985f*model.forward(f,h);
            }
            bool enemy=victim>=0 && victim/6!=side;
            const Routes& next=t.moves[side][q];
            int threats=0;
            for(int l=0;l<next.n;l++)threats+=int((c.occ[1-side]>>next.to[l])&1u);
            int dist=t.dist[side][q];
            out[n++]={id,q,{value,1.f,float(std::abs(q-p)==6),float(t.dist[side][p]-dist),
                float(enemy),float(victim>=0&&!enemy),dist*.25f,float(dist==1),
                float(threats),float(enemy)*(4-t.dist[1-side][q])*.25f,
                float(t.moves[side][p].n==1),float(next.n==1)},false,exact};
        }
    }
    return n;
}
