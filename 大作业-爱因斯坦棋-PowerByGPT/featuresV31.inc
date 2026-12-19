// [PowerByGPT] V3.1. Normalize both sides to the same corner. Dice are bit sets,
// so two attackers sharing a fallback die never double-count that outcome.
constexpr int width=32, inputs=511;
struct MapV3 {
    unsigned forward[2][26]={},adj[2][26]={};
    int sq[2][26]={},dice[64][6]={},pop[64]={};
    // Indexed by the three adjacent occupancy bits in the original move order.
    struct Contacts { unsigned char n=0,to[3]={}; };
    Contacts contacts[2][26][8]={};
    unsigned char gain[64][6][6]={}, reach[64][6]={},live[64][6]={};
    MapV3(const Tables& t){
        for(int p=1;p<=25;p++){
            int x=(p-1)%5,y=(p-1)/5;
            sq[0][p]=sq[1][26-p]=std::max(x,y)*(std::max(x,y)+1)/2+std::min(x,y);
            for(int s=0;s<2;s++){
                const auto& r=t.moves[s][p];
                for(int j=0;j<r.n;j++)adj[s][p]|=1u<<r.to[j];
                for(int pattern=0;pattern<8;pattern++){
                    auto& c=contacts[s][p][pattern];
                    for(int j=0;j<r.n;j++){
                        int delta=std::abs(p-r.to[j]);
                        int bit=delta==1?1:delta==5?2:4;
                        if(pattern&bit)c.to[c.n++]=static_cast<unsigned char>(r.to[j]);
                    }
                }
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
        for(int m=1;m<64;m++){
            int n=0;
            for(int i=0;i<6;i++)if(m&(1<<i)){
                live[m][n++]=static_cast<unsigned char>(i);
                reach[m][i]=static_cast<unsigned char>(pop[dice[m][i]]-1);
                for(int j=0;j<6;j++)if(i!=j && (m&(1<<j)))
                    gain[m][i][j]=static_cast<unsigned char>(std::min(3,pop[dice[m^(1<<j)][i]]-pop[dice[m][i]]));
            }
        }
    }
};
struct Features {
    // At most 3 global, 4 per piece, 2 per opposing contact,
    // 1 per friendly contact and 2 immediate-win masks.
    int n=0;
    unsigned short index[144];
    float race;
    void add(int i){index[n++]=static_cast<unsigned short>(i);}
    Features(const Board& b,int side,const Tables& t){
        static const MapV3 f(t);
        race=raceValue(t.race[b.code[side]],t.race[b.code[1-side]]);
        unsigned all=b.occ[0]|b.occ[1];
        add(314);
        for(int k=0;k<2;k++){
            int s=side^k,m=b.mask[s],opp=b.mask[1-s],base=k*157,ext=315+98*k;
            int danger[6]={},win=0,threats=0;
            add(base+150+f.pop[m]);
            for(int l=0;l<f.pop[m];l++){
                int i=f.live[m][l],p=b.pos[6*s+i];
                int bits=f.dice[m][i],r=f.reach[m][i],dist=t.dist[s][p]-1;
                add(base+6*f.sq[s][p]+r);
                win|=dist?0:bits;
                index[n]=static_cast<unsigned short>(ext+6*dist+r);
                n+=!(f.forward[s][p]&b.occ[1-s]);
                unsigned hits=f.adj[s][p]&all;
                if(!hits)continue;
                // Extract offsets 1,5,6. A blue hit implies p>=2.
                unsigned u=s?(hits<<(26-p)):(hits>>p);
                unsigned pattern=s?((u>>25)&1)|((u>>20)&2)|((u>>18)&4)
                                  :((u>>1)&1)|((u>>4)&6);
                int targets=0,friends=0;
                auto& route=f.contacts[s][p][pattern];
                for(int j=0;j<route.n;j++){
                    int q=route.to[j],id=int(b.piece[q])-1;

                    int victim=id%6;
                    if(id/6==s){
                        ++friends;
                        // Capturing this ally changes the mover's future dice coverage.
                        int gain=f.gain[m][i][victim];
                        add(ext+24+4*(t.dist[s][q]-1)+std::min(gain,3));
                    }else{
                        ++targets;
                        int d=t.dist[1-s][q];
                        add(base+90+4*d+std::min(r,3));
                        add(base+110+4*d+std::min(3,int(f.reach[opp][victim])));
                        danger[victim]|=bits; threats|=1<<victim;
                        if(f.pop[opp]==1)win|=bits;
                    }
                }
                if(targets>1)add(ext+40+6*(targets-2)+r);
                if(friends==t.moves[s][p].n)add(ext+52+dist);
            }
            for(int l=0;l<f.pop[threats];l++){
                int j=f.live[threats][l];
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
            acc[0]=_mm_add_ps(acc[0],_mm_loadu_ps(row+0));
            acc[1]=_mm_add_ps(acc[1],_mm_loadu_ps(row+4));
            acc[2]=_mm_add_ps(acc[2],_mm_loadu_ps(row+8));
            acc[3]=_mm_add_ps(acc[3],_mm_loadu_ps(row+12));
            acc[4]=_mm_add_ps(acc[4],_mm_loadu_ps(row+16));
            acc[5]=_mm_add_ps(acc[5],_mm_loadu_ps(row+20));
            acc[6]=_mm_add_ps(acc[6],_mm_loadu_ps(row+24));
            acc[7]=_mm_add_ps(acc[7],_mm_loadu_ps(row+28));
        }
        // Vectorize activation and product, then keep V3's exact addition order.
        for(int j=0;j<8;j++){
            __m128 relu=_mm_max_ps(acc[j],_mm_setzero_ps());
            _mm_storeu_ps(h+4*j,_mm_mul_ps(_mm_loadu_ps(out+4*j),relu));
        }
#else
        for(int i=0;i<f.n;i++)for(int j=0;j<width;j++)h[j]+=w[f.index[i]][j];
#endif
        float score=skip*f.race;
#ifdef EINSTEIN_SIMD
        for(int j=0;j<width;j++)score+=h[j];
#else
        for(int j=0;j<width;j++)score+=out[j]*std::max(0.f,h[j]);
#endif
        return std::tanh(score);
    }
};
