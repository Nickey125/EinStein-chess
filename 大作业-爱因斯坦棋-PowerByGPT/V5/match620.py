"""620ms V5 vs 700ms V4.1, 8 fixed pairs and 8 random pairs."""
import sys,json,random,hashlib,concurrent.futures as cf
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import coldArena as a
a.versions=('V41','V5')
a.exe=dict(V41=Path('x64/BotzoneV41.exe'),V5=Path('x64/BotzoneV5_620.exe'))
folder=Path('V5/shortMatches')
folder.mkdir(exist_ok=True)
seed=5149161
workers=4
meta=dict(seed=seed,workers=workers,sha256={v:hashlib.sha256(path.read_bytes()).hexdigest() for v,path in a.exe.items()})
config=folder/'config.json'
if config.exists() and json.loads(config.read_text())!=meta:raise ValueError('config mismatch')
config.write_text(json.dumps(meta))
def worker(core):
    for i in range(core,16,workers):
        f=folder/f'pair{i:04}.json'
        if f.exists():continue
        rng=random.Random(seed+i)
        codes=[rng.randrange(720) for _ in range(2)] if i%2 else [604,108]
        dice=[rng.randint(1,6) for _ in range(96)]
        first=(i//workers)%2
        games=[a.game(core,codes,dice,red) for red in (first,1-first)]
        tmp=f.with_suffix('.tmp')
        tmp.write_text(json.dumps(dict(pair=i,core=core,codes=codes,dice=dice,games=games)))
        tmp.replace(f)
        if not core:print('completed',len(list(folder.glob('pair*.json'))),flush=True)
with cf.ThreadPoolExecutor(workers) as pool:list(pool.map(worker,range(workers)))
