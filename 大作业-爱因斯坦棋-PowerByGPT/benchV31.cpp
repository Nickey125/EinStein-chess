// [PowerByGPT] V3 inference microbenchmark. Use the same positions in each run.
#include "aiProgramByGPT2.cpp"
#include <cstdio>
#include <cassert>
int main(){
    const auto& t=tables();
    FILE* fp=fopen("x64/v3data0.bin","rb");
    if(!fp)return 1;
    std::vector<Board> boards;
    std::vector<int> sides;
    std::vector<Features> features;
    unsigned char row[18];
    while(fread(row,1,18,fp)==18){
        Board b;
        for(int i=0;i<12;i++)if(row[i])b.place(i,row[i],t);
        boards.push_back(b);sides.push_back(row[12]);features.emplace_back(b,row[12],t);
    }
    fclose(fp);
    if(boards.size()!=67597)return 2;
    printf("board %zu entries %zu\n",sizeof(Board),boards.size());
    for(int stage=0;stage<3;stage++){
        double sum=0;
        auto start=Clock::now();
        for(int r=0;r<16;r++)for(size_t i=0;i<boards.size();i++){
            float h[width]={};
            if(stage==1)sum+=model.forward(features[i],h);
            else{
                Features f(boards[i],sides[i],t);
                if(stage==2)sum+=model.forward(f,h);
                else{
                    sum+=f.race;
                    for(int j=0;j<f.n;j++)sum+=f.index[j];
                }
            }
        }
        printf("%d %.2f ns %.12g\n",stage,std::chrono::duration<double,std::nano>(Clock::now()-start).count()/(16*boards.size()),sum);
    }
}
