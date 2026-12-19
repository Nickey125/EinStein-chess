"""Paired differences. One independent row per opposing layout and dice seed."""
from pathlib import Path
import numpy as np,sys
base=Path(__file__).resolve().parent
for side,name in enumerate(['red','blue']):
    ids=np.atleast_1d(np.loadtxt(base/(name+sys.argv[1]+'.txt'),dtype=int))
    rows=np.array([list(map(int,line.split()[2:])) for line in (base/(sys.argv[2]+'.txt')).read_text().splitlines()[side::2]])
    assert rows.shape[1]==len(ids)
    d=rows-rows[:,0:1]
    for i,code in enumerate(ids):
        z=d[:,i]
        print(name,code,rows[:,i].sum(),len(z),'win %.3f%% gain %+.3f +/- %.3f pp'%(100*rows[:,i].mean(),100*z.mean(),196*z.std(ddof=1)/np.sqrt(len(z))),sum(z>0),sum(z<0))
