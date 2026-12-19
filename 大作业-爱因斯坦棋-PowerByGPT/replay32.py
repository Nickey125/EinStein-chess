"""Generate an offline replay of all paired games without uploading chess data."""
import json
from pathlib import Path
from coldArena import layouts,regions
pairs=[]
for folder in ('matches32','matches32_low'):
    for path in sorted(Path(folder).glob('pair*.json')):
        data=json.loads(path.read_text())
        games=sorted(data['games'],key=lambda g:g['red'],reverse=True)
        board=[0]*25
        for s in (0,1):
            for (x,y),p in zip(regions[s],layouts[data['codes'][s]]):board[5*x+y]=(1-2*s)*p
        moves=[[a.get('move') for a in g['steps']] for g in games]
        diff=next((k for k,(x,y) in enumerate(zip(*moves)) if x!=y),-1)
        wins=sum(g['winner']=='V32' for g in games)
        flag='超时或异常' if any(g['reason'] not in ('goal','capture') for g in games) else ['双负','各胜一局','双胜'][wins]
        pairs.append(dict(name=('16 路' if folder=='matches32' else '8 路')+f" · 第 {data['pair']+1} 组",games=games,board=board,diff=diff,flag=flag))
page="""<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>爱因斯坦棋 · 换色复盘</title>
<style>
*{box-sizing:border-box}body{background:#f5f4ef;margin:4vw auto;width:min(94%,920px);font:16px system-ui;color:#192d36}
small{color:#486573;letter-spacing:.08em}h1{font-size:clamp(22px,4vw,36px);margin:8px 0 22px}
main,nav,.bar{display:flex;gap:12px;flex-wrap:wrap;align-items:center}
button,select{font:inherit;padding:9px 12px;background:white;color:inherit;border:1px solid #bdc6c7;border-radius:7px;max-width:100%}
button{cursor:pointer}button:disabled{opacity:.45}article{flex:1;min-width:min(100%,290px);background:white;padding:18px;border-radius:15px}
.grid{display:grid;grid-template-columns:repeat(5,1fr);gap:3px;margin:15px 0}
.cell{aspect-ratio:1;background:#edf2f1;display:grid;place-items:center;border-radius:6px}
.from{background:#f6d5a3}.to{box-shadow:inset 0 0 0 3px #10937d}
b{border-radius:50%;width:73%;aspect-ratio:1;display:grid;place-items:center;font-size:clamp(15px,3vw,24px);color:white}
.red{background:#bf453a}.blue{background:#28689f}
.bar{margin:20px 0}input{flex:1;min-width:75px;accent-color:#097565}p{line-height:1.7;font-size:14px}strong{font-size:18px}
</style>
<small>爱因斯坦棋　/　700 ms 冷启动对照</small><h1>V3.2 与 V3.1 换色复盘</h1>
<nav><select id="filter" aria-label="筛选"><option>全部</option><option>走法不同</option><option>双胜</option><option>双负</option><option>各胜一局</option><option>超时或异常</option></select><select id="pick" aria-label="选择组"></select><button id="jump">首处分歧</button></nav>
<div class="bar"><button id="prev">上一步</button><input id="ply" aria-label="步数" type="range" min="0"><button id="next">下一步</button><span id="counter"></span></div>
<main id="boards"></main><p>棋盘显示落子后的状态，浅橙格为起点，绿框为终点。坐标按（行，列）从 0 开始。左侧 V3.2 执红，右侧 V3.2 执蓝。双胜、双负均从 V3.2 视角统计。层数为已完成迭代的深度，直接决策或未记录时显示「—」。</p>
<script>
const data=DATASET;
const el=id=>document.getElementById(id),pick=el('pick'),slider=el('ply'),filter=el('filter');
function list(){
 pick.innerHTML='';
 data.forEach((p,i)=>{if(filter.value==='全部'||filter.value===p.flag||filter.value==='走法不同'&&p.diff>=0&&p.flag!=='超时或异常')pick.add(new Option(p.name+' · '+p.flag,i))});
 if(!pick.options.length){el('boards').textContent='没有匹配的棋谱';el('jump').disabled=el('prev').disabled=el('next').disabled=slider.disabled=true;el('counter').textContent='';return}slider.disabled=false;choose()
}
function choose(){let p=data[pick.value];slider.max=Math.max(...p.games.map(g=>g.steps.length));slider.value=0;el('jump').disabled=p.diff<0;draw()}
function draw(){
 const p=data[pick.value],k=+slider.value;
 el('counter').textContent=k+' / '+slider.max;el('prev').disabled=k===0;el('next').disabled=k===+slider.max;
 el('boards').innerHTML=p.games.map(g=>{
 const b=p.board.slice(),i=Math.min(k,g.steps.length);let from=-1,to=-1;
 for(let j=0;j<i;j++){let m=g.steps[j].move;if(!m){from=to=-1;break}from=5*m[0]+m[1];to=5*m[2]+m[3];b[to]=b[from];b[from]=0}
 const a=g.steps[i-1],m=a?.move,fmt=v=>v==='V31'?'V3.1':'V3.2';
 const cells=b.map((v,j)=>'<div class="cell '+(j===from?'from':j===to?'to':'')+'">'+(v?'<b class="'+(v<0?'blue':'red')+'">'+Math.abs(v)+'</b>':'')+'</div>').join('');
 return '<article><strong>红方 '+fmt(g.red)+'　蓝方 '+fmt(g.red==='V31'?'V32':'V31')+'</strong><div class="grid">'+cells+'</div>'+
 (a?fmt(a.engine)+' · 骰点 '+a.die+' · '+(m?'('+m[0]+','+m[1]+') → ('+m[2]+','+m[3]+')':'未落子')+'<p>'+a.ms.toFixed(1)+' ms　深度 '+(a.depth||'—')+'　调用 '+a.nodes.toLocaleString()+'</p>':'初始布局')+
 (i===g.steps.length?'<strong>'+fmt(g.winner)+' 获胜 · '+({timeout:'对手超时',goal:'到角',capture:'吃光'}[g.reason]||g.reason)+'</strong>':'')+'</article>'
 }).join('')
}
filter.onchange=list;pick.onchange=choose;slider.oninput=draw;
el('prev').onclick=()=>{slider.stepDown();draw()};el('next').onclick=()=>{slider.stepUp();draw()};
el('jump').onclick=()=>{slider.value=data[pick.value].diff+1;draw()};filter.selectedIndex=1;list()
</script></html>"""
Path('Replay32.html').write_text(page.replace("DATASET",json.dumps(pairs,ensure_ascii=False,separators=(',',':'))),encoding='utf-8')
print(len(pairs),'pairs')


