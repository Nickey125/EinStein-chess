from pathlib import Path
import sys,numpy as np
base=Path(__file__).resolve().parent
root=base.parent
H=int(sys.argv[1])
assert H in (32,64)
def read(p):return p.read_text(encoding='utf-8-sig')
def write(p,s):p.write_text(s,encoding='utf-8-sig',newline='\n')
def encode(values,bits):
    scale=float(abs(values).max())/((1<<(bits-1))-1)
    q=np.rint(values.astype(float)/scale).astype(int)+(1<<(bits-1))
    acc=n=0
    chars=[]
    for v in q:
        acc|=int(v)<<n;n+=bits
        while n>=6:
            u=acc&63
            chars.append(chr(48+u+(u>=44)))
            acc>>=6;n-=6
    if n:chars.append(chr(48+acc+(acc>=44)))
    raw=''.join(chars)
    return ''.join('"'+raw[i:i+120]+'",\n' for i in range(0,len(raw),120)),format(scale,'.10e')+'f'
def value():
    vals=np.fromfile(root/f'x64/v5_{H}.raw','<f')
    assert len(vals)==512*H+1 and np.isfinite(vals).all()
    rows,scale=encode(vals,10 if H==64 else 16)
    bits=10 if H==64 else 16
    return '''// PowerByGPT V5 packed value network. Low bits first, decoded once.
static const Net model=[](){
    static const char rows[][121]={
'''+rows+'''    };
    unsigned pos=0,acc=0,n=0;
    auto next=[&](){
        while(n<BITS){
            unsigned c=rows[pos/120][pos%120];++pos;
            acc|=(c-48-(c>92))<<n;n+=6;
        }
        int q=int(acc&((1u<<BITS)-1))-(1<<(BITS-1));
        acc>>=BITS;n-=BITS;
        return q*SCALE;
    };
    Net net={};
    for(auto& row:net.w)for(auto& v:row)v=next();
    for(auto& v:net.out)v=next();
    net.skip=next();return net;
}();
'''.replace('BITS',str(bits)).replace('SCALE',scale)
def engine(s):
    s=s[:s.index('// [PowerByGPT] trainV3.cpp')]+value()+s[s.index('#endif\n#ifndef EINSTEIN_CLASSIC'):]
    if H==64:
        s=s.replace('width=32, inputs','width=64, inputs')
        i=s.index('        __m128 acc[8]')
        j=s.index('#else',i)
        s=s[:i]+'''        for(int start=0;start<width;start+=32){
            __m128 acc[8]={};
            for(int i=0;i<f.n;i++){
                const float* row=w[f.index[i]]+start;
                for(int k=0;k<8;k++)acc[k]=_mm_add_ps(acc[k],_mm_loadu_ps(row+4*k));
            }
            for(int k=0;k<8;k++)_mm_storeu_ps(h+start+4*k,
                _mm_mul_ps(_mm_loadu_ps(out+start+4*k),_mm_max_ps(acc[k],_mm_setzero_ps())));
        }
'''+s[j:]
    return s
def policy(s):
    s=s.replace('float x[12];','float x[32];')
    i=s.index('            float value=1;')
    s=s[:i]+s[i:].replace('float value=1;','float value=1,latent[width]={};',1).replace('float h[width]={};\n                value=-.985f*model.forward(f,h);','''value=-.985f*model.forward(f,latent);
#ifndef EINSTEIN_SIMD
                for(int k=0;k<16;k++)latent[k]=model.out[k]*std::max(0.f,latent[k]);
#endif''',1)
    s=s.replace('        }\n    }\n    return n;\n}\nconstexpr float policy[104]', '''            for(int k=0;k<16;k++)out[n-1].x[k+12]=latent[k];
            out[n-1].x[28]=float(exact);
            out[n-1].x[29]=float(d.a[die]!=d.b[die]);
        }
    }
    float top=-2,mean=0;
    for(int i=0;i<n;i++){top=std::max(top,out[i].x[0]);mean+=out[i].x[0];}
    for(int i=0;i<n;i++){
        out[i].x[30]=std::max(-3.f,8*(out[i].x[0]-top));
        out[i].x[31]=mean/n;
    }
    return n;
}
constexpr float policy[104]''')
    assert 'x[31]=mean/n' in s
    return s
for kind in ['ai','Botzone']:
    s=policy(engine(read(root/'Hybrid41'/(kind+'V41.cpp'))))
    s=s.replace('aiV41','aiV5').replace('PowerByGPT V4.1','PowerByGPT V5')
    if len(sys.argv)==2:
        if kind=='ai':write(base/'student.cpp',s)
    else:
        weights=np.fromfile(root/'x64/policy5.raw','<f')
        assert weights.size==1056 and np.isfinite(weights).all()
        rows,scale=encode(weights,16)
        pol='''static const auto policy=[](){
    static const char rows[][121]={
'''+rows+'''    };
    unsigned pos=0,acc=0,n=0;
    std::array<float,1056> p;
    for(float& v:p){
        while(n<16){
            unsigned c=rows[pos/120][pos%120];++pos;
            acc|=(c-48-(c>92))<<n;n+=6;
        }
        v=(int(acc&65535)-32768)*SCALE;
        acc>>=16;n-=16;
    }
    return p;
}();
}
namespace {
float logit(const Action& a){
    float h[32]={};
    for(int k=0;k<32;k++)for(int j=0;j<32;j++)h[j]+=a.x[k]*policy[k*32+j];
    float z=0;
    for(int j=0;j<32;j++)z+=std::max(0.f,h[j])*policy[1024+j];
    return z;
}
'''.replace("SCALE",scale)
        s=s[:s.index('constexpr float policy[104]')]+pol+s[s.index('struct Branch {'):]
        write(base/(kind+'V5.cpp'),s)
