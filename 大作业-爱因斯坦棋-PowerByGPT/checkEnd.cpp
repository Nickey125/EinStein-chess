// [PowerByGPT] Cross-check the reduced tables against full-depth classic search.
#define EINSTEIN_CLASSIC
#include "aiProgramByGPT2.cpp"
#include "endgames.inc"
#include <cstdio>
int main(){
    const auto& t=tables();
    auto& eg=endings(t);
    std::vector<Entry> cache(1u<<EINSTEIN_BITS);
    Search search(Clock::time_point::max(),t,cache);
    int n=0;
    float error=0;
    for(int pair=0;pair<2;pair++)
    for(int lo=0;lo<6;lo++)
    for(int hi=lo;hi<6;hi++)
    for(int a=1;a<=24;a++)
    for(int c=1;c<=(hi==lo?1:24);c++)
    for(int q=2;q<=25;q++){
        if(q==a || (lo!=hi && (a==c || c==q)))continue;
        Board b;
        b.place(6*pair+lo,pair?26-a:a,t);
        if(lo!=hi)b.place(6*pair+hi,pair?26-c:c,t);
        b.place(6*(1-pair)+(a+q)%6,pair?26-q:q,t);
        for(int side=0;side<2;side++){
            bool exact=false;
            float v=search.expected(b,side,26,exact);
            float table=eg.lookup(b,side,t);
            if(!exact || !(std::abs(v-table)<0.000002f)){
                printf("failed %d %d %d %d %d %d %d %.9f %.9f\n",pair,lo,hi,a,c,q,side,v,table);
                return 1;
            }
            error=std::max(error,std::abs(v-table));
            n++;
        }
    }
    printf("%d passed max error %.9g bytes %zu nodes %u\n",n,error,sizeof(Endgames),search.nodes);
}
