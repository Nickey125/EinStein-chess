// [PowerByGPT] Label sampled positions before dice with V1 search.
#define EINSTEIN_BITS 19
#define EINSTEIN_V1
#include "aiProgramByGPT2.cpp"
#include <thread>
#include <cstdio>
#include <string>
#include <stdexcept>
void label(int k){
    auto& t=tables();
    std::vector<Entry> entries(1<<EINSTEIN_BITS);
    Search engine(Clock::time_point::max(),t,entries);
    std::string id=std::to_string(k);
    FILE* in=fopen(("x64/games"+id+".bin").c_str(),"rb");
    FILE* out=fopen(("x64/deep"+id+".bin").c_str(),"wb");
    if(!in || !out)throw std::runtime_error("missing selfplay data or output");
    unsigned char row[14];
    int n=0;
    while(fread(row,1,14,in)==14){
        if(n++%3)continue;
        Board b;
        int pieces=0;
        for(int i=0;i<12;i++)if(row[i]){b.place(i,row[i],t);++pieces;}
        bool exact=false;
        float target=engine.expected(b,row[12],pieces<=5?5:3,exact);
        if(fwrite(row,1,14,out)!=14 || fwrite(&target,4,1,out)!=1)throw std::runtime_error("write failed");
    }
    fclose(in);fclose(out);
    printf("shard %d samples %d nodes %u\n",k,(n+2)/3,engine.nodes);
}
int main(){std::thread a(label,0),b(label,1),c(label,2);label(3);a.join();b.join();c.join();}
