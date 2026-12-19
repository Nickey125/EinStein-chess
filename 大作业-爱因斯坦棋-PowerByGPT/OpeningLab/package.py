"""Build standalone candidates without changing existing submissions."""
from pathlib import Path
import sys
base=Path(__file__).resolve().parent
root=base.parent
r,b=map(int,sys.argv[1:])
assert 0<=r<720 and 0<=b<720
for version in ['V32','V4']:
    source=(root/f'Botzone{version}.cpp').read_text(encoding='utf-8-sig')
    key='out["response"]["code"]=s.whoPut?602:0;'
    assert source.count(key)==1
    source=source.replace(key,f'// PowerByGPT layout experiment. Search and inference are unchanged.\n        out["response"]["code"]=s.whoPut?{b}:{r};')
    (base/f'Botzone{version}_R{r}B{b}.cpp').write_text(source,encoding='utf-8-sig',newline='\n')
test=(root/'testBot.py').read_text(encoding='utf-8-sig')
assert 'code==[0,602]' in test
(base/'verify.py').write_text(test.replace('code==[0,602]',f'code==[{r},{b}]'),encoding='utf8')
