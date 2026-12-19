"""Run after both cold arenas and the fixed-depth head-to-head trials."""
import json,sys,collections
from pathlib import Path
import numpy as np
base=Path(__file__).resolve().parent
sys.path.insert(0,str(base.parent))
from coldArena import legal,regions,layouts
folder=base/'coldPair'
pairs=[]
reasons=collections.Counter()
steps=[]
for f in sorted(folder.glob("pair*.json")):
    record=json.loads(f.read_text())
    wins=[]
    for g in record['games']:
        reasons[g['reason']]+=1
        b=[[0]*5 for _ in range(5)]
        for side,c in enumerate(g['codes']):
            for (x,y),v in zip(regions[side],layouts[c]):b[x][y]=v*(1-2*side)
        for i,a in enumerate(g['steps']):
            steps.append(a)
            assert record['dice'][i]==a['die']
            assert (a['engine']==g['red'])==(i%2==0)
            last=i+1==len(g['steps'])
            if last and g['reason'] not in ('goal','capture'):
                assert a['engine']!=g['winner']
                break
            moves=legal(b,i%2,a['die'])
            x,y,u,v=a['move']
            assert moves[x,y,u,v]==last==any(moves.values())
            b[u][v],b[x][y]=b[x][y],0
            if last:assert a['engine']==g['winner']
        wins.append((g['red']=='V32Opening',g['winner']=='V32Opening'))
    assert sorted(x for x,_ in wins)==[False,True]
    pairs.append([int(y) for x,y in sorted(wins,reverse=True)])
def summary(x):
    a=x.mean(1)
    print('pairs, red, blue, total, rate',len(x),*x.sum(0),x.sum(),x.mean())
    print('paired normal 95% halfwidth',1.96*a.std(ddof=1)/np.sqrt(len(x)))
    print('W/D/L',*(int(np.sum(a==j)) for j in [1,.5,0]))
for f in ['pairs.txt','pairs3.txt']:
    if (base/f).exists():summary(np.loadtxt(base/f,int))
if pairs:
    summary(np.array(pairs))
    print(reasons)
    for v in ['V32','V32Opening']:
        q=[a for a in steps if a['engine']==v]
        print(v,len(q),max(a['ms'] for a in q),max(a['peak'] for a in q)/2**20)
