# Measure cold single-core opening searches. Output diagnostics to stderr only.
from pathlib import Path
import ctypes,subprocess,json,sys
for tag in ['V3','V31']:
    if len(sys.argv)==1:
        src=Path('Botzone'+tag+'.cpp').read_text(encoding='utf-8-sig')
        token='if (search.stopped) {'
        assert src.count(token)==1
        src=src.replace(token,token+' std::cerr << depth << " " << search.nodes << "\\n";')
        Path('x64/probe'+tag+'.cpp').write_text(src,encoding='utf-8-sig')
if len(sys.argv)==1:sys.exit()
assert ctypes.windll.kernel32.SetProcessAffinityMask(ctypes.c_void_p(-1),4)
board=[[1,2,3,0,0],[4,5,0,0,0],[6,0,0,0,-6],[0,0,0,-5,-4],[0,0,-3,-2,-1]]
for d in range(1,7):
    msg=json.dumps(dict(requests=[dict(phase='layout',color=0),dict(phase='move',color=0,dice=d,board=board)],responses=[dict(code=0)]))
    for tag in (['V3','V31'] if d%2 else ['V31','V3']):
        r=subprocess.run(['x64/probe'+tag+'.exe'],input=msg+'\n',capture_output=True,text=True,check=True)
        print(d,tag,r.stderr.strip(),r.stdout.strip())
