// GPU policy training: 32 threads per group, one hidden unit per lane.
// Each group accumulates eight positions before CPU reduction and Adam.
RWStructuredBuffer<float> x:register(u0);
RWStructuredBuffer<float> w:register(u1);
RWStructuredBuffer<float> grad:register(u2);
groupshared float partial[192];
groupshared float delta[6];
[numthreads(32,1,1)]
void main(uint3 group:SV_GroupID,uint lane:SV_GroupIndex){
    float g[32],dw=0;
    [unroll]for(uint k=0;k<32;k++)g[k]=0;
    [loop]for(uint row=0;row<8;row++){
        uint i=(group.x*8+row)*200,n=(uint)x[i+1];
        float h[6];
        [unroll]for(uint a=0;a<6;a++){
            float v=0;
            [loop]for(uint k=0;k<32;k++)v+=x[i+8+32*a+k]*w[k*32+lane];
            h[a]=max(0,v);
            partial[32*a+lane]=h[a]*w[1024+lane];
        }
        GroupMemoryBarrierWithGroupSync();
        if(lane<6){
            float z=0;
            [unroll]for(uint j=0;j<32;j++)z+=partial[32*lane+j];
            delta[lane]=(lane<n)?z:-1e8;
        }
        GroupMemoryBarrierWithGroupSync();
        if(lane==0){
            float top=-1e8,sum=0;
            [unroll]for(uint a=0;a<6;a++)top=max(top,delta[a]);
            [unroll]for(uint a=0;a<6;a++){delta[a]=exp(delta[a]-top);sum+=delta[a];}
            [unroll]for(uint a=0;a<6;a++)delta[a]=delta[a]/sum-x[i+2+a];
        }
        GroupMemoryBarrierWithGroupSync();
        [loop]for(uint a=0;a<n;a++){
            dw+=delta[a]*h[a];
            float dh=h[a]>0?delta[a]*w[1024+lane]:0;
            [unroll]for(uint k=0;k<32;k++)g[k]+=dh*x[i+8+32*a+k];
        }
        GroupMemoryBarrierWithGroupSync();
    }
    uint offset=group.x*1056;
    [unroll]for(uint k=0;k<32;k++)grad[offset+k*32+lane]=g[k];
    grad[offset+1024+lane]=dw;
}
