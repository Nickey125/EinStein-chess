import json,subprocess,itertools
from pathlib import Path
p=list(itertools.permutations(range(1,7)))
cells=[(0,0),(0,1),(0,2),(1,0),(1,1),(2,0)]
b=[[0]*5 for _ in range(5)]
for (x,y),r,v in zip(cells,p[604],p[108]):
    b[x][y]=r
    b[4-x][4-y]=-v
for d in range(1,7):
    request=dict(requests=[dict(phase="move",board=b,color=0,dice=d)],responses=[])
    proc=subprocess.run(['x64/stats41.exe'],input=json.dumps(request).encode(),capture_output=True,check=True,timeout=3)
    used,hits,visits=map(int,proc.stderr.split())
    print(d,used,hits,visits,round(100*hits/(hits+used),2))
