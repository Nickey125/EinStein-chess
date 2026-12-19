#include "aiProgramByGPT2.cpp"
#include <cstdio>
#include <random>
// Rank layouts against the same opponent samples, always with red moving first.
int main(){
    auto& t=tables();
    std::vector<Entry> cache(1<<EINSTEIN_BITS);
    Search engine(Clock::time_point::max(),t,cache);
    #ifdef VERIFY_LAYOUT
    std::mt19937 rng(6317);
    constexpr int samples=16, depth=5;
#else
    std::mt19937 rng(932);
    constexpr int samples=6, depth=3;
#endif
    int cells[]={1,2,3,6,7,11};
    for(int side=0;side<2;side++){
        int opp[]={1,2,3,4,5,6};
        double scores[720]={};
        for(int sample=0;sample<samples;sample++){
            int a[]={1,2,3,4,5,6},code=0;
            do{
#ifdef VERIFY_LAYOUT
                if(code!=0 && code!=(side?602:26)){++code;continue;}
#endif
                Board b;
                for(int j=0;j<6;j++){
                    b.place((side?opp:a)[j]-1,cells[j],t);
                    b.place((side?a:opp)[j]+5,26-cells[j],t);
                }
                bool exact=false;
                scores[code++]+=(side?-1:1)*engine.expected(b,0,depth,exact);
            }while(std::next_permutation(a,a+6));
            std::shuffle(opp,opp+6,rng);
        }
        #ifdef VERIFY_LAYOUT
        int best=side?602:26;
#else
        int best=int(std::max_element(scores,scores+720)-scores);
#endif
        printf("side %d code %d score %.7f default %.7f\n",side,best,scores[best]/samples,scores[0]/samples);
    }
}

