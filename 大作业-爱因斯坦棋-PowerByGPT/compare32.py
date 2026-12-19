from pathlib import Path
def read(tag):
    return [line.split() for line in Path("x64/compare"+tag+".txt").read_text(encoding="utf-8-sig").splitlines()]
a,b=read("31"),read("32")
assert len(a)==len(b)==600
differences=[]
for x,y in zip(a,b):
    assert x[:2]==y[:2]
    if int(x[1])<=6:assert x==y
    if int(y[2]):assert int(x[2]) and x[3]==y[3]
    differences.append(abs(float(x[3])-float(y[3])))
print('six or fewer',sum(int(x[1])<=6 for x in a),'changed scores',sum(d>0 for d in differences),'MAE',sum(differences)/len(a),'max',max(differences))
