// [PowerByGPT] Offline GPU training only. Each lane differentiates one position.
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
RWStructuredBuffer<float> x:register(u0);
RWStructuredBuffer<float> w:register(u1);
RWStructuredBuffer<float> grad:register(u2);
[numthreads(64,1,1)]
void main(uint3 tid:SV_DispatchThreadID){
    uint i=tid.x*80,n=(uint)x[i+1],offset=tid.x*104;
    float z[6],h[48],largest=-1e9;
    for(uint a=0;a<n;a++){
        z[a]=0;
        [unroll] for(uint j=0;j<8;j++){
            float v=0;
            [unroll] for(uint k=0;k<12;k++)v+=x[i+8+12*a+k]*w[8*k+j];
            h[a*8+j]=max(0,v);
            z[a]+=h[a*8+j]*w[96+j];
        }
        largest=max(largest,z[a]);
    }
    float sum=0;
    for(uint a=0;a<n;a++){z[a]=exp(z[a]-largest);sum+=z[a];}
    [unroll] for(uint j=0;j<8;j++){
        float dw=0,g[12];
        [unroll] for(uint k=0;k<12;k++)g[k]=0;
        for(uint a=0;a<n;a++){
            float delta=z[a]/sum-x[i+2+a];
            dw+=delta*h[a*8+j];
            float dh=h[a*8+j]>0?delta*w[96+j]:0;
            [unroll] for(uint k=0;k<12;k++)g[k]+=dh*x[i+8+12*a+k];
        }
        grad[offset+96+j]=dw;
        [unroll] for(uint k=0;k<12;k++)grad[offset+8*k+j]=g[k];
    }
})";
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
    UINT sizes[]={80*batch,104,104*batch};
    ComPtr<ID3D11Buffer>* buffers[]={&input,&weights,&output};
    for(int i=0;i<3;i++){
        D3D11_BUFFER_DESC d={sizes[i]*4,D3D11_USAGE_DEFAULT,D3D11_BIND_UNORDERED_ACCESS,0,D3D11_RESOURCE_MISC_BUFFER_STRUCTURED,4};
        CHECK(device->CreateBuffer(&d,nullptr,buffers[i]->GetAddressOf()));
        CHECK(device->CreateUnorderedAccessView(buffers[i]->Get(),nullptr,&views[i]));
        ctx->CSSetUnorderedAccessViews(i,1,views[i].GetAddressOf(),nullptr);
    }
    D3D11_BUFFER_DESC d={104*batch*4,D3D11_USAGE_STAGING,0,D3D11_CPU_ACCESS_READ};
    CHECK(device->CreateBuffer(&d,nullptr,&readback));
    return 0;
}
#pragma comment(lib,"dxgi.lib")
extern "C" __declspec(dllexport) int gradients(float* x,float* w,float* g){
    ctx->UpdateSubresource(input.Get(),0,nullptr,x,0,0);
    ctx->UpdateSubresource(weights.Get(),0,nullptr,w,0,0);
    ctx->Dispatch(batch/64,1,1);
    ctx->CopyResource(readback.Get(),output.Get());
    D3D11_MAPPED_SUBRESOURCE m;
    CHECK(ctx->Map(readback.Get(),0,D3D11_MAP_READ,0,&m));
    memcpy(g,m.pData,batch*104*4);
    ctx->Unmap(readback.Get(),0);
    return 0;
}
