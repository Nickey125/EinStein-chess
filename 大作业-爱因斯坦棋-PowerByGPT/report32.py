"""Replay completed pairs, then resample whole pairs for a win-rate interval."""
import argparse,statistics,math,random,json,collections
from pathlib import Path
from coldArena import regions,layouts,legal
parser=argparse.ArgumentParser()
parser.add_argument('folder',nargs='?',default='matches32')
args=parser.parse_args()
root=Path(args.folder)
config=json.loads((root/'config.json').read_text())
seed=config['seed']
versions=tuple(config['sha256'])
assert versions in (('V31','V32'),('V32','V4'))
target=versions[1]
pairs=[]
for f in sorted(root.glob('pair*.json')):
    pair=json.loads(f.read_text())
    rng=random.Random(seed+pair['pair'])
    assert pair['codes']==[rng.randrange(720) for _ in range(2)]
    assert pair['dice']==[rng.randint(1,6) for _ in range(96)]
    assert sorted(g['red'] for g in pair['games'])==sorted(versions)
    for g in pair['games']:
        b=[[0]*5 for _ in range(5)]
        for s in (0,1):
            for (x,y),p in zip(regions[s],layouts[pair['codes'][s]]):b[x][y]=(1-2*s)*p
        for k,a in enumerate(g['steps']):
            s=k%2
            assert a['engine']==versions[versions.index(g['red'])^s]
            assert a['die']==pair['dice'][k]
            last=k==len(g['steps'])-1
            if last and g['reason'] not in ('goal','capture'):
                assert a['engine']!=g['winner']
                break
            x,y,u,v=a['move']
            assert legal(b,s,a['die'])[x,y,u,v]==last
            b[u][v],b[x][y]=b[x][y],0
            if last:assert a['engine']==g['winner']
    pairs.append(pair)
if not pairs:raise SystemExit('No completed pairs')
games=[g for p in pairs for g in p['games']]
wins=[sum(g['winner']==target for g in p['games']) for p in pairs]
n=len(wins)
a,b,c=map(wins.count,range(3))
rng=random.Random(632)
samples=sorted(sum(rng.choices(wins,k=n))/(2*n) for _ in range(10000))
pval=min(1.,2*sum(math.comb(a+c,k) for k in range(min(a,c)+1))/2**(a+c))
red=sum(g['red']==g['winner']==target for g in games)
reasons=collections.Counter(g['reason'] for g in games)
common=[]
for pair in pairs:
    for x,y in zip(*(g['steps'] for g in pair['games'])):
        if x['depth'] and y['depth']:
            common.append((y['depth']-x['depth'])*(1 if y['engine']==target else -1))
        if x.get('move')!=y.get('move'):break
print(n,'pairs W/D/L',c,b,a,target,'red/blue',red,sum(wins)-red,'CI',samples[250],samples[9749],pval,reasons)
more=sum(d>0 for d in common)
less=sum(d<0 for d in common)
label,opponent=('V4','V3.2') if target=='V4' else ('V3.2','V3.1')
lines=[f'# {label} 与 {opponent} 冷启动对战','',f'已复核 {n} 组共 {2*n} 局。{label} 赢 {sum(wins)} 局，胜率 {sum(wins)/(2*n):.2%}。配对自助法 95% 区间为 {samples[250]:.2%} 至 {samples[9749]:.2%}，双侧配对符号检验 p = {pval:.4g}。','',f'{label} 执红 {red}/{n}，执蓝 {sum(wins)-red}/{n}。每组交换红蓝，{label} 双胜 {c} 组，各胜一盘 {b} 组，双负 {a} 组。','',f'到角 {reasons["goal"]} 局，吃光 {reasons["capture"]} 局，超时 {reasons["timeout"]} 局，其他异常 {2*n-reasons["goal"]-reasons["capture"]-reasons["timeout"]} 局。','', '| 版本 | 总步数 | 平均毫秒 | P99 毫秒 | 最慢毫秒 | 峰值工作集 MiB | 超时次数 |','|---|---:|---:|---:|---:|---:|---:|']
if a+c==0:
    lines[2]=f'已复核 {n} 组共 {2*n} 局。{label} 赢 {sum(wins)} 局。所有组均各胜一盘，自助法区间退化，不用于推断真实胜率。'
for v in versions:
    steps=[a for g in games for a in g['steps'] if a['engine']==v]
    times=sorted(a['ms'] for a in steps)
    line=f'| {v} | {len(steps)} | {statistics.mean(times):.1f} | {times[math.ceil(.99*len(times))-1]:.1f} | {max(times):.1f} | {max(a["peak"] for a in steps)/2**20:.2f} | {sum(x>1000 for x in times)} |'
    lines.append(line);print(line)
if common:print('matched depths W/D/L',more,len(common)-more-less,less)
clean=[p for p in pairs if all(g['reason'] in ('goal','capture') for g in p['games'])]
if clean:
    won=sum(g['winner']==target for p in clean for g in p['games'])
    same=sum(all(x['move']==y['move'] for x,y in zip(*[g['steps'] for g in p['games']])) for p in clean)
    lines+=['',f'剔除含异常判负的整组后，{label} 为 {won}/{len(clean)*2}，胜率 {won/(len(clean)*2):.2%}。其中 {same} 组的两份棋谱逐步一致。这项补充统计只用于检查异常判负的影响。']
    print('clean pairs',len(clean),'wins',won,'identical games',same)
if common:lines+=['',f'在每组首次走法分歧前（含分歧当步），双方都有完整搜索层数记录的 {len(common)} 个相同局面中，{label} 搜得更深 {more} 次，相同 {len(common)-more-less} 次，更浅 {less} 次。选择性搜索的层数不代表所有分支的深度。']
lines+=['', '每步独立启动单线程进程，启动后绑定一个逻辑核心，搜索预算 700 ms。时间包括启动和 JSON 通信，超 1 秒或峰值工作集超 256 MiB 判负。每组使用同一随机布局与骰序，布局由测试器指定。进程复用为零。并行跑多盘会共享主机资源。','', '胜率区间按整组重采样 10000 次。符号检验仅使用双胜和双负组。样本过少时区间不可靠。每个 pair 文件保存两局棋谱、双方布局编码、骰序和逐步记录。']
(root/'report.md').write_text('\n'.join(lines)+'\n',encoding='utf-8')


