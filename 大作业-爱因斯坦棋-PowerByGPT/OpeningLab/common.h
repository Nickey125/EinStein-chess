// PowerByGPT: offline layout screening. Red-perspective value, before first roll.
#ifndef EINSTEIN_V32
#define EINSTEIN_V31
#endif
#define EINSTEIN_BITS 18
#include "../aiProgramByGPT2.cpp"
#include <cstdio>
#include <random>
#include <thread>
#include <atomic>
#include <fstream>
#include <string>
using Codes=std::vector<int>;
std::array<int,6> perm[720];
Board start(int red,int blue,const Tables& t){
    Board b;
    constexpr int cells[]={1,2,3,6,7,11};
    for(int i=0;i<6;i++){
        b.place(perm[red][i],cells[i],t);
        b.place(6+perm[blue][i],26-cells[i],t);
    }
    return b;
}
Codes codes(const std::string& file){
    Codes v;
    if(file=="all")for(int i=0;i<720;i++)v.push_back(i);
    else{std::ifstream f(file);int i;while(f>>i){if(i<0||i>=720)std::abort();v.push_back(i);}}
    if(v.empty())std::abort();
    return v;
}
