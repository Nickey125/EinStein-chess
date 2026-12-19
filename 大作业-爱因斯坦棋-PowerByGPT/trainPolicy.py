"""PowerByGPT V4. GPU or NumPy gradients, Adam on CPU. Run in project directory."""
import numpy as np
import ctypes as ct
import sys,time
from pathlib import Path
rng=np.random.default_rng(4305)
batch=4096
data=np.fromfile("x64/actions.bin",np.float32).reshape(-1,80)
assert np.all((data[:,1]>=2)&(data[:,1]<=6))
def mask(d):
    return np.arange(6)>=d[:,1,None]
def softmax(z,d):
    z[mask(d)]=-1e8
    e=np.exp(z-z.max(1,keepdims=True))
    return e/e.sum(1,keepdims=True)
data[:,2:8]=softmax(data[:,2:8]/.05,data)
train,val,test=[data[data[:,0]==i] for i in range(3)]
print("splits",len(train),len(val),len(test))
w=rng.normal(0,.35,104).astype('f')
def forward(d):
    x=d[:,8:].reshape(-1,6,12)
    h=np.maximum(0,x@w[:96].reshape(12,8))
    return x,h,softmax(h@w[96:],d)
def cpu(d):
    x,h,p=forward(d)
    dz=p-d[:,2:8]
    dh=dz[:,:,None]*w[96:]*(h>0)
    return np.concatenate([(x.transpose(0,2,1)@dh).reshape(len(d),96),(h*dz[:,:,None]).sum(1)],1)
def metric(d):
    x,h,p=forward(d)
    y=d[:,2:8]
    static=np.where(mask(d),-10,x[:,:,0]).argmax(1)
    return -(y*np.log(p+1e-12)).sum(1).mean().item(),(p.argmax(1)==y.argmax(1)).mean().item(),(static==y.argmax(1)).mean().item()
grad=cpu
if "--cpu" not in sys.argv:
    lib=ct.CDLL(str(Path("x64/gpuPolicy.dll").resolve()))
    status=lib.init()
    if status: raise RuntimeError(f"GPU init line {status}")
    lib.gradients.argtypes=[np.ctypeslib.ndpointer(dtype=np.float32,flags='C_CONTIGUOUS')]*3
    def grad(d):
        g=np.empty((batch,104),'f')
        assert d.shape==(batch,80) and w.shape==(104,)
        status=lib.gradients(d,w,g)
        if status: raise RuntimeError(f"GPU map line {status}")
        return g
    d=train[:batch]
    diff=np.abs(cpu(d)-grad(d))
    print("GPU gradient max / mean error",diff.max(),diff.mean())
    assert diff.max()<1e-4
start=time.perf_counter()
best=float("inf")
m=v=step=0
for epoch in range(24):
    order=rng.permutation(len(train))
    for i in range(0,len(order)-batch+1,batch):
        g=grad(train[order[i:i+batch]]).mean(0)
        step+=1
        m=.9*m+.1*g
        v=.999*v+.001*g*g
        w-=.018*(m/(1-.9**step))/(np.sqrt(v/(1-.999**step))+1e-7)
    loss,acc,_=metric(val)
    if loss<best:
        selected=w.copy()
        best=loss
    if epoch%5==0:print(epoch,loss,acc,flush=True)
w=selected
print("seconds",time.perf_counter()-start,"test CE, top1, static",metric(test))
if "--benchmark" in sys.argv: sys.exit(0)
Path("policyWeights.inc").write_text("constexpr float policy[104]={\n"+",\n".join(",".join("%.9ef"%x for x in row) for row in w.reshape(-1,8))+"\n};\n",encoding="ascii")

