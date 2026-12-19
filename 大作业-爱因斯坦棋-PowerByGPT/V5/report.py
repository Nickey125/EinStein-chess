"""Replay V5 paired games, verify legal moves and immediate wins."""
from pathlib import Path
import sys,random,json,statistics,collections,math
from itertools import chain
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from coldArena import layouts,regions,legal
folder=Path(__file__).resolve().parent/(sys.argv[1] if len(sys.argv)>1 else 'matches')
meta=json.loads((folder/'config.json').read_text())
pairs=[]
common=collections.defaultdict(list)
for f in sorted(folder.glob('pair*.json')):
    p=json.loads(f.read_text())
    i=p['pair']
    rng=random.Random(meta['seed']+i)
    assert p['codes']==([rng.randrange(720) for _ in range(2)] if i%2 else [604,108])
    assert p['dice']==[rng.randint(1,6) for _ in range(96)]
    assert sorted(g['red'] for g in p['games'])==['V41','V5']
    for g in p['games']:
        b=[[0]*5 for _ in range(5)]
        for side,c in enumerate(p['codes']):
            for (x,y),v in zip(regions[side],layouts[c]):b[x][y]=v*(1-2*side)
        for k,a in enumerate(g['steps']):
            assert a['die']==p['dice'][k] and (a['engine']==g['red'])==(k%2==0)
            last=k==len(g['steps'])-1
            if last and g['reason'] not in ('goal','capture'):
                assert g['winner']!=a['engine']
                break
            a['count']=sum(v!=0 for row in b for v in row)
            x,y,u,v=a['move']
            opts=legal(b,k%2,a['die'])
            assert opts[x,y,u,v]==last==any(opts.values())
            b[u][v],b[x][y]=b[x][y],0
            if last:assert a['engine']==g['winner']
    for a,b in zip(*(g['steps'] for g in p['games'])):
        if not ('move' in a and 'move' in b):break
        n=a['count']
        group='7+' if n>6 else '5-6' if n>4 else str(n)
        for m in [a,b]:common[group,m['engine']].append(m['ms'])
        if a['move']!=b['move']:break
    pairs.append(p)
for tag,group in [('fixed',[p for p in pairs if p['pair']%2==0]),('random',[p for p in pairs if p['pair']%2]),('all',pairs)]:
    if not group:continue
    w=[sum(g['winner']=='V5' for g in p['games']) for p in group]
    n=len(group)
    rand=random.Random(4101)
    boot=sorted(sum(rand.choices(w,k=n))/(2*n) for _ in range(10000))
    print(tag,n,'wins',sum(w),'W/D/L',w.count(2),w.count(1),w.count(0),'CI',boot[250],boot[9749])
games=[g for p in pairs for g in p['games']]
print(collections.Counter(g['reason'] for g in games))
for v in ['V41','V5']:
    steps=[m for g in games for m in g['steps'] if m['engine']==v]
    times=sorted(a['ms'] for a in steps)
    print(v,'red wins',sum(g['red']==g['winner']==v for g in games),'calls',len(times),'mean/p99/max',statistics.mean(times),times[math.ceil(.99*len(times))-1],max(times),'peak MiB',max(m['peak'] for m in steps)/2**20,'timeouts',sum(t>1000 for t in times))
for k,x in sorted(common.items()):print(k,len(x),round(statistics.mean(x),2))

clean=[p for p in pairs if all(g['reason'] in ('goal','capture') for g in p['games'])]
print('clean',len(clean),'pairs wins',sum(g['winner']=='V5' for p in clean for g in p['games']))
