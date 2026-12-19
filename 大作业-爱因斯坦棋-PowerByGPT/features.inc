// [PowerByGPT] Sparse features shared by training and inference.
// Positions are reflected across the diagonal and rotated for blue.
struct FeatureMap {
    int square[2][26]={}, reach[64][6]={}, count[64]={};
    FeatureMap(const Tables& t) {
        for(int p=1;p<=25;p++){
            int x=(p-1)%5,y=(p-1)/5;
            if(x<y) std::swap(x,y);
            square[0][p]=square[1][26-p]=x*(x+1)/2+y;
        }
        for(int m=1;m<64;m++){
            auto& d=t.dice[m];
            for(int i=0;i<6;i++){
                count[m]+=(m>>i)&1;
                for(int k=0;k<6;k++) reach[m][i]+=d.a[k]==i || d.b[k]==i;
            }
        }
    }
};
constexpr int width=16, inputs=315;
struct Features {
    int n=0, index[40];
    float race;
    Features(const Board& b,int side,const Tables& t){
        static const FeatureMap f(t);
        race=raceValue(t.race[b.code[side]],t.race[b.code[1-side]]);
        index[n++]=314;
        for(int k=0;k<2;k++){
            int s=side^k,m=b.mask[s],base=k*157;
            index[n++]=base+150+f.count[m];
            for(int i=0;i<6;i++){
                int p=b.pos[s*6+i];
                if(!p)continue;
                int sq=f.square[s][p],r=f.reach[m][i]-1;
                index[n++]=base+6*sq+r;
                auto& attacks=t.moves[s][p];
                for(int j=0;j<attacks.n;j++){
                    int q=attacks.to[j],id=int(b.piece[q])-1;
                    if(id<0 || id/6==s)continue;
                    index[n++]=base+90+4*t.dist[1-s][q]+std::min(r,3);
                    index[n++]=base+110+4*t.dist[1-s][q]+std::min(3,f.reach[b.mask[1-s]][id%6]-1);
                    break;
                }
            }
        }
    }
};
struct Net {
    float w[inputs][width],out[width],skip;
    float forward(const Features& f,float h[]) const {
#ifdef EINSTEIN_SIMD
        // [PowerByGPT] Keep the 16 hidden units in four registers.
        __m128 a=_mm_loadu_ps(h),b=_mm_loadu_ps(h+4);
        __m128 c=_mm_loadu_ps(h+8),d=_mm_loadu_ps(h+12);
        for(int i=0;i<f.n;i++){
            const float* row=w[f.index[i]];
            a=_mm_add_ps(a,_mm_loadu_ps(row));
            b=_mm_add_ps(b,_mm_loadu_ps(row+4));
            c=_mm_add_ps(c,_mm_loadu_ps(row+8));
            d=_mm_add_ps(d,_mm_loadu_ps(row+12));
        }
        _mm_storeu_ps(h,a);_mm_storeu_ps(h+4,b);
        _mm_storeu_ps(h+8,c);_mm_storeu_ps(h+12,d);
#else
        for(int i=0;i<f.n;i++)
            for(int j=0;j<width;j++)h[j]+=w[f.index[i]][j];
#endif
        float score=skip*f.race;
        for(int j=0;j<width;j++)score+=out[j]*std::max(0.f,h[j]);
        return std::tanh(score);
    }
};

