import numpy as np
from pathlib import Path
base=Path(__file__).resolve().parent
for s,name in enumerate(['red','blue']):
    ids=np.loadtxt(base/(name+'.txt'),dtype=int)
    chosen=[int(ids[0])]
    vals=[]
    for file,n in zip(('all','three','four','five'),(720,720,48,48)):
        if not (base/(file+'.bin')).exists():continue
        a=np.fromfile(base/(file+'.bin'),'f').reshape(n,n).astype(float)
        a=a if s==0 else -a.T
        if n==720:a=a[ids]
        mean=a.mean(1)
        vals.append(mean)
        best=mean.argmax()
        print(name,file,ids[best],round(mean[best],6),'old',round(mean[0],6),'gain',round(mean[best]-mean[0],6),'maximin',ids[a.min(1).argmax()])
    for x in [vals[-1],vals[-2],sum(vals),vals[1]]:
        for j in np.argsort(-x)[:2]:
            if ids[j] not in chosen:chosen.append(int(ids[j]))
    if len(vals)==4:
        out=chosen[:5]
        print(name,out)
        np.savetxt(base/(name+'Short.txt'),out,fmt='%d')
