// [PowerByGPT] Offline GPU training only. Each lane differentiates one hidden unit.
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <cstdio>
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"d3dcompiler.lib")
using Microsoft::WRL::ComPtr;
constexpr UINT batch=4096;
ComPtr<ID3D11Device> device;
ComPtr<ID3D11DeviceContext> ctx;
ComPtr<ID3D11ComputeShader> shader;
ComPtr<ID3D11Buffer> input,weights,output,readback;
ComPtr<ID3D11UnorderedAccessView> views[3];
const char program[]=R"(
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
)";
#define CHECK(call) if(FAILED(call))return __LINE__
extern "C" __declspec(dllexport) int init(){
    ComPtr<IDXGIFactory1> factory;
    CHECK(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
    ComPtr<IDXGIAdapter1> adapter;
    for(UINT i=0;;i++){
        CHECK(factory->EnumAdapters1(i,adapter.ReleaseAndGetAddressOf()));
        DXGI_ADAPTER_DESC1 d={};
        CHECK(adapter->GetDesc1(&d));
        if(d.VendorId==0x10de){fprintf(stderr,"GPU: %ls\n",d.Description);fflush(stderr);break;}
    }
    CHECK(D3D11CreateDevice(adapter.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,0,nullptr,0,
        D3D11_SDK_VERSION,&device,nullptr,&ctx));
    ComPtr<ID3DBlob> code,err;
    if(FAILED(D3DCompile(program,sizeof(program)-1,nullptr,nullptr,nullptr,"main","cs_5_0",0,0,&code,&err))){
        if(err)puts((char*)err->GetBufferPointer());
        return __LINE__;
    }
    CHECK(device->CreateComputeShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&shader));
    ctx->CSSetShader(shader.Get(),nullptr,0);
    UINT sizes[]={200*batch,1056,1056*(batch/8)};
    ComPtr<ID3D11Buffer>* buffers[]={&input,&weights,&output};
    for(int i=0;i<3;i++){
        D3D11_BUFFER_DESC d={sizes[i]*4,D3D11_USAGE_DEFAULT,D3D11_BIND_UNORDERED_ACCESS,0,D3D11_RESOURCE_MISC_BUFFER_STRUCTURED,4};
        CHECK(device->CreateBuffer(&d,nullptr,buffers[i]->GetAddressOf()));
        CHECK(device->CreateUnorderedAccessView(buffers[i]->Get(),nullptr,&views[i]));
        ctx->CSSetUnorderedAccessViews(i,1,views[i].GetAddressOf(),nullptr);
    }
    D3D11_BUFFER_DESC d={1056*(batch/8)*4,D3D11_USAGE_STAGING,0,D3D11_CPU_ACCESS_READ};
    CHECK(device->CreateBuffer(&d,nullptr,&readback));
    return 0;
}
#pragma comment(lib,"dxgi.lib")
extern "C" __declspec(dllexport) int gradients(float* x,float* w,float* g){
    ctx->UpdateSubresource(input.Get(),0,nullptr,x,0,0);
    ctx->UpdateSubresource(weights.Get(),0,nullptr,w,0,0);
    ctx->Dispatch(batch/8,1,1);
    ctx->CopyResource(readback.Get(),output.Get());
    D3D11_MAPPED_SUBRESOURCE m;
    CHECK(ctx->Map(readback.Get(),0,D3D11_MAP_READ,0,&m));
    memcpy(g,m.pData,1056*(batch/8)*4);
    ctx->Unmap(readback.Get(),0);
    return 0;
}
