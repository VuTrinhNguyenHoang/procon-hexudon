'use strict';
const $ = id => document.getElementById(id);
const names=['ORBIT','Horizon'], colors=['#14629c','#cc4228'], classes=['a','b'];
const shops = new Map(DATA.shops.map(s=>[s.pos,s]));
const locations = Array.from({length:25},(_,i)=>DATA.shops.filter(s=>s.brand===i));
const board=$('map'), ctx=board.getContext('2d');
const icons=['<path d="M6 3v18l15-9Z"/>','<path d="M5 4h5v16H5zm9 0h5v16h-5z"/>'];
// Deep links use one-based days. Seed 901 opens at a refill where both teams occupy the same cell.
const params=new URLSearchParams(location.hash.slice(1));
let seed=params.get('seed')==='906'?906:901;
let day=/^[1-7]$/.test(params.get('day')) ? Number(params.get('day'))-1:3;
let tick=/^[0-9]+$/.test(params.get('tick')) ? Math.min(Number(params.get('tick')),DATA.matches[seed][day].frames[0].length-1):54;
let team=0, car=-1, label=-1, tab=0;
let markers=[];
let zoom=1, dx=0, dy=0, W,H, radius, scale, points=[], drag=null;
let timer=0, current, total, snapshot, pointer=null;
const layers=[true,true,true,true];
const games=DATA.matches;
for(const days of Object.values(games)){
  const ever=[new Set(),new Set()];
  days.forEach((d,index)=>{
    // Reconstruct movement intervals backwards from each arrival. All other
    // ticks are waits. Keep this animation layer separate from rule snapshots.
    d.legs=d.frames.map(fs=>fs[0][0].map((_,id)=>{
      const legs=[];
      for(let end=1;end<fs.length;end++){
        const p=fs[end-1][0][id];
        if(p===fs[end][0][id])continue;
        const dt=[2,1<<d.traffic[p],3][DATA.cells[p]];
        for(let t=end-dt;t<end;t++){
          if(t<0||legs[t]||fs[t][0][id]!==p)throw Error('Khoảng di chuyển không hợp lệ');
          legs[t]={start:end-dt,end};
        }
      }
      return legs;
    }));
    d.events=[[],[]];
    d.info=d.frames.map((frames,i)=>{
      const today=new Set(), visits=new Map();
      const base=index ? days[index-1].scores[i]:[0,0,0];
      let portions=0;
      const result=frames.map(([pos,fuel,events],t)=>{
        for(const [type,id,value] of events){
          if(type==='shop'){
            ever[i].add(value); today.add(value); portions++;
            visits.set(pos[id],(visits.get(pos[id])||0)+1);
          }
          d.events[i].push({t,type,id,value});
        }
        return {pos,fuel,today:new Set(today),visits:new Map(visits),
                score:[ever[i].size,base[1]+today.size,base[2]+portions]};
      });
      if(String(result.at(-1).score)!==String(d.scores[i]))throw Error('Điểm không khớp replay');
      return result;
    });
  });
}
const getDay=()=>games[seed][day];
const btn=(attr,value,text,active,cls='')=>`<button data-${attr}="${value}" aria-pressed="${active}" class="${active?'on ':''}${cls}">${text}</button>`;
function bind(id,key,fn){
  $(id).addEventListener('click',e=>{
    const node=e.target.closest('[data-'+key+']');
    if(node)fn(+node.dataset[key]);
  });
}
function switchOn(id,key,val){
  for(const b of $(id).children){
    const on=+b.dataset[key]===val;
    b.classList.toggle('on',on); b.setAttribute('aria-pressed',on);
  }
}
function updateDay(){
  current=getDay(); total=current.frames[0].length-1;
  $('tick').max=total;
  switchOn('seeds','seed',seed);
  $('mapTitle').textContent='Ngày '+(day+1)+' / 7';
  $('days').innerHTML=games[seed].map((d,i)=>btn('day',i,'Ngày '+(i+1),day===i)).join('');
  $('bars').innerHTML=games[seed].map((d,i)=>{
    const bars=d.info.map((frames,j)=>{
      const n=frames.at(-1).today.size;
      return `<span class="bar ${classes[j]}"><i style="width:${n*3.25}%"></i>${n}</span>`;
    }).join('');
    return btn('end',i,'N'+(i+1)+'<span>'+bars+'</span>',day===i);
  }).join('');
  const [a,b]=current.info.map(fs=>fs.at(-1).today.size);
  const diff=current.scores[0][1]-current.scores[1][1];
  const story=seed===901&&day===3?'ORBIT thiếu nhãn 15, 20, 21, 23. Horizon chỉ thiếu nhãn 22.':
    seed===906&&day===1?'ORBIT vượt lên sau khi kém một điểm ngày đầu.':
    diff===0?'Hai đội bằng TC2 tích lũy.':(diff>0?'ORBIT':'Horizon')+' dẫn '+Math.abs(diff)+' TC2 tích lũy.';
  $('story').innerHTML=`<b>Hết ngày ${day+1} · ${a} – ${b} TC2 trong ngày</b>${story}`;
  $('busy').textContent=current.traffic.filter(x=>x===1).length;
  $('jam').textContent=current.traffic.filter(x=>x===2).length;
  updateTeam();
}
function updateTeam(){
  switchOn('teams','team',team);switchOn('tabs','tab',tab);
  Array.from($('teams').children).forEach((b,i)=>b.style.color=i===team?colors[i]:'');
  $('labels').hidden=!!tab; $('events').hidden=!tab;
  $('layers').innerHTML=['ORBIT','Horizon','Tuyến','Traffic'].map((s,i)=>
    btn('layer',i,s,layers[i],layers[i]&&i<2?classes[i]:'')).join('');
  const events=current.events[team];
  $('marks').innerHTML=events.filter(e=>e.type==='fuel').map(e=>`<i style="left:${100*e.t/total}%"></i>`).join('');
  $('events').innerHTML='<small>Cả ngày · Chọn mốc để xem</small>'+events.map((e,i)=>
    btn('event',i,`<b>${e.t}</b> Xe ${e.id+1} · ${e.type==='fuel'?'Nạp '+e.value+' xăng':'Nhãn '+e.value}`,false)).join('');
  render();
}
function render(){
  snapshot=current.info.map(fs=>fs[tick]);
  $('clock').value='Tick '+tick+' / '+total;
  $('tick').value=tick;
  $('tick').style.background=`linear-gradient(to right,#14629c ${tick/total*100}%,#d8dedf 0)`;
  $('stamp').textContent='N'+(day+1)+' · Tick '+tick;
  $('score').innerHTML=snapshot.map((s,i)=>`<tr><td class="${classes[i]}">● ${names[i]}</td>${s.score.map(x=>'<td>'+x+'</td>').join('')}</tr>`).join('');
  const a=snapshot[0].score,b=snapshot[1].score,k=a.findIndex((x,i)=>x!==b[i]);
  const lead=a[k]>b[k]?0:1;
  $('gap').textContent=k===-1?'Hai đội bằng điểm':names[lead]+' dẫn '+Math.abs(a[k]-b[k])+' TC'+(k+1);
  $('gap').className=k<0?'':classes[lead];
  const s=snapshot[team];
  $('fleet').innerHTML=s.fuel.map((f,i)=>btn('car',i,
    `<span>${i+1}</span><i><b style="width:${f}%;color:${i===4?'#bb7608':f<15?'#c13220':colors[team]}"></b></i><em>#${s.pos[i]}</em><strong>${i===4?'∞':f}</strong>`,
    i===car,'car '+classes[team]+(i===4?' supply':''))).join('');
  $('labels').innerHTML=`<b class="${classes[team]}">${s.today.size}/25</b> nhãn trong ngày<div>${locations.map((_,i)=>btn('label',i,i,label===i,s.today.has(i)?'got '+classes[team]:'')).join('')}</div><small>${label<0?'Chọn nhãn để định vị quán trên bản đồ.':'Nhãn '+label+' · '+locations[label].map(x=>'#'+x.pos).join(', ')+(s.today.has(label)?' · Đã lấy':' · Chưa lấy')}</small>`;
  let latest;
  $('events').querySelectorAll('button').forEach((node,i)=>{
    const t=current.events[team][i].t;
    node.classList.toggle('on',t===tick);
    node.style.opacity=t>tick?0.62:1;
    if(t<=tick)latest=node;
  });
  if(tab && timer && latest) $('events').scrollTop=latest.offsetTop-50;
  draw();
}
function seek(d,t){
  day=Math.min(6,Math.max(0,d));
  tick=Math.min(getDay().frames[0].length-1,Math.max(0,t));
  if(current!==getDay())updateDay();else render();
}
function step(dir){
  if(dir>0&&tick===total){
    if(day===6)return pause();
    seek(day+1,0);
  }else if(dir<0&&tick===0&&day>0)seek(day-1,Infinity);
  else seek(day,tick+dir);
  if(tick===total&&day===6)pause();
}
function setPlay(){
  $('play').innerHTML='<svg viewBox="0 0 24 24">'+icons[+!!timer]+'</svg>';
  $('play').title=timer?'Tạm dừng (Space)':'Phát (Space)';
}
let fraction=0, playbackTime=0;
const reduced=matchMedia('(prefers-reduced-motion: reduce)');
function pause(){
  cancelAnimationFrame(timer);timer=0;fraction=0;setPlay();
  if(snapshot)draw();
}
function advance(now){
  if(!timer)return;
  const elapsed=Math.min(.15,Math.max(0,(now-playbackTime)/1000));
  playbackTime=now;
  fraction+=elapsed*Number($('speed').value);
  while(fraction>=1 && timer){fraction-=1;step(1)}
  if(timer){
    if(!reduced.matches)draw();
    timer=requestAnimationFrame(advance);
  }
}
function toggle(){
  if(timer)return pause();
  if(day===6&&tick===total)seek(0,0);
  playbackTime=performance.now();
  timer=requestAnimationFrame(advance);
  setPlay();
}
document.addEventListener('visibilitychange',()=>{if(document.hidden)pause()});
function clearFocus(){car=label=-1}
bind('seeds','seed',i=>{pause();seed=i;clearFocus();updateDay();if(!$('lab').hidden)showLesson()});
bind('teams','team',i=>{team=i;layers[team]=true;updateTeam()});
bind('days','day',i=>{pause();seek(i,0)});
bind('bars','end',i=>{pause();seek(i,Infinity)});
bind('tabs','tab',i=>{tab=i;updateTeam()});
bind('fleet','car',i=>{car=car===i?-1:i;label=-1;layers[team]=layers[2]=true;updateTeam()});
bind('labels','label',i=>{label=label===i?-1:i;car=-1;home();render()});
bind('events','event',i=>{
  pause();const e=current.events[team][i];car=e.id;label=-1;
  layers[team]=layers[2]=true;home();tick=e.t;updateTeam();
});
bind('layers','layer',i=>{
  layers[i]=!layers[i];if(i===team&&!layers[i])car=-1;
  updateTeam();
});
$('tick').oninput=e=>{pause();seek(day,+e.target.value)};
$('play').onclick=toggle;
$('prev').onclick=()=>{pause();step(-1)};
$('next').onclick=()=>{pause();step(1)};
$('speed').onchange=()=>{if(timer){pause();toggle()}};
$('help').onclick=()=>{pause();$('guide').showModal()};
$('full').onclick=()=>document.fullscreenElement?document.exitFullscreen():document.documentElement.requestFullscreen();
document.addEventListener('keydown',e=>{
  if(!$('lab').hidden||$('guide').open||e.target.tagName==='SELECT')return;
  if(e.code==='Space' && e.target.tagName==='BUTTON' && e.target.matches(':focus-visible'))return;
  if(e.code==='Space'){e.preventDefault();toggle();return}
  if(e.key==='Escape'){clearFocus();render();return}
  if(!['ArrowLeft','ArrowRight','Home','End'].includes(e.key))return;
  e.preventDefault();pause();
  if(e.key==='Home'||e.key==='End')seek(day,e.key==='Home'?0:total);
  else step(e.key==='ArrowLeft'?-1:1);
});

const rt=Math.sqrt(3);
function size(){
  W=board.clientWidth;H=board.clientHeight;
  scale=Math.max(1.5,window.devicePixelRatio||1);
  board.width=Math.round(W*scale);board.height=Math.round(H*scale);
  draw();
}
function path(x,y,r,n,phase=-Math.PI/2){
  ctx.beginPath();
  for(let i=0;i<n;i++){
    const a=phase+2*i*Math.PI/n;
    ctx.lineTo(x+r*Math.cos(a),y+r*Math.sin(a));
  }
  ctx.closePath();
}
function dot(x,y,r,fill,stroke,width=1,n=32){
  path(x,y,r,n);ctx.fillStyle=fill;ctx.fill();
  if(stroke){ctx.strokeStyle=stroke;ctx.lineWidth=width;ctx.stroke()}
}
function glyph(x,y,size,value,color){
  ctx.fillStyle=color;ctx.font='bold '+size+'px Arial';ctx.textAlign='center';
  ctx.textBaseline='middle';ctx.fillText(value,x,y+size*.045);
}
// The immutable terrain is rasterized once per camera or morning.
let cacheKey='', terrainImage;
function terrain(r){
  const key=[W,H,scale,zoom,dx,dy,seed,day,layers[3]].join('/');
  if(cacheKey===key){
    ctx.drawImage(terrainImage,0,0,W,H);
    return;
  }
  cacheKey=key;
  points=DATA.cells.map((terrain,p)=>{
    const j=p>>5;
    const x=W/2+dx+((p%32)-15.5+(j%2?-.25:.25))*rt*r;
    const y=H/2+dy+(j-15.5)*1.5*r;
    if(x<-r||y<-r||x>W+r||y>H+r)return [x,y];
    const level=layers[3]?current.traffic[p]:0;
    const fill=level?['','#f0b557','#e87967'][level]:['#b4d5a3','#fffaf0','#d8b699','#99cfe1'][terrain];
    dot(x,y,r,fill,'#657681',Math.max(.5,r*.052),6);
    ctx.lineWidth=Math.max(.75,r*.108);
    if(terrain===2||terrain===3){
      ctx.beginPath();
      if(terrain===2){
        ctx.strokeStyle='#8e6045';
        ctx.moveTo(x-.51*r,y+.24*r);ctx.lineTo(x,y-.38*r);ctx.lineTo(x+.51*r,y+.24*r);
      }else{
        ctx.strokeStyle='#377e9c';
        ctx.moveTo(x-.56*r,y);ctx.bezierCurveTo(x-.12*r,y-.61*r,x+.14*r,y+.61*r,x+.56*r,y);
      }
      ctx.stroke();
    }
    return [x,y];
  });
  terrainImage=document.createElement('canvas');
  terrainImage.width=board.width;terrainImage.height=board.height;
  terrainImage.getContext('2d').drawImage(board,0,0);
}
function vehicleLocations(t,r){
  const locations=new Map(), groups=new Map();
  current.frames.forEach((fs,i)=>{
    if(!layers[i])return;
    fs[t][0].forEach((p,id)=>{
      if(!groups.has(p))groups.set(p,[]);
      groups.get(p).push({p,i,id});
    });
  });
  for(const [p,list] of groups){
    const [x,y]=points[p],count=list.length;
    list.forEach(({i,id},j)=>{
      const angle=2*Math.PI*j/count+Math.PI;
      const offset=count>1?r*(count>2?1.1:.74):0;
      locations.set(7*i+id,{p,i,id,x:x+offset*Math.cos(angle),y:y+offset*Math.sin(angle),
        z:Math.max(6.6,r*(count>1?.84:1.04))});
    });
  }
  return locations;
}
function draw(){
  if(!W||!H||!snapshot)return;
  ctx.setTransform(scale,0,0,scale,0,0);ctx.clearRect(0,0,W,H);
  radius=Math.min((W-29)/(32.5*rt),(H-26)/48.5)*zoom;
  const r=radius;
  terrain(r);
  // Fraction never enters score, fuel, visits, or the replay cursor.
  const u=reduced.matches?0:fraction;
  const cache=new Map();
  function layoutAt(t){
    if(!cache.has(t))cache.set(t,vehicleLocations(t,r));
    return cache.get(t);
  }
  markers=[];
  for(const [key,origin] of layoutAt(tick)){
    const m={...origin};
    const leg=timer&&!reduced.matches&&current.legs[m.i][m.id][tick];
    const from=leg?leg.start:tick,until=leg?leg.end:Math.min(tick+1,total);
    const f=leg?(tick-from+u)/(until-from):u;
    const blend=f*(.8+.2*f*(3-2*f));
    const a=layoutAt(from).get(key),b=layoutAt(until).get(key);
    for(const k of ['x','y','z'])m[k]=a[k]+(b[k]-a[k])*blend;
    m.until=until;
    m.y-=m.z*.46;
    markers.push(m);
  }
  const selected=car>=0;
  if(layers[2])for(const m of markers){
    const {i,id}=m;
    if(selected&&(i!==team||id!==car))continue;
    const frames=current.frames[i];
    ctx.lineCap='round';ctx.lineJoin='round';ctx.strokeStyle=colors[i];
    if(selected){
      ctx.beginPath();ctx.moveTo(m.x,m.y+m.z*.46);
      for(let j=m.until;j<=total;j++)ctx.lineTo(...points[frames[j][0][id]]);
      ctx.lineWidth=.28*r;ctx.setLineDash([.5*r,.45*r]);ctx.globalAlpha=.75;ctx.stroke();ctx.setLineDash([]);
    }
    const lo=selected?0:Math.max(0,tick-14);
    ctx.lineWidth=r*(selected?.39:.29);
    for(let j=lo;j<=tick;j++){
      ctx.globalAlpha=selected?.89:.76*Math.max(0,1-(tick-j+u)/14);
      ctx.beginPath();ctx.moveTo(...points[frames[j][0][id]]);
      if(j===tick)ctx.lineTo(m.x,m.y+m.z*.46);
      else ctx.lineTo(...points[frames[j+1][0][id]]);
      ctx.stroke();
    }
    ctx.globalAlpha=1;
  }
  for(const s of DATA.shops){
    const [x,y]=points[s.pos],hot=label===s.brand;
    if(label>=0&&!hot)ctx.globalAlpha=.35;
    if(hot)dot(x,y,r*1.58,'#ffd343aa','#bc6c00',2);
    const z=r*1.02;
    ctx.beginPath();ctx.roundRect(x-z,y-z*1.19,2*z,z*1.9,z*.32);
    ctx.fillStyle='#fffdf4';ctx.fill();ctx.strokeStyle='#664924';ctx.lineWidth=Math.max(.8,r*.12);ctx.stroke();
    ctx.fillStyle='#f8bc2e';ctx.fillRect(x-z*.87,y-z*1.06,z*1.74,z*.34);
    glyph(x,y-z*.02,Math.max(8,r*1.06),s.brand,'#382511');
    snapshot.forEach((state,i)=>{
      if(layers[i]&&state.visits.has(s.pos))dot(x+(i?.38:-.38)*r,y+.78*r,r*.29,colors[i],'white',.9);
    });
    ctx.globalAlpha=1;
  }
  markers.sort((a,b)=>Number(a.i===team&&a.id===car)-Number(b.i===team&&b.id===car));
  for(const {i,id,x,y,z:s} of markers){
    const active=selected&&team===i&&id===car;
    const z=active?s*1.28:s, fuel=snapshot[i].fuel[id], color=colors[i];
    if(selected&&!active)ctx.globalAlpha=.45;
    const event=current.frames[i][tick][2].find(e=>e[1]===id);
    if(event){
      const phase=timer?u:.2;
      ctx.globalAlpha*=1-phase;
      dot(x,y,z*(1.38+phase),'#ffffff60',event[0]==='fuel'?'#e79200':color,2);
      ctx.globalAlpha=selected&&!active?.45:1;
    }
    if(active)dot(x,y,z*1.36,'#ffffffab',color,2);
    ctx.beginPath();ctx.moveTo(x,y+z*1.43);
    ctx.lineTo(x-z*.68,y+z*.71);
    if(id===4){
      ctx.lineTo(x-z,y+z*.71);ctx.lineTo(x-z,y-z*.98);
      ctx.lineTo(x+z,y-z*.98);ctx.lineTo(x+z,y+z*.71);
    }else ctx.arc(x,y,z,Math.PI*.76,Math.PI*2.24);
    ctx.closePath();ctx.fillStyle=color;ctx.fill();ctx.strokeStyle='#fff';
    ctx.lineWidth=Math.max(1.2,r*.14);ctx.stroke();
    glyph(x,y-.04*z,z*1.22,id+1,'white');
    if(fuel<15&&id!==4)dot(x+.71*z,y-.66*z,z*.31,'#ffcc43','#573b22',.8);
    ctx.globalAlpha=1;
  }
  if(timer&&!reduced.matches&&Number($('speed').value)<=4){
    for(const m of markers){
      const event=current.frames[m.i][tick][2].find(e=>e[1]===m.id);
      if(!event)continue;
      const [xx,yy]=points[m.p];
      const value=event[0]==='fuel'?'+'+event[2]+' xăng':'+1 suất';
      const ty=yy+(yy>50?-1:1)*(r*1.7+12+u*16);
      const tx=Math.max(31,Math.min(W-31,xx));
      ctx.globalAlpha=Math.min(1,3*(1-u));
      ctx.fillStyle=colors[m.i];ctx.beginPath();ctx.roundRect(tx-29,ty-9,58,18,7);ctx.fill();
      glyph(tx,ty,11,value,'white');ctx.globalAlpha=1;
    }
  }
  if(pointer)showTip(...pointer);
}
function home(){zoom=1;dx=dy=0;$('reset').textContent='100%';pointer=null;$('tip').hidden=true;draw()}
function adjust(factor,x=W/2,y=H/2){
  const prev=zoom;zoom=Math.min(4,Math.max(1,zoom*factor));
  if(zoom===1)return home();
  dx=(dx+W/2-x)*zoom/prev-W/2+x;dy=(dy+H/2-y)*zoom/prev-H/2+y;
  $('reset').textContent=Math.round(zoom*100)+'%';draw();
}
$('plus').onclick=()=>adjust(1.3);
$('minus').onclick=()=>adjust(1/1.3);
$('reset').onclick=home;
function vehicleAt(x,y){
  let best=null,dist=Math.max(6.5,radius)**2;
  for(const m of markers){
    const d=(x-m.x)**2+(y-m.y)**2;
    if(d<dist){dist=d;best=m}
  }
  return best;
}
function nearest(x,y){
  const m=vehicleAt(x,y);
  if(m)return m.p;
  let distance=radius*radius,p=-1;
  points.forEach(([u,v],j)=>{const d=(u-x)**2+(v-y)**2;if(d<distance){distance=d;p=j}});
  return p;
}
function showTip(x,y){
  const p=nearest(x,y),tip=$('tip');
  tip.hidden=p<0;
  if(p<0)return;
  const t=DATA.cells[p],s=shops.get(p),traffic=current.traffic[p];
  let lines=['<b>Ô #'+p+' · '+['Đất','Đường','Núi','Ao'][t]+'</b>'];
  if(t!==3)lines.push((t===1?['Thoáng','Bận','Tắc'][traffic]+' · ':'')+[2,1<<traffic,3][t]+' tick · '+(t===0?1:2)+' xăng');
  if(s)lines.push('<b>Nhãn '+s.brand+' · '+s.stocks+' suất/đội</b>');
  snapshot.forEach((state,i)=>{
    const vehicles=state.pos.flatMap((q,j)=>p===q?['Xe '+(j+1)+(j===4?' tiếp tế':' · '+state.fuel[j]+' xăng')]:[]);
    if(s)vehicles.push('Đã lấy '+(state.visits.get(p)||0)+' suất');
    if(vehicles.length)lines.push('<span class="'+classes[i]+'">'+names[i]+' · '+vehicles.join('<br>')+'</span>');
  });
  tip.innerHTML=lines.join('<br>');
  tip.style.left=Math.max(0,Math.min(x+14,W-tip.offsetWidth-5))+'px';
  tip.style.top=Math.max(0,y+tip.offsetHeight+16>H?y-tip.offsetHeight-10:y+14)+'px';
}
board.onwheel=e=>{e.preventDefault();adjust(e.deltaY<0?1.18:1/1.18,e.offsetX,e.offsetY)};
board.onpointerdown=e=>{
  drag={x:e.offsetX,y:e.offsetY,dx,dy};board.setPointerCapture(e.pointerId);
};
board.onpointermove=e=>{
  if(drag){
    pointer=null;$('tip').hidden=true;
    const clamp=(x,b)=>Math.max(-b,Math.min(b,x));
    dx=clamp(drag.dx+e.offsetX-drag.x,(zoom-1)*W/2);
    dy=clamp(drag.dy+e.offsetY-drag.y,(zoom-1)*H/2);draw();
  }else{pointer=[e.offsetX,e.offsetY];showTip(...pointer)}
};
board.onpointerup=e=>{
  if(drag&&Math.hypot(e.offsetX-drag.x,e.offsetY-drag.y)<5){
    const p=nearest(e.offsetX,e.offsetY);
    const marker=vehicleAt(e.offsetX,e.offsetY);
    const i=marker?.i??[team,1-team].find(t=>layers[t]&&snapshot[t].pos.includes(p));
    clearFocus();
    if(i!==undefined){team=i;car=marker?.id??snapshot[i].pos.indexOf(p);layers[2]=true}
    else if(shops.has(p)){label=shops.get(p).brand;tab=0}
    pointer=[e.offsetX,e.offsetY];updateTeam();
  }
  drag=null;
};
board.onpointercancel=()=>{drag=null};
board.onpointerleave=e=>{if(e.pointerType!=='touch'){pointer=null;$('tip').hidden=true}};
new ResizeObserver(size).observe($('stage'));
updateDay();setPlay();size();
