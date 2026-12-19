"""Encode V3 weights as three printable digits per signed 16-bit integer."""
from pathlib import Path
import struct,math
root=Path(__file__).resolve().parent
vals=struct.unpack("<16385f",(root/"x64/v3.raw").read_bytes())
assert all(map(math.isfinite,vals))
scale=max(map(abs,vals))/32767
def digit(v):
    return chr(48+v+(v>=44)) # skip backslash
digits=''.join(digit((round(x/scale)+32768 >> b)&63) for x in vals for b in (12,6,0))
chunks=''.join('"'+digits[i:i+120]+'",\n' for i in range(0,len(digits),120))
(root/"weightsV3.inc").write_text("""// [PowerByGPT] trainV3.cpp + encodeV3.py. Packed weights, decoded once.
static const Net model=[](){
    static const char rows[][121]={
"""+chunks+"""    };
    int pos=0;
    auto next=[&](){
        int v=0;
        for(int j=0;j<3;j++){
            int c=rows[pos/120][pos%120];
            ++pos;
            v=64*v+c-48-(c>92);
        }
        return (v-32768)*"""+format(scale,'.10e')+"""f;
    };
    Net net={};
    for(auto& row:net.w)for(auto& x:row)x=next();
    for(auto& x:net.out)x=next();
    net.skip=next();
    return net;
}();
""",encoding='ascii')
