"""[PowerByGPT] Cold-start paired match on Windows. Run from the project directory."""
import concurrent.futures as cf
import argparse,ctypes as C,itertools,json,random,subprocess,time,hashlib
from pathlib import Path
class Memory(C.Structure):
    _fields_=[("cb",C.c_uint32),("faults",C.c_uint32),("peak",C.c_size_t),("rest",C.c_size_t*7)]
versions=("V31","V32")
exe={v:Path("x64/cold"+v+".exe") for v in versions}
layouts=list(itertools.permutations(range(1,7)))
cells=[(0,0),(0,1),(0,2),(1,0),(1,1),(2,0)]
regions=[cells,[(4-x,4-y) for x,y in cells]]
def legal(board,s,d):
    sign=1-2*s
    ids={p*sign:(x,y) for x,row in enumerate(board) for y,p in enumerate(row) if p*sign>0}
    options={max((p for p in ids if p<=d),default=0),min((p for p in ids if p>=d),default=0)}-{0}
    moves={}
    for p in options:
        x,y=ids[p]
        for dx,dy in [(0,sign),(sign,0),(sign,sign)]:
            u,v=x+dx,y+dy
            if 0<=u<5 and 0<=v<5:
                moves[x,y,u,v]=(u==v==4-4*s or (board[u][v]*sign<0 and sum(z*sign<0 for r in board for z in r)==1))
    return moves

def run(v,core,payload):
    raw=json.dumps(payload,separators=(',',':')).encode()+b'\n'
    start=time.perf_counter()
    p=subprocess.Popen([exe[v]],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,creationflags=subprocess.CREATE_NO_WINDOW)
    handle=C.c_void_p(int(p._handle))
    if not C.windll.kernel32.SetProcessAffinityMask(handle,C.c_size_t(1<<core)):
        if p.poll() is None:
            p.kill();p.wait();raise OSError("cannot bind processor")
    try:out,err=p.communicate(raw,timeout=1.1)
    except subprocess.TimeoutExpired:
        p.kill();out,err=p.communicate()
    ms=(time.perf_counter()-start)*1000
    mem=Memory()
    if not C.windll.psapi.GetProcessMemoryInfo(handle,C.byref(mem),C.sizeof(mem)):raise OSError("peak memory")
    info=dict(engine=v,ms=round(ms,3),peak=mem.peak,depth=0,nodes=0)
    if ms>1000:return info,'timeout'
    if mem.peak>256*1024**2:return info,'memory'
    if p.returncode:return info,'exit'
    try:
        if err.strip():info['depth'],info['nodes']=map(int,err.split())
        a=json.loads(out)['response']
        m=[a[k] for k in ('x0','y0','x1','y1')]
        if not all(type(i)==int for i in m):return info,'format'
        info['move']=m
    except (KeyError,TypeError,ValueError):return info,'format'
    return info,None

def game(core,codes,dice,red):
    board=[[0]*5 for _ in range(5)]
    history=[]
    for s in range(2):
        for (x,y),p in zip(regions[s],layouts[codes[s]]):board[x][y]=(1-2*s)*p
        history.append(dict(requests=[dict(color=s,phase='layout',region=regions[s])],responses=[dict(code=codes[s])]))
    last=[-1]*4
    steps=[]
    for ply,d in enumerate(dice):
        s=ply%2
        v=versions[red^s]
        req=dict(phase="move",color=s,board=[r[:] for r in board],dice=d,red_code=codes[0],blue_code=codes[1],opp_code=codes[1-s])
        req.update(zip(('lastx0','lasty0','lastx1','lasty1'),last))
        history[s]['requests'].append(req)
        step,reason=run(v,core,history[s])
        steps.append(step)
        step['die']=d
        moves=legal(board,s,d)
        if not reason:
            last=step['move']
            m=tuple(last)
            if m not in moves:reason='illegal'
            elif any(moves.values()) and not moves[m]:raise RuntimeError('missed immediate win')
        if reason:
            return dict(red=versions[red],winner=versions[1^(red^s)],reason=reason,steps=steps)
        history[s]['responses'].append(dict(zip(('x0','y0','x1','y1'),last)))
        x,y,u,w=last
        board[u][w],board[x][y]=board[x][y],0
        if moves[m]:return dict(red=versions[red],winner=v,reason='goal' if u==w==4-4*s else 'capture',steps=steps)
    raise RuntimeError('excessive game length')

def worker(core):
    for i in range(core,args.pairs,args.workers):
        path=folder/f'pair{i:05}.json'
        if path.exists():continue
        rng=random.Random(args.seed+i)
        codes=[rng.randrange(720) for _ in range(2)]
        dice=[rng.randint(1,6) for _ in range(96)]
        games=[game(core,codes,dice,red) for red in ((i//args.workers)%2,1-(i//args.workers)%2)]
        temp=path.with_suffix('.tmp')
        temp.write_text(json.dumps(dict(pair=i,core=core,codes=codes,dice=dice,games=games)),encoding='utf8')
        temp.replace(path)
        if core==0:print('completed pairs',len(list(folder.glob('pair*.json'))),flush=True)

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--pairs',type=int,default=160)
    parser.add_argument('--workers',type=int,default=16)
    parser.add_argument('--seed',type=int,default=326071)
    parser.add_argument('--folder',default='matches32')
    parser.add_argument('--neural',action='store_true')
    args=parser.parse_args()
    if args.neural:
        versions=('V32','V4')
        exe={v:Path('x64/Botzone'+v+'.exe') for v in versions}
    folder=Path(args.folder);folder.mkdir(exist_ok=True)
    config=dict(seed=args.seed,workers=args.workers,sha256={v:hashlib.sha256(p.read_bytes()).hexdigest() for v,p in exe.items()})
    meta=folder/'config.json'
    if meta.exists() and json.loads(meta.read_text())!=config:raise ValueError('Different binary or seed: choose another --folder')
    meta.write_text(json.dumps(config,indent=2))
    with cf.ThreadPoolExecutor(args.workers) as pool:list(pool.map(worker,range(args.workers)))

