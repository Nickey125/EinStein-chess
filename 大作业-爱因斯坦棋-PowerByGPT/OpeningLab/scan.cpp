#include "common.h"
int main(int argc,char** argv){
    if(argc!=5)return 1;
    std::array<int,6> p={0,1,2,3,4,5};
    for(auto& row:perm){row=p;std::next_permutation(p.begin(),p.end());}
    auto& t=tables();
    auto red=codes(argv[1]),blue=codes(argv[2]);
    int depth=std::stoi(argv[3]);
    std::vector<float> scores(red.size()*blue.size());
    std::atomic<int> next{0};
    std::thread pool[12];
    for(auto& w:pool)w=std::thread([&](){
        std::vector<Entry> cache(1<<EINSTEIN_BITS);
        Search engine(Clock::time_point::max(),t,cache);
        for(int i;(i=next++)<int(red.size());){
            for(size_t j=0;j<blue.size();j++){
                bool exact=false;
                scores[i*blue.size()+j]=engine.expected(start(red[i],blue[j],t),0,depth,exact);
            }
        }
    });
    for(auto& w:pool)w.join();
    std::ofstream out(argv[4],std::ios::binary);
    out.write((char*)scores.data(),scores.size()*sizeof(float));
    printf("%zu x %zu depth %d\n",red.size(),blue.size(),depth);
    return !out;
}
