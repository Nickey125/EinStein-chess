"""PowerByGPT V5: soft policy distillation on the deployed value features."""
from pathlib import Path
import time, ctypes as ct,numpy as np
rng=np.random.default_rng(52341)
batch=4096
data=np.fromfile('x64/policy5.bin','<f').reshape(-1,200)
assert np.isfinite(data).all() and np.all((data[:,1]>=2)&(data[:,1]<=6))
def softmax(z,d):
    z[np.arange(6)>=d[:,1,None]]=-1e8
    y=np.exp(z-z.max(1,keepdims=True))
    return y/y.sum(1,keepdims=True)
data[:,2:8]=softmax(data[:,2:8]/.05,data)
train,val,test=[data[data[:,0]==s] for s in range(3)]
del data
print('train/val/test',len(train),len(val),len(test))
w=rng.normal(0,.19,1056).astype('f')
def forward(d):
    x=d[:,8:].reshape(-1,6,32)
    h=np.maximum(0,x@w[:1024].reshape(32,32))
    return x,h,softmax(h@w[1024:],d)
def cpu(d):
    x,h,p=forward(d)
    dz=p-d[:,2:8]
    dh=dz[:,:,None]*w[1024:]*(h>0)
    rows=np.concatenate([(x.transpose(0,2,1)@dh).reshape(len(d),1024),(h*dz[:,:,None]).sum(1)],1)
    return rows.reshape(-1,8,1056).sum(1)
def metrics(d):
    x,h,p=forward(d)
    y=d[:,2:8]
    static=np.where(np.arange(6)>=d[:,1,None],-10,x[:,:,0]).argmax(1)
    return -(y*np.log(p+1e-12)).sum(1).mean().item(),(p.argmax(1)==y.argmax(1)).mean().item(),(static==y.argmax(1)).mean().item()
lib=ct.CDLL(str(Path('x64/gpu5.dll').resolve()))
status=lib.init()
if status:raise RuntimeError(status)
lib.gradients.argtypes=[np.ctypeslib.ndpointer(dtype=np.float32,flags='C_CONTIGUOUS')]*3
g=np.empty((batch//8,1056),'f')
def grad(d):
    assert d.shape==(batch,200) and w.shape==(1056,)
    status=lib.gradients(d,w,g)
    if status:raise RuntimeError(status)
    return g
d=train[:batch]
err=np.abs(cpu(d)-grad(d))
print('CPU vs GPU max/mean grad error',err.max(),err.mean())
assert err.max()<1e-4
start=time.perf_counter()
m=v=step=0
best=1e10
for epoch in range(14):
    order=rng.permutation(len(train))
    for i in range(0,len(order)-batch+1,batch):
        a=grad(train[order[i:i+batch]]).sum(0)/batch
        step+=1
        m=.9*m+.1*a
        v=.999*v+.001*a*a
        w-=(.009/(1+.22*epoch))*(m/(1-.9**step))/(np.sqrt(v/(1-.999**step))+1e-7)
    loss,acc,_=metrics(val)
    if loss<best:
        selected=w.copy()
        best=loss
    print('epoch',epoch+1,loss,acc,flush=True)
w=selected
print('elapsed',time.perf_counter()-start,'test CE/top1/static',metrics(test))
w.tofile('x64/policy5.raw')
