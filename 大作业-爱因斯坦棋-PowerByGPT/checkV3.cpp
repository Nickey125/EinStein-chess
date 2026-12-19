// [PowerByGPT] Check the packed network against its float checkpoint.
#define EINSTEIN_V3
#include "aiProgramByGPT2.cpp"
#include <cstdio>
#include <string>
#include <cassert>
int main(){
    Net raw;
    FILE* fp=fopen("x64/v3.raw","rb");
    if(!fp || fread(&raw,sizeof raw,1,fp)!=1)return 1;
    fclose(fp);
    double err=0,peak=0;
    int n=0;
    auto& t=tables();
    for(int k=0;k<4;k++){
        fp=fopen(("x64/v3data"+std::to_string(k)+".bin").c_str(),"rb");
        if(!fp)return 2;
        unsigned char row[14];float y;
        while(fread(row,1,14,fp)==14){
            if(fread(&y,4,1,fp)!=1)return 3;
            if(row[13]!=2)continue;
            Board b,reflected;
            for(int i=0;i<12;i++)if(row[i]){
                b.place(i,row[i],t);
                reflected.place((i+6)%12,26-row[i],t);
            }
            Features f(b,row[12],t),g(reflected,1-row[12],t);
            assert(f.n<=144 && f.n==g.n);
            for(int j=0;j<f.n;j++)assert(f.index[j]<inputs && f.index[j]==g.index[j]);
            float h[width]={},z[width]={};
            double v=model.forward(f,h);
            peak=std::max(peak,std::abs(v-raw.forward(f,z)));
            err+=(v-y)*(v-y);
            ++n;
        }
        fclose(fp);
    }
    printf("n=%d packed mse=%.9f max drift=%.9f\n",n,err/n,peak);
    return n && peak<.002?0:4;
}
