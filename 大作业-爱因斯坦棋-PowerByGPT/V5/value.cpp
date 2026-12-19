// Sparse value distillation. Hidden preactivations are needed for backprop.
#define main generationEntry
#include "generate.cpp"
#undef main
#ifndef V5_WIDTH
#define V5_WIDTH 64
#endif
constexpr int H=V5_WIDTH;
struct Student {
    float w[inputs][H],out[H],skip;
};
struct Example{
    unsigned start,n;
    float race,target;
};
std::vector<unsigned short> ids;
std::vector<Example> examples[3];
float evaluate(const Student& net,const Example& a,float* h){
    for(unsigned r=0;r<a.n;r++){
        auto row=net.w[ids[a.start+r]];
        for(int j=0;j<H;j++)h[j]+=row[j];
    }
    float v=net.skip*a.race;
    for(int j=0;j<H;j++)v+=net.out[j]*std::max(h[j],0.f);
    return std::tanh(v);
}
double loss(const Student& net,int split){
    double sum=0;
    for(auto a:examples[split]){
        float h[H]={};
        double e=evaluate(net,a,h)-a.target;
        sum+=e*e;
    }
    return sum/examples[split].size();
}
int main(int argc,char**argv){
    if(argc!=4)return 1;
    const Tables& t=tables();
    Student net={},bestNet={};
    std::mt19937 rng(500791);
    std::normal_distribution<float> init(0,.025f);
    for(int i=0;i<inputs;i++)for(int j=0;j<H;j++)net.w[i][j]=j<32?model.w[i][j]:init(rng);
    for(int j=0;j<H;j++)net.out[j]=j<32?model.out[j]:0;
    net.skip=model.skip;
    ids.reserve(160000000);
    examples[0].reserve(4100000);
    int hard=0;
    for(int w=0;w<16;w++){
        std::string file="x64/v5"+std::string(argv[1])+std::to_string(w)+".bin";
        FILE* f=fopen(file.c_str(),"rb");assert(f);
        Row row;
        while(fread(&row,sizeof(row),1,f)==1){
            Board b;
            for(int id=0;id<12;id++)if(row.pos[id])b.place(id,row.pos[id],t);
            Action a[6];
            int n=actions(b,row.side,row.die,t,a);
            assert(n==row.n&&row.split<=2);
            hard+=row.hard==2;
            for(int j=0;j<n;j++){
                Board c=b;
                c.play(a[j].id,a[j].to,t);
                if(small(c))continue;
                Features x(c,1-row.side,t);
                Example e={unsigned(ids.size()),unsigned(x.n),x.race,-row.q[j]};
                ids.insert(ids.end(),x.index,x.index+x.n);
                examples[row.split].push_back(e);
            }
        }
        fclose(f);
    }
    printf("H=%d train %zu val %zu test %zu hard rows %d initial val %.8f\n",H,examples[0].size(),examples[1].size(),examples[2].size(),hard,loss(net,1));
    Student old=net;
    double best=10;
    // Shuffle both chunks and their rows while keeping feature reads cache-local.
    auto& train=examples[0];
    std::vector<size_t> chunks;
    for(size_t i=0;i<train.size();i+=4096)chunks.push_back(i);
    for(int epoch=0;epoch<atoi(argv[2]);epoch++){
        std::shuffle(chunks.begin(),chunks.end(),rng);
        const float lr=.00068f/(1+.42f*epoch);
        for(auto start:chunks){
            size_t end=std::min(start+4096,train.size());
            std::shuffle(train.begin()+start,train.begin()+end,rng);
            for(size_t r=start;r<end;r++){
                const Example& a=train[r];
                float h[H]={};
                float v=evaluate(net,a,h);
                float g=(a.target-v)*lr;
                net.skip+=g*a.race;
                for(int j=0;j<H;j++){
                    float dh=h[j]>0?net.out[j]*g:0;
                    net.out[j]+=g*std::max(h[j],0.f);
                    h[j]=dh;
                }
                for(unsigned k=0;k<a.n;k++){
                    auto row=net.w[ids[a.start+k]];
                    for(int j=0;j<H;j++)row[j]+=h[j];
                }
            }
        }
        double err=loss(net,1);
        if(err<best){best=err;bestNet=net;}
        printf("epoch %d val %.8f\n",epoch+1,err);fflush(stdout);
    }
    printf("test MSE V3 %.8f V5 %.8f\n",loss(old,2),loss(bestNet,2));
    FILE* out=fopen(argv[3],"wb");
    if(!out||fwrite(&bestNet,sizeof(bestNet),1,out)!=1)return 4;
    return fclose(out);
}
