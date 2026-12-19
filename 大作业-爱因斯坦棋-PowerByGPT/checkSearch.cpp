#ifndef EINSTEIN_BITS
#define EINSTEIN_BITS 18
#endif
#include "aiProgramByGPT2.cpp"
#include <cstdio>
#include <cassert>
int main(){
    auto& t=tables();
    std::vector<Entry> cache(1<<EINSTEIN_BITS);
    Search search(Clock::time_point::max(),t,cache);
    FILE* fp=fopen("x64/games0.bin","rb");
    assert(fp);
    auto start=Clock::now();
    for(int i=0;i<600;i++){
        unsigned char row[14];
        fseek(fp,14*251*i,SEEK_SET);
        if(fread(row,1,14,fp)!=14)return 1;
        Board b;
        for(int j=0;j<12;j++)if(row[j])b.place(j,row[j],t);
        bool exact=false;
        float v=search.expected(b,row[12],4,exact);
        printf("%a %d\n",v,exact);
    }
    fprintf(stderr,"%u nodes %.3f s\n",search.nodes,std::chrono::duration<double>(Clock::now()-start).count());
}
