"""Screen layouts on two full matrices, keeping distinct symmetry classes."""
import numpy as np, itertools
from pathlib import Path
base=Path(__file__).resolve().parent
p=list(itertools.permutations(range(1,7)))
def group(i):
    a=p[i]
    b=tuple(a[j] for j in (0,3,5,1,4,2))
    return sorted(set(p.index(x) for y in (a,b) for x in (y,tuple(7-j for j in y))))
def unique(order,mandatory,k):
    out=list(mandatory)
    for i in order:
        if len(out)>=k:break
        if not set(group(i)).intersection(out):out.append(int(i))
    return out
A,B=[np.fromfile(base/f,'f').reshape(720,720).astype(float) for f in ('all.bin','three.bin')]
for side,(name,old) in enumerate([('red',0),('blue',602)]):
    a,b=[(m if not side else -m.T).mean(1) for m in (A,B)]
    candidates=[old] if not side else [old,0]
    for score,n in [(b,24),(a,36),(a+b,48)]:
        candidates=unique(np.argsort(-score),candidates,n)
    print(name,'top2/3',a.argmax(),b.argmax(),'corr',np.corrcoef(a,b)[0,1],'old',a[old],b[old])
    print(candidates[:8])
    np.savetxt(base/(name+'.txt'),candidates,fmt='%d')
