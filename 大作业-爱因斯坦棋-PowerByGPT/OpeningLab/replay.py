"""Replay only timed-out requests with the uninstrumented executable, serially."""
import json,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import coldArena as arena
root=Path(sys.argv[1] if len(sys.argv)>1 else 'OpeningLab/coldPair')
arena.exe={'V32':Path('x64/BotzoneV32.exe'),'V32Opening':Path('x64/BotzoneV32_R604B108.exe')}
rows=[]
for path in sorted(root.glob('pair*.json')):
    pair=json.loads(path.read_text())

    for g in pair['games']:
        if g['reason']!='timeout':continue
        codes=g['codes']
        s=(len(g['steps'])-1)%2
        b=[[0]*5 for _ in range(5)]
        for side in (0,1):
            for (x,y),p in zip(arena.regions[side],arena.layouts[codes[side]]):
                b[x][y]=(1-2*side)*p
        history=dict(requests=[dict(color=s,phase='layout',region=arena.regions[s])],responses=[dict(code=codes[s])])
        last=[-1]*4
        for k,step in enumerate(g['steps']):
            if k%2==s:
                req=dict(phase='move',color=s,board=[r[:] for r in b],dice=step['die'],red_code=codes[0],blue_code=codes[1],opp_code=codes[1-s])
                req.update(zip(('lastx0','lasty0','lastx1','lasty1'),last))
                history['requests'].append(req)
            if k==len(g['steps'])-1:
                for trial in range(5):
                    result,reason=arena.run(step['engine'],pair['index']%8,history)
                    if not reason:assert tuple(result['move']) in arena.legal(b,s,step['die'])
                    rows.append(dict(pair=pair['index'],red=g['red'],ply=k+1,trial=trial,original=step['ms'],reason=reason,**result))
                break
            last=step['move']
            x,y,u,v=last
            b[u][v],b[x][y]=b[x][y],0
            if k%2==s:history['responses'].append(dict(zip(('x0','y0','x1','y1'),last)))
(root/'recheck.json').write_text(json.dumps(rows,indent=2))
print(len(rows),'serial retries',sum(r['reason'] is not None for r in rows),'failures',max((r['ms'] for r in rows),default=0),'ms peak')
