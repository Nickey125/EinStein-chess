import subprocess,sys,concurrent.futures
if len(sys.argv)!=4 or sys.argv[3] not in ('0','1','2'):
    sys.exit("runMCTS.py <budget_ms> <pairs_per_worker> <0=V3-MCTS,1=MCTS-Flat,2=V3-Flat>")
name='V4' if sys.argv[1].startswith('V4_') else 'V3'
print([name+' vs MCTS','MCTS vs flat MC',name+' vs flat MC'][int(sys.argv[3])])
def run(seed):
    return list(map(float,subprocess.check_output(['x64/uct'+sys.argv[1]+'.exe',str(seed),sys.argv[2],sys.argv[3]]).split()))
with concurrent.futures.ThreadPoolExecutor(8) as pool:
    rows=list(pool.map(run,range(8)))
for r in rows:print(r)
r=list(map(sum,zip(*rows)))
print('red, blue, pair losses/splits/wins',r[:5],'win %',100*(r[0]+r[1])/(2*sum(r[2:5])), 'first avg',r[5]/r[6],'second avg',r[7]/r[8],'peak first',max(i[9] for i in rows))


