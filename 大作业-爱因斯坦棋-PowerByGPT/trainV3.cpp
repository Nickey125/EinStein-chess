// [PowerByGPT] Distill V2 search. Validation and test are complete held-out games.
#define EINSTEIN_BASELINE
#include "aiProgramByGPT2.cpp"
namespace oldnet {
#include "features.inc"
namespace v1 {
#include "weightsV1.inc"
}
namespace v2 {
#include "weightsV2.inc"
}
}
#include "featuresV3.inc"
#include <random>
#include <cstdio>
#include <string>
struct Sample { Features f; float y; };
int main(){
    auto& t=tables();
    std::vector<Sample> data[3];
    data[0].reserve(550000);
    double e1=0,e2=0;
    for(int k=0;k<8;k++){
        bool fresh=k>=4;
        FILE* file=fopen(((fresh?"x64/v3data":"x64/deep")+std::to_string(k%4)+".bin").c_str(),"rb");
        if(!file)return 1;
        unsigned char row[14];
        float y;
        while(fread(row,1,14,file)==14){
            if(fread(&y,4,1,file)!=1 || !std::isfinite(y))return 2;
            Board b;
            for(int i=0;i<12;i++)if(row[i])b.place(i,row[i],t);
            int split=fresh?row[13]:0;
            if(split>2)return 3;
            data[split].push_back({Features(b,row[12],t),y});
            if(split==2){
                oldnet::Features f(b,row[12],t);
                float a[16]={},c[16]={};
                double x=oldnet::v1::model.forward(f,a)-y,z=oldnet::v2::model.forward(f,c)-y;
                e1+=x*x;e2+=z*z;
            }
        }
        fclose(file);
    }
    for(auto& d:data)if(d.empty())return 4;
    printf("train %zu val %zu test %zu V1 %.8f V2 %.8f\n",data[0].size(),data[1].size(),data[2].size(),e1/data[2].size(),e2/data[2].size());
    std::mt19937 rng(7451);
    std::normal_distribution<float> init(0.f,.035f);
    Net net={},selected={};
    auto& seed=oldnet::v2::model;
    for(int i=0;i<inputs;i++)for(int j=0;j<width;j++)
        net.w[i][j]=j>=16?init(rng):(i<315?seed.w[i][j]:0.f);
    for(int j=0;j<width;j++)net.out[j]=j<16?seed.out[j]:init(rng);
    net.skip=seed.skip;
    std::vector<int> order;
    for(int i=0;i<int(data[0].size());i++)order.push_back(i);
    auto loss=[&](const Net& nn,int split){
        double sum=0;
        for(auto& sample:data[split]){
            float h[width]={};
            double delta=nn.forward(sample.f,h)-sample.y;
            sum+=delta*delta;
        }
        return sum/data[split].size();
    };
    double best=10;
    for(int epoch=0;epoch<32;epoch++){
        std::shuffle(order.begin(),order.end(),rng);
        for(int i:order){
            auto& sample=data[0][i];auto& f=sample.f;
            float h[width]={},v=net.forward(f,h);
            float g=(sample.y-v)*(.0012f/(1+epoch*.19f));
            net.skip+=g*f.race;
            for(int j=0;j<width;j++){
                float dh=h[j]>0?g*net.out[j]:0;
                net.out[j]+=g*std::max(0.f,h[j]);h[j]=dh;
            }
            for(int a=0;a<f.n;a++)for(int j=0;j<width;j++)net.w[f.index[a]][j]+=h[j];
        }
        double err=loss(net,1);
        if(err<best){best=err;selected=net;printf("epoch %d %.8f\n",epoch+1,err);}
    }
    printf("V3 test %.8f\n",loss(selected,2));
    FILE* file=fopen("x64/v3.raw","wb");
    if(!file)return 5;
    static_assert(sizeof(Net)==(inputs*width+width+1)*4,"unexpected padding");
    if(fwrite(&selected,sizeof(Net),1,file)!=1)return 6;
    return fclose(file);
}
