<meta name="viewport" content="width=device-width,initial-scale=1">
<title>网格机器人 · 路线回放</title>
<style>
*{box-sizing:border-box}
body{background:#eef3f6;color:#122d40;font:15px/1.5 "Microsoft YaHei",sans-serif;margin:0}
main{max-width:1010px;padding:28px 24px;margin:auto}
header,.row,nav,.legend{display:flex;align-items:center;justify-content:space-between;gap:12px}
header{margin:0 0 20px}h1,h2,p{margin:0}h1{font-size:26px;font-weight:700}h2{font-size:17px}
small,p,.legend{color:#506776;font-size:14px}small{font:600 12px monospace;color:#06796f;letter-spacing:1px}
article{display:grid;grid-template-columns:1.35fr 1fr;gap:20px}
section,aside{background:white;border:1px solid #dce5ea;border-radius:18px;padding:22px}
section{display:flex;flex-direction:column;gap:14px}
aside{display:flex;flex-direction:column;justify-content:space-around;gap:16px}
#field{width:100%;aspect-ratio:1;display:block;background:#f4f7fa;border-radius:10px}
button{font:inherit;font-weight:bold;color:#15394f;border:0;background:#edf3f6;padding:9px 15px;border-radius:9px;cursor:pointer}
button:disabled{opacity:.45;cursor:default}#play{background:#007c72;color:white;flex:1}
input{width:100%;accent-color:#007c72;cursor:pointer;margin:2px 0}#state{background:#dcf6ee;color:#03685c;border-radius:30px;padding:4px 12px;font-weight:bold}
.legend{justify-content:center;flex-wrap:wrap;font-size:13px}
i{display:inline-block;background:#354960;border-radius:3px;width:11px;height:11px;margin-right:5px}
.stats{display:grid;grid-template-columns:repeat(3,1fr);gap:10px}b{font-size:26px;font-family:Arial,sans-serif;display:block;font-variant-numeric:tabular-nums}
#q{display:grid;grid-template-columns:repeat(4,1fr);gap:5px;margin:12px 0}
#q div{background:#f0f4f7;text-align:center;padding:10px 0;border-radius:8px;font-size:13px}
#q .best{background:#d9f6eb;color:#006557}strong{font:600 16px/1.8 monospace;display:block}
hr{width:100%;border:0;border-top:1px solid #dce5ea;margin:0}
#curve{width:100%;display:block;margin:8px auto}
@media(max-width:760px){article{grid-template-columns:1fr}main{padding:16px 12px}header{display:block}section,aside{padding:16px}h1{font-size:23px}nav{gap:6px}button{padding:9px 10px}header p{margin-top:6px}}
</style>
<main>
<header><div><small>Q-LEARNING &nbsp; / &nbsp; 15</small><h1>网格机器人路线回放</h1></div><p id="meta"></p></header>
<article>
<section>
<div class="row"><h2 id="progress"></h2><span id="state"></span></div>
<svg id="field" aria-label="机器人在网格中的位置与已走路线"></svg>
<div class="legend"><span><i style="background:#a1e3cf"></i>起点 S</span><span><i></i>障碍</span><span><i style="background:#00897d"></i>已走路线</span><span><i style="background:#ffbb48"></i>终点 G</span></div>
<input id="slide" type="range" aria-label="回放步数" min="0">
<nav><button id="prev">上一步</button><button id="play">重新播放</button><button id="next">下一步</button><button id="reset">回起点</button></nav>
</section>
<aside>
<div><h2>评估结果</h2><p>关闭探索，按每格最高 Q 值行动</p></div>
<div class="stats"><p>实际步数<b id="actual"></b></p><p>BFS 最短<b id="shortest"></b></p><p>相差步数<b id="gap"></b></p></div>
<hr>
<div><div class="row"><h2>当前位置的 Q 值</h2><p id="pos"></p></div><div id="q"></div><p id="action"></p></div>
<hr>
<div><div class="row"><h2>训练步数变化</h2><p id="wins"></p></div>
<svg viewBox="0 0 340 140" id="curve" aria-label="各阶段训练平均步数"></svg><p id="note"></p></div>
</aside>
</article>
</main>
<script>
const el=id=>document.getElementById(id), n=board.length, m=board[0].length, last=path.length-1;
const x=s=>(s%m)*60+30, y=s=>Math.floor(s/m)*60+30;
el('meta').textContent=n+' × '+m+' 地图　训练 '+episodes+' 回合　种子 '+seed;
el('actual').textContent=last;el('shortest').textContent=bfs<0?'不可达':bfs;
el('gap').textContent=outcome==='到达终点'?last-bfs:'—';
el('wins').textContent='成功 '+logs.filter(v=>v>0).length+' / '+episodes;
el('slide').max=last;
el('field').setAttribute('viewBox','0 0 '+(m*60)+' '+(n*60));
let tiles='',index=last,timer=null;
board.forEach((row,i)=>[...row].forEach((ch,j)=>{
 let color=({'#':'#354960','.':'#e4edf3',S:'#a1e3cf',G:'#ffbf56'})[ch];
 tiles+='<rect x="'+(j*60+2)+'" y="'+(i*60+2)+'" width="56" height="56" rx="7" fill="'+color+'"/>';
 if(ch==='S'||ch==='G')tiles+='<text x="'+(j*60+7)+'" y="'+(i*60+17)+'" font-weight="bold" font-size="15" fill="#16354a">'+ch+'</text>';
}));
function draw(k){
 index=k; el('slide').value=k;
 let s=path[k],v=values[k],best=v.indexOf(Math.max(...v)),dirs=['上','右','下','左'];
 const pts=path.slice(0,k+1).map(t=>x(t)+','+y(t)).join(' ');
 el('field').innerHTML=tiles+'<polyline points="'+pts+'" fill="none" stroke="#00897d" stroke-width="7" stroke-linecap="round" stroke-linejoin="round"/>'+
 '<g transform="translate('+x(s)+' '+y(s)+')"><path d="M0 -11V-18" stroke="#142c47" stroke-width="3"/><circle cy="-19" r="3.5" fill="#ef7248"/><rect x="-19" y="-12" width="38" height="29" rx="10" fill="#142c47" stroke="white" stroke-width="2.5"/><path d="M-7 -1v6 M7 -1v6" stroke="#73ffe2" stroke-width="4.5" stroke-linecap="round"/></g>';
 el('progress').textContent='第 '+k+' 步 / 共 '+last+' 步';
 el('state').textContent=k===last?outcome:(k===0?'准备出发':'沿路线移动');
 el('pos').textContent='第 '+(1+Math.floor(s/m))+' 行，第 '+(s%m+1)+' 列';
 el('q').innerHTML=v.map((z,a)=>'<div class="'+(a===best&&k<last?'best':'')+'">'+dirs[a]+'<strong>'+Number(z.toFixed(2))+'</strong></div>').join('');
 el('action').textContent=k===last?(outcome==='到达终点'?'已到终点，不再选择动作。':'本次评估结束，原因是'+outcome+'。'):'下一步向'+dirs[best]+(s===path[k+1]?'，碰撞后留在原地。':'。');
 el('prev').disabled=k===0;el('next').disabled=k===last;
 el('play').textContent=timer?'暂停':(k===last?'重新播放':(k?'继续播放':'播放'));
}
function stop(){clearInterval(timer);timer=null}
el('play').onclick=()=>{
 if(timer){stop();draw(index);return}
 if(index===last)index=0;
 timer=setInterval(()=>{if(index+1===last)stop();draw(index+1)},420);draw(index);
};
el('slide').oninput=e=>{stop();draw(+e.target.value)};
el('prev').onclick=()=>{stop();draw(index-1)};
el('next').onclick=()=>{stop();draw(index+1)};
el('reset').onclick=()=>{stop();draw(0)};
const width=Math.ceil(episodes/60),means=[];
for(let i=0;i<logs.length;i+=width){
 let block=logs.slice(i,i+width);means.push(block.reduce((a,b)=>a+Math.abs(b),0)/block.length);
}
const max=Math.ceil(Math.max(...means)/10)*10;
let chart='',dots=means.map((v,i)=>(36+293*i/Math.max(1,means.length-1))+','+(111-96*v/max)).join(' ');
for(let t=0;t<=2;t++){
 let h=111-t*48;
 chart+='<path d="M36 '+h+'H329" stroke="#d2dfe6"/><text x="30" y="'+(h+4)+'" text-anchor="end">'+max*t/2+'</text>';
}
el('curve').innerHTML='<g fill="#506776" font-size="12">'+chart+'<text x="36" y="132">开始</text><text text-anchor="end" x="329" y="132">第 '+episodes+' 回合</text></g><polyline points="'+dots+'" fill="none" stroke="#00897d" stroke-width="2.6" stroke-linejoin="round"/><circle cx="'+(means.length===1?36:329)+'" cy="'+(111-96*means[means.length-1]/max)+'" r="4" fill="#00897d"/>';
el('note').textContent='每 '+width+' 回合取平均步数，含超时回合。最后一组按实际回合数计算。';
draw(last);
</script></html>
