// Same held-out decisions for both shipped models; regrets are in teacher value units.
#ifdef OLD_ENGINE
#include "../Hybrid41/aiV41.cpp"
#else
#include "aiV5.cpp"
#endif
#include <cstdio>
#include <string>
#include <cassert>
struct Row {
    unsigned char pos[12],side,die,n,split,depth,hard,win,ply;
    float q[6];
};
struct Stats{
    int n=0,correct=0,staticHit=0,labels=0;
    double mse=0,regret=0,ce=0;
    void add(const Row& r,const Action* a){
        int top=0,best=0,pick=0;
        float z[6];
        double sum=0;
        for(int i=0;i<r.n;i++){
            if(a[i].x[0]>a[top].x[0])top=i;
            if(r.q[i]>r.q[best])best=i;
            z[i]=logit(a[i]);
            if(z[i]>z[pick])pick=i;
            if(!a[i].exact){
                double e=a[i].x[0]/.985f-r.q[i];
                mse+=e*e;labels++;
            }
        }
        if(r.n<=1)return;
        n++;correct+=pick==best;staticHit+=top==best;
        regret+=r.q[best]-r.q[pick];
        double norm=0;
        for(int i=0;i<r.n;i++){
            sum+=std::exp(z[i]-z[pick]);
            norm+=std::exp((r.q[i]-r.q[best])/.05);
        }
        for(int i=0;i<r.n;i++)ce+=std::exp((r.q[i]-r.q[best])/.05)/norm*(std::log(sum)+z[pick]-z[i]);
    }
    void show(){
        printf("n %d labels %d mse %.8f top1 %.5f static %.5f CE %.6f regret %.6f\n",n,labels,mse/labels,double(correct)/n,double(staticHit)/n,ce/n,regret/n);
    }
};
int main(){
    auto& t=tables();
    Stats all,hard;
    for(int w=0;w<16;w++){
        FILE* f=fopen(("x64/v5deep"+std::to_string(w)+".bin").c_str(),"rb");assert(f);
        Row r;
        while(fread(&r,sizeof(r),1,f)==1){
            if(r.split!=2)continue;
            Board b;
            for(int i=0;i<12;i++)if(r.pos[i])b.place(i,r.pos[i],t);
            Action a[6];int n=actions(b,r.side,r.die,t,a);
            assert(n==r.n);
            all.add(r,a);if(r.hard==2)hard.add(r,a);
        }
        fclose(f);
    }
    all.show();hard.show();
}
