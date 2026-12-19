"""Create diagnostic copies with equal visit budgets; never changes submissions."""
from pathlib import Path
for v,src in [('41','Hybrid41'),('5','V5')]:
    s=Path(src,'aiV'+v+'.cpp').read_text(encoding='utf-8-sig')
    old='while(root.n>1&&!root.exact&&tree.used<Tree::limit)'
    assert s.count(old)==1
    s=s.replace(old,old[:-1]+'&&root.visits<256)')
    Path('x64','fixed'+v+'.cpp').write_text(s,encoding='utf-8-sig')
