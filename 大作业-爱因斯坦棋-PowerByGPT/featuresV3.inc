// [PowerByGPT] V3. Normalize both sides to the same corner. Dice are bit sets,
// so two attackers sharing a fallback die never double-count that outcome.
constexpr int width=32, inputs=511;
struct MapV3 {
    unsigned forward[2][26]={},adj[2][26]={};
    int sq[2][26]={},dice[64][6]={},pop[64]={};
    MapV3(const Tables& t){
        for(int p=1;p<=25;p++){
            int x=(p-1)%5,y=(p-1)/5;
            sq[0][p]=sq[1][26-p]=std::max(x,y)*(std::max(x,y)+1)/2+std::min(x,y);
            for(int s=0;s<2;s++){
                const auto& r=t.moves[s][p];
                for(int j=0;j<r.n;j++)adj[s][p]|=1u<<r.to[j];
                for(int q=1;q<=25;q++)
                    if(((q-1)%5-x)*(1-2*s)>=0 && ((q-1)/5-y)*(1-2*s)>=0)
                        forward[s][p]|=1u<<q;
            }
        }
        for(int m=1;m<64;m++){
            pop[m]=1+pop[m&(m-1)];
            for(int d=0;d<6;d++){
                dice[m][t.dice[m].a[d]]|=1<<d;
                dice[m][t.dice[m].b[d]]|=1<<d;
            }
        }
    }
};
struct Features {
    // At most 3 global, 4 per piece, 2 per opposing contact,
    // 1 per friendly contact and 2 immediate-win masks.
    int n=0;
    unsigned short index[144]={};
    float race;
    void add(int i){index[n++]=static_cast<unsigned short>(i);}
    Features(const Board& b,int side,const Tables& t){
        static const MapV3 f(t);
        race=raceValue(t.race[b.code[side]],t.race[b.code[1-side]]);
        unsigned occ[2]={};
        for(int i=0;i<12;i++)occ[i/6]|=1u<<b.pos[i];
        add(314);
        for(int k=0;k<2;k++){
            int s=side^k,m=b.mask[s],opp=b.mask[1-s],base=k*157,ext=315+98*k;
            int danger[6]={},win=0;
            add(base+150+f.pop[m]);
            for(int i=0;i<6;i++){
                int p=b.pos[6*s+i];
                if(!p)continue;
                int bits=f.dice[m][i],r=f.pop[bits]-1,dist=t.dist[s][p]-1;
                add(base+6*f.sq[s][p]+r);
                if(!dist)win|=bits;
                if(!(f.forward[s][p]&occ[1-s]))add(ext+6*dist+r);
                if(!(f.adj[s][p]&(occ[0]|occ[1])))continue;
                int targets=0,friends=0;
                auto& route=t.moves[s][p];
                for(int j=0;j<route.n;j++){
                    int q=route.to[j],id=int(b.piece[q])-1;
                    if(id<0)continue;
                    int victim=id%6;
                    if(id/6==s){
                        ++friends;
                        // Capturing this ally changes the mover's future dice coverage.
                        int gain=f.pop[f.dice[m^(1<<victim)][i]]-r-1;
                        add(ext+24+4*(t.dist[s][q]-1)+std::min(gain,3));
                    }else{
                        ++targets;
                        int d=t.dist[1-s][q];
                        add(base+90+4*d+std::min(r,3));
                        add(base+110+4*d+std::min(3,f.pop[f.dice[opp][victim]]-1));
                        danger[victim]|=bits;
                        if(f.pop[opp]==1)win|=bits;
                    }
                }
                if(targets>1)add(ext+40+6*(targets-2)+r);
                if(friends==route.n)add(ext+52+dist);
            }
            for(int j=0;j<6;j++)if(danger[j]){
                int q=b.pos[6*(1-s)+j];
                add(ext+56+6*(t.dist[1-s][q]-1)+f.pop[danger[j]]-1);
            }
            if(win)add(ext+80+f.pop[win]-1);
        }
    }
};
struct Net {
    float w[inputs][width],out[width],skip;
    float forward(const Features& f,float h[])const{
#ifdef EINSTEIN_SIMD
        __m128 acc[8]={};
        for(int i=0;i<f.n;i++){
            const float* row=w[f.index[i]];
            for(int j=0;j<8;j++)acc[j]=_mm_add_ps(acc[j],_mm_loadu_ps(row+4*j));
        }
        for(int j=0;j<8;j++)_mm_storeu_ps(h+4*j,acc[j]);
#else
        for(int i=0;i<f.n;i++)for(int j=0;j<width;j++)h[j]+=w[f.index[i]][j];
#endif
        float score=skip*f.race;
        for(int j=0;j<width;j++)score+=out[j]*std::max(0.f,h[j]);
        return std::tanh(score);
    }
};
