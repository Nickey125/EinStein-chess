// [PowerByGPT] Fixed-depth comparison with iterative history and cold caches.
#include "aiProgramByGPT2.cpp"
#include <cstdio>
int main(){
    auto& t=tables();
    std::vector<Entry> table(1<<EINSTEIN_BITS);
    FILE* fp=fopen("x64/games0.bin","rb");
    if(!fp)return 1;
    unsigned long long total=0;
    for(int i=0;i<600;i++){
        unsigned char row[14];
        fseek(fp,14*251*i,SEEK_SET);
        if(fread(row,1,14,fp)!=14)return 2;
        Board b;
        int count=0;
        for(int j=0;j<12;j++)if(row[j]){
            b.place(j,row[j],t);++count;
        }
        std::fill(table.begin(),table.end(),Entry{});
        Search search(Clock::time_point::max(),t,table);
        bool exact=false;
        float v=0;
        for(int depth=0;depth<=4 && !exact;depth++)
            v=search.expected(b,row[12],depth,exact);
        total+=search.nodes;
        printf("%d %d %d %.9g %u\n",i,count,exact,v,search.nodes);
    }
    fclose(fp);
    fprintf(stderr,"%llu calls\n",total);
}
