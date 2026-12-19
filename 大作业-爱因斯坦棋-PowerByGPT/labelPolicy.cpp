// [PowerByGPT] Distill two extra half-moves of chance search.
#define EINSTEIN_V31
#include "aiProgramByGPT2.cpp"
#include "policy.inc"
#include <cstdio>
#include <random>
#include <string>
int main(){
    const Tables& t=tables();
    std::vector<Entry> cache(1u<<EINSTEIN_BITS);
    Search teacher(Clock::time_point::max(),t,cache);
    std::mt19937 rng(4109);
    FILE* out=fopen("x64/actions.bin","wb");
    if(!out)return 1;
    int count=0;
    for(int k=0;k<4;k++){
        FILE* in=fopen(("x64/v3data"+std::to_string(k)+".bin").c_str(),"rb");
        if(!in)return 2;
        unsigned char row[18];
        while(fread(row,1,18,in)==18){
            Board b;
            for(int i=0;i<12;i++)if(row[i])b.place(i,row[i],t);
            int s=row[12];
            Action a[6];
            int n=actions(b,s,rng()%6,t,a);
            if(n<2)continue;
            float data[80]={float(row[13]),float(n)};
            for(int j=0;j<n;j++){
                Board c=b;
                c.play(a[j].id,a[j].to,t);
                bool known=false;
                data[2+j]=-teacher.expected(c,1-s,2,known);
                std::copy_n(a[j].x,12,data+8+12*j);
            }
            if(fwrite(data,sizeof(data),1,out)!=1)return 3;
            ++count;
        }
        fclose(in);
        printf("%d samples\n",count);fflush(stdout);
    }
    return fclose(out);
}
