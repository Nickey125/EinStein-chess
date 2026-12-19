"""Cold-start paired layout trial. Both sides run the same V3.2 executable."""
import sys,random,json,hashlib,concurrent.futures as cf
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import coldArena as arena
folder=Path('OpeningLab/cold604')
folder.mkdir(exist_ok=True)
seed=530612
workers=8
exe=Path('x64/BotzoneV32.exe')
arena.exe={v:exe for v in arena.versions}
meta=dict(seed=seed,workers=workers,sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),red=[0,604])
config=folder/'config.json'
if config.exists() and json.loads(config.read_text())!=meta:raise ValueError('config mismatch')
config.write_text(json.dumps(meta))
def worker(core):
    for i in range(core,32,workers):
        f=folder/f'pair{i}.json'
        if f.exists():continue
        rng=random.Random(seed+i)
        opp=rng.randrange(720)
        dice=[rng.randint(1,6) for _ in range(96)]
        results={}
        for code in ([604,0] if i%2 else [0,604]):
            g=arena.game(core,[code,opp],dice,0)
            # Convert test harness placeholders to actual player colors.
            for a in g['steps']:a['engine']='V32'
            results[code]=dict(redWon=g['winner']==g['red'],reason=g['reason'],steps=g['steps'])
        f.write_text(json.dumps(dict(index=i,blue=opp,dice=dice,games=results)))
        if not core:print('pairs',len(list(folder.glob('pair*.json'))),flush=True)
with cf.ThreadPoolExecutor(workers) as pool:list(pool.map(worker,range(workers)))
