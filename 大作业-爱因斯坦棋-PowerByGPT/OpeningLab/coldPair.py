"""Use each executable's actual layout response. New/old swap colors per seed."""
import sys,random,json,hashlib,concurrent.futures as cf
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import coldArena as a
folder=Path('OpeningLab/coldPair')
folder.mkdir(exist_ok=True)
a.versions=('V32','V32Opening')
a.exe=dict(V32=Path('x64/BotzoneV32.exe'),V32Opening=Path('x64/BotzoneV32_R604B108.exe'))
seed=7077312
workers=8
meta=dict(seed=seed,workers=workers,sha256={v:hashlib.sha256(path.read_bytes()).hexdigest() for v,path in a.exe.items()})
config=folder/'config.json'
if config.exists() and json.loads(config.read_text())!=meta:raise ValueError('config mismatch')
config.write_text(json.dumps(meta))
def worker(core):
    for i in range(core,32,workers):
        f=folder/f'pair{i}.json'
        if f.exists():continue
        rng=random.Random(seed+i)
        dice=[rng.randint(1,6) for _ in range(96)]
        games=[]
        for red in (i%2,1-i%2):
            codes=[]
            for side in range(2):
                v=a.versions[red^side]
                req=dict(phase='layout',color=side,region=a.regions[side])
                raw=a.subprocess.check_output([a.exe[v]],input=(json.dumps(dict(requests=[req],responses=[]))+'\n').encode(),timeout=1,creationflags=a.subprocess.CREATE_NO_WINDOW)
                code=json.loads(raw)['response']['code']
                assert code==[[0,602],[604,108]][red^side][side]
                codes.append(code)
            g=a.game(core,codes,dice,red)
            g['codes']=codes
            games.append(g)
        f.write_text(json.dumps(dict(index=i,dice=dice,games=games)))
        if core==0:print('completed',len(list(folder.glob('pair*.json'))),flush=True)
with cf.ThreadPoolExecutor(workers) as pool:list(pool.map(worker,range(workers)))
