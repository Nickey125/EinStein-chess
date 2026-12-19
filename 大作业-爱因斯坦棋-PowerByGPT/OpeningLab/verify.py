import sys, itertools,subprocess,json,random,time
rng=random.Random(87)
b=[[0]*5 for _ in range(5)]
times=[]
def run(s,**req):
    history[s]["requests"].append(dict(req,color=s))
    start=time.perf_counter()
    result=json.loads(subprocess.check_output([sys.argv[1] if len(sys.argv)>1 else "x64/Botzone.exe"],input=(json.dumps(history[s])+"\n").encode(),timeout=3))["response"]
    times.append(time.perf_counter()-start)
    history[s]["responses"].append(result)
    return result
history=[dict(requests=[],responses=[]) for _ in range(2)]
for s in range(2):
    cells=[(0,0),(0,1),(0,2),(1,0),(1,1),(2,0)]
    if s:cells=[(4-x,4-y) for x,y in cells]
    code=run(s,phase="layout",region=cells)["code"]
    assert code==[604,108][s]
    for (x,y),p in zip(cells,list(itertools.permutations(range(1,7)))[code]):b[x][y]=p*(1-2*s)
for k in range(96):
    s=k%2
    d=rng.randint(1,6)
    a=run(s,phase="move",board=[r[:] for r in b],dice=d)
    x,y,u,v=[a[q] for q in ("x0","y0","x1","y1")]
    step=1-2*s
    assert all(0<=z<5 for z in (x,y,u,v))
    assert (u-x,v-y) in [(step,step),(step,0),(0,step)]
    ids=[step*p for r in b for p in r if step*p>0]
    assert step*b[x][y] in (max((i for i in ids if i<=d),default=0),min((i for i in ids if i>=d),default=0)) and b[x][y]
    b[u][v],b[x][y]=b[x][y],0
    if u==v==4-4*s or not any(p*step<0 for r in b for p in r):break
else:raise AssertionError
for s in range(2):
    for capture in (True,False):
        board=[[0]*5 for _ in range(5)]
        t=1-2*s
        x,y=(2,1) if capture else (3,3)
        if s:x,y=4-x,4-y
        board[x][y]=6*t
        board[2][2]=t
        board[x+t][y+t if not capture else y]=-3*t
        if not capture:board[1][3]=-4*t
        a=run(s,phase="move",board=board,dice=3)
        assert a==dict(x0=x,y0=y,x1=x+t,y1=y if capture else y+t),a
print(k+1,"plies",len(times),"calls",max(times),"max seconds")

