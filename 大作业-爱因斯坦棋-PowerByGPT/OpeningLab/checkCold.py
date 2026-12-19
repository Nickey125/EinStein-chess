"""Verify completed pairs and report paired changes on cold-start games."""
from pathlib import Path
import json,collections,random,sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from coldArena import legal,regions,layouts
folder=Path(__file__).resolve().parent/'cold604'
meta=json.loads((folder/'config.json').read_text())
w=collections.Counter()
times=[]
peaks=[]
reasons=collections.Counter()
for f in folder.glob('pair*.json'):
    p=json.loads(f.read_text())
    rng=random.Random(meta['seed']+p['index'])
    assert p['blue']==rng.randrange(720) and p['dice']==[rng.randint(1,6) for _ in range(96)]
    for code,g in p['games'].items():
        reasons[g['reason']]+=1
        b=[[0]*5 for _ in range(5)]
        for side,c in enumerate([int(code),p['blue']]):
            for (x,y),v in zip(regions[side],layouts[c]):b[x][y]=v*(1-2*side)
        for i,a in enumerate(g['steps']):
            times.append(a['ms'])
            peaks.append(a['peak'])
            assert a['die']==p['dice'][i]
            last=i+1==len(g['steps'])
            if last and g['reason'] not in ('goal','capture'):
                assert g['redWon']==bool(i%2)
                break
            moves=legal(b,i%2,a['die'])
            x,y,u,v=a['move']
            assert moves[x,y,u,v]==last==any(moves.values())
            b[u][v],b[x][y]=b[x][y],0
            if last:assert g['redWon']==(i%2==0)
    w[tuple(p['games'][str(k)]['redWon'] for k in meta['red'])]+=1
print('pairs',sum(w.values()),'baseline wins',w[1,1]+w[1,0],'new wins',w[1,1]+w[0,1],w)
print('calls',len(times),'max ms',max(times),'peak MiB',max(peaks)/2**20,reasons)
