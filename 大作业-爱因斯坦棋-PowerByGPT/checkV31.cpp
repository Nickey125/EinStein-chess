// [PowerByGPT] Compare every active index and prediction to the shipped V3.
#define EINSTEIN_V31
#include "aiProgramByGPT2.cpp"
#include <cstdio>
#include <string>
namespace original {
#include "featuresV3.inc"
#include "weightsV3.inc"
}
static_assert(sizeof(Board)==64,"Board size changed");
int main(){
    const auto& t=tables();
    unsigned positions=0,moves=0;
    for(int k=0;k<4;k++){
        FILE* file=fopen(("x64/v3data"+std::to_string(k)+".bin").c_str(),"rb");
        if(!file)return 1;
        unsigned char row[18];
        while(fread(row,1,18,file)==18){
            Board b;
            for(int j=0;j<12;j++)if(row[j])b.place(j,row[j],t);
            int side=row[12];
            Features f(b,side,t);
            original::Features g(b,side,t);
            if(f.n!=g.n || !std::equal(f.index,f.index+f.n,g.index))return 2;
            float h[32]={},z[32]={};
            if(model.forward(f,h)!=original::model.forward(g,z))return 3;
            positions++;
            for(int id=6*side;id<6*side+6;++id){
                auto& r=t.moves[side][b.pos[id]];
                for(int j=0;j<r.n;j++){
                    Board child=b;
                    child.play(id,r.to[j],t);
                    unsigned occ[2]={};
                    for(int q=1;q<=25;q++)if(child.piece[q])occ[(child.piece[q]-1)/6]|=1u<<q;
                    if(occ[0]!=child.occ[0] || occ[1]!=child.occ[1])return 4;
                    ++moves;
                }
            }
        }
        fclose(file);
    }
    printf("%u positions, %u moves passed\n",positions,moves);
    return positions==269615?0:5;
}
