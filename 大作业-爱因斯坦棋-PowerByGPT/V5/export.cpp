#include "student.cpp"
#include <cassert>
#include <cstdio>
#include <string>
struct Row {
    unsigned char pos[12],side,die,n,split,depth,hard,win,ply;
    float q[6];
};
int main(int argc,char**argv){
    const Tables& t=tables();
    auto out=argc>1?fopen("x64/policy5.bin","wb"):nullptr;
    if(argc>1)assert(out);
    double sum=0;
    int count=0,correct=0,total=0;
    std::vector<Board> boards;
    for(int w=0;w<16;w++){
        auto in=fopen(("x64/v5deep"+std::to_string(w)+".bin").c_str(),"rb");
        assert(in);
        Row r;
        while(fread(&r,sizeof(r),1,in)==1){
            if(!out&&r.split!=2)continue;
            Board b;
            for(int j=0;j<12;j++)if(r.pos[j])b.place(j,r.pos[j],t);
            Action a[6];int n=actions(b,r.side,r.die,t,a);
            assert(n==r.n);
            if(r.split==2){
                int k=0;
                for(int i=0;i<n;i++){
                    if(!a[i].exact){
                        double err=a[i].x[0]/.985f-r.q[i];
                        sum+=err*err;count++;
                    }
                    if(a[i].x[0]>a[k].x[0])k=i;
                }
                if(n>1){correct+=k==std::max_element(r.q,r.q+n)-r.q;total++;}
                boards.push_back(b);
            }
            if(n<2||!out)continue;
            float data[200]={float(r.split),float(n)};
            std::copy_n(r.q,n,data+2);
            for(int i=0;i<n;i++)std::copy_n(a[i].x,32,data+8+i*32);
            if(fwrite(data,sizeof(data),1,out)!=1)std::abort();
        }
        fclose(in);
    }
    if(out&&fclose(out))return 3;
    auto begin=Clock::now();double checksum=0;
    for(int i=0;i<50;i++)for(auto& b:boards){
        Features f(b,i%2,t);float h[width]={};checksum+=model.forward(f,h);
    }
    printf("width %d deployment MSE %.8f (%d), top1 %.6f, ns/eval %.2f checksum %.3f\n",width,sum/count,count,double(correct)/total,std::chrono::duration<double,std::nano>(Clock::now()-begin).count()/50/boards.size(),checksum);
}
