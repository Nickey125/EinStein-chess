"""Replay the first V5 move of each game, plus any later timeout, on a shorter clock."""
import sys,json,concurrent.futures as cf
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import coldArena as a
base=Path(__file__).resolve().parent
a.exe={'V5_620':Path('x64/BotzoneV5_620.exe')}
cases=[]
for path in sorted((base/'matches').glob('pair*.json')):
    p=json.loads(path.read_text())
    for g in p['games']:
        side=int(g['red']!='V5')
        b=[[0]*5 for _ in range(5)]
        for s,c in enumerate(p['codes']):
            for (x,y),v in zip(a.regions[s],a.layouts[c]):b[x][y]=v*(1-2*s)
        history=dict(requests=[dict(phase='layout',color=side,region=a.regions[side])],responses=[dict(code=p['codes'][side])])
        last=[-1]*4
        for i,m in enumerate(g['steps']):
            if i%2==side:
                req=dict(phase='move',color=side,dice=m['die'],board=[r[:] for r in b],red_code=p['codes'][0],blue_code=p['codes'][1],opp_code=p['codes'][1-side])
                req.update(zip(('lastx0','lasty0','lastx1','lasty1'),last))
                history['requests'].append(req)
                if i==side or m['ms']>1000:
                    cases.append((p['pair'],side,json.loads(json.dumps(history)),m))
            if 'move' not in m:break
            last=m['move']
            if i%2==side:history['responses'].append(dict(zip(('x0','y0','x1','y1'),last)))
            x,y,u,v=last;b[u][v],b[x][y]=b[x][y],0
def worker(core):
    out=[]
    for pair,side,payload,m in cases[core::4]:
        step,reason=a.run('V5_620',core,payload)
        if not reason:
            opts=a.legal(payload['requests'][-1]['board'],side,m['die'])
            assert tuple(step['move']) in opts
            assert not any(opts.values()) or opts[tuple(step['move'])]
        out.append(dict(pair=pair,side=side,reason=reason,old=m,step=step))
    return out
with cf.ThreadPoolExecutor(4) as pool:
    results=sum(pool.map(worker,range(4)),[])
(base/'shortClock.json').write_text(json.dumps(results))
print('calls errors peak_ms peak_MiB',len(results),sum(bool(x['reason']) for x in results),max(x['step']['ms'] for x in results),max(x['step']['peak'] for x in results)/2**20)
