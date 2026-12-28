// Guided D3. Only measured panels read the trace. Teaching examples are isolated.
const titles=['Beam Search','SA','ALNS','Relay','Multi-Anchor','Chain','Rollout & Race'];
const lessons=[
 [
 ['Bắt đầu từ một buổi sáng','Một nút lưu vị trí, xăng, nhãn đã lấy và traffic. Mỗi cạnh ở đây là một ngày của toàn đội. Đây là cây nhỏ để nhìn rõ cách giữ nhiều hướng.'],
 ['Mở ba lịch đầu','A đang dẫn với 24 nhãn. B lấy 23 nhưng để xe gần quán ngày mai. C lấy 22. Thử đổi độ rộng beam để xem nhánh nào còn cơ hội.'],
 ['Cắt tỉa trước khi mở tiếp','Ví dụ chỉ dùng TC2 để xếp. Nhánh bị gạch mờ không được mở. MA thật còn dùng tiềm năng xăng, độ phủ, đa dạng vị trí và bảo vệ gốc.'],
 ['Lợi thế của đường vòng','Đường tốt nhất của A thêm 20. B có thể thêm 24. Nếu chỉ giữ một gốc, không còn cơ hội phát hiện lịch B. Thử chuyển 1 ↔ 2 để so sánh.']
 ],
 [
 ['Đề xuất một bước lùi','SA có thể nhận một bước làm giảm điểm dẫn hướng để đi sang vùng tốt hơn. Kỷ lục được giữ riêng. Đường cong minh họa một lát cắt của không gian nghiệm.'],
 ['So với ngưỡng ngẫu nhiên','Kéo nhiệt độ T và mức mất điểm để xem xác suất thay đổi. Đường ngang nét đứt là ngưỡng chấp nhận cho bước đi đang thử.'],
 ['Nhận hay hoàn tác?','Nếu U nhỏ hơn hoặc bằng xác suất, đi tới B rồi thử leo lên C. Nếu bị từ chối, nghiệm hiện hành ở lại A. Kết quả ở C chỉ là tình huống minh họa.'],
 ['Hạ nhiệt và khởi động lại','Với một worker cơ sở, nhiệt đầu giảm theo 0,75 mỗi chu kỳ. Hết chu kỳ, Chain quay về kỷ lục, thử cập nhật cây đường và làm nguội lại.']
 ],
 [
 ['Tuyến ban đầu','Hai xe có ngân sách 12 đơn vị đường mỗi xe. Số trong vòng là nhãn, bình phương khoảng cách không dùng ở đây. Tính độ dài Euclid từ điểm xuất phát, không yêu cầu trở về.'],
 ['Destroy · bỏ hai điểm','Bỏ tạm 2 và 4. Khoảng trống cho phép thay đổi thứ tự ghé và phân công. Mất điểm tạm thời này diễn ra bên trong một lần tạo ứng viên.'],
 ['Repair · chèn trở lại','Đổi xe phụ trách 2 và 4, chèn thêm nhãn 5. Quan sát độ dài từng tuyến. Trong search thật, Repair xét lợi ích toàn đội và có thể ưu tiên điểm ít phương án thay thế.'],
 ['Học từ kết quả','So phương án đã sửa với ban đầu. Bộ chọn phép sửa một ngày ghi thưởng cho kỷ lục, cải thiện và tốc độ. Trong Chain, Ruin có khối lượng cố định 15 trước khi chia cho Relay.']
 ],
 [
 ['Một nhãn còn thiếu','Hai xe đang có tuyến hợp lệ. Cần lấy thêm nhãn 5. Đây là bài toán hình học rút gọn, bỏ qua thời gian chờ và xăng để thấy rõ việc chuyển nhiệm vụ.'],
 ['Chèn nhãn 5 vào xe A','Giữ quán cũ khiến A vượt giới hạn. Nếu dừng tại đây, việc thêm 5 có thể làm mất nhãn khác hoặc mất hẹn.'],
 ['Tìm quán thay thế','Tạm rút nhãn 2 khỏi A. B có thể ghé một quán khác cùng nhãn gần tuyến của nó. Trong mã thật, ưu tiên chuyển một điểm không có giờ hẹn.'],
 ['Đánh giá một lần','B nhận nhiệm vụ lấy nhãn 2. A giữ 5. Hai chỉnh sửa được kiểm như một bước, tránh phải chấp nhận một nghiệm trung gian xấu. Relay không chuyển xăng giữa xe tuần tra.']
 ],
 [
 ['Các lịch đi tới cuối trận','So điểm trung tâm với robust2 của các ứng viên trong rollout nội bộ. Chỉ số ở đây thuộc Anchor, không phải ID trong Race ngoài.'],
 ['Giữ nhiều điểm xuất phát','AnchorBank giữ tối đa 20 lịch, tối đa hai đuôi cho cùng lệnh đầu. Ưu tiên lịch thắng rollout và lịch dẫn đầu trung tâm. Log không lưu đầy đủ danh tính mọi lịch cha.'],
 ['Vòng 1 · Phân việc','Mỗi ô là một worker. Màu biểu thị nhóm cha theo i mod k. Chọn một ô để xem kết quả và mốc lập kỷ lục cuối. Có thể có thêm lịch mang từ hôm trước.'],
 ['Vòng 2 · Chọn lại cha','Sau mô phỏng, gộp theo lệnh đầu. Các worker bắt đầu lại từ nhóm cha mới. Worker lẻ tăng trọng số suất lên 0,2. Màu nhóm được đánh lại ở mỗi vòng.']
 ],
 [
 ['Từ cha đến lịch tốt nhất','Theo dõi mức TC2 trung tâm cao nhất trước và sau mỗi vòng. Dữ liệu tổng kết tại ranh giới vòng, không phải đường hội tụ theo từng mili giây.'],
 ['Một bước sửa được thử','Chọn operator để xem số lần thử. Tính cả lần không tạo được đề xuất. Các số tính trên hai vòng chính, không gồm Race.'],
 ['Chấp nhận và kỷ lục','Cột tỷ lệ nhận và số kỷ lục kể hai câu chuyện khác nhau. Kỷ lục của một worker có thể chỉ tăng TC3. Không cộng chúng thành số điểm đội đạt được.'],
 ['Lưu cả bước bị từ chối','Ở worker bật relay, một lịch đã đánh giá đủ có thể tốt hơn theo bộ ba thực dù kém theo hàm dẫn hướng. Solver lưu kỷ lục rồi hoàn tác bước đi.']
 ],
 [
 ['Khóa lệnh đầu','Giữ lệnh hôm nay. Với mỗi kịch bản, mô phỏng và sửa lại tuyến những ngày còn lại, chạy Chain trên đuôi. Các ứng viên cùng khối dùng chung kịch bản và seed.'],
 ['Vòng 1 · Bốn ứng viên','Mỗi ứng viên được thử dưới năm khối. Xếp theo số lần đạt mục tiêu TC1, tổng TC2 rồi tổng TC3 ở các khối tính điểm.'],
 ['Vòng 2 · Đối đầu','Người thắng vòng 1 gặp đầu bảng trung tâm, hoặc người đứng thứ hai nếu đầu bảng đã thắng. Chọn từng dòng để so TC1, TC2 và TC3 của cả hai.'],
 ['Chốt lệnh hôm nay','Thử thay đổi tập mẫu bằng các nút ở bảng để xem độ nhạy. Khi bỏ mẫu, đây là phép tính giả định trên log, không chạy lại solver. Điểm thật của lệnh bị loại vẫn chưa biết.']
 ]
];
let chapter=0,phase=0,worker=0,chosenOp=0,beamWidth=2,temp=.35,loss=1,uniform=.04,block=0,excluded=new Set();
const opNames=['Missing','Extra','Drop','Relocate','Swap','Reverse','Tails','Border','Mode','Supply','Meet','Ruin','Tree','Shift','Relay'];
const fmt=x=>x.toLocaleString('vi-VN');
const stat=(name,value)=>`<div><small>${name}</small><strong>${value}</strong></div>`;
const rowStats=(...values)=>'<div class="stats">'+values.map(x=>stat(...x)).join('')+'</div>';
const chart=(s,h=310)=>`<svg viewBox="0 0 680 ${h}" class="chart" role="img" aria-label="${titles[chapter]} · ${lessons[chapter][phase][0]}">${s}</svg>`;
const svgText=(x,y,v,color='#20384c',size=16)=>`<text x="${x}" y="${y}" fill="${color}" font-size="${size}" text-anchor="middle" dominant-baseline="middle" font-weight="650">${v}</text>`;
const line=(x,y,X,Y,col='#94a5b1',dash='',w=3)=>`<path d="M${x} ${y}L${X} ${Y}" stroke="${col}" stroke-width="${w}" fill="none" stroke-dasharray="${dash}"/>`;
function circle(x,y,v,color,r=23){
  return `<circle cx="${x}" cy="${y}" r="${r}" fill="${color}" stroke="#fff" stroke-width="3"/>`+svgText(x,y+1,v,'white',r*.75);
}
function beamScene(){
  let s=circle(68,153,'S','#243b55',29)+svgText(68,205,'Sáng 1');
  let best=0;
  if(phase)for(let j=0;j<3;j++){
    const y=47+106*j,ok=j<beamWidth||phase===1,c=ok?colors[j%2]:'#929a9b';
    const id='ABC'[j],base=24-j;
    s+=line(100,153,262,y,c,ok?'':'5 6')+circle(289,y,id,c,27)+svgText(343,y,base,c,19);
    if(!ok)s+=svgText(430,y,'Loại','#84919d');
    if(phase===3&&ok){
      for(const [k,gain] of [[20,19],[24,20],[19,18]][j].entries()){
        const Y=y-20+k*44;
        best=Math.max(best,base+gain);
        s+=line(365,y,525,Y,c)+svgText(458,Y-9,'+'+gain,c,14)+circle(551,Y,base+gain,c,22);
      }
    }
  }
  return '<div class="choices">Độ rộng '+[1,2,3].map(i=>btn('width',i,i,beamWidth===i)).join('')+'</div>'+chart(s)+
    rowStats(['Mở',phase?'3 lịch':'1 gốc'],['Giữ',phase>=2?beamWidth:'—'],['TC2 sau 2 ngày',best||'—']);
}
function saScene(){
  const prob=Math.exp(-loss/temp),accepted=uniform<=prob;
  let s='';
  if(phase===3){
    for(let i=0;i<4;i++){
      const hot=.35*.75**i;
      const x=50+150*i;
      s+=svgText(x+65,272,'Chu kỳ '+(i+1))+svgText(x+34,226-500*hot-21,hot.toFixed(3),colors[0]);
      let path='';
      for(let j=0;j<=60;j++)path+=(j?'L':'M')+(x+j*2.46)+' '+(226-500*hot*(.05/hot)**(j/60));
      s+=`<path class="sweep" d="${path}" stroke="#14629c" stroke-width="4" fill="none"/>`;
      if(i<3)s+=line(x+148,201,x+150,226-500*hot*.75,colors[1],'4 4');
    }
    return chart(s)+rowStats(['Nhiệt đầu','0,35'],['Nhiệt cuối','0,05'],['Hệ số mỗi vòng','× 0,75']);
  }
  const y=92+loss*75;
  s+='<path stroke="#a5b9c2" stroke-width="4" fill="none" d="M30 246 Q95 92 165 92 C219 92 260 '+y+' 332 '+y+' S468 43 545 43Q598 43 648 216"/>';
  s+=circle(165,92,'A',colors[0])+circle(332,y,'B',colors[1])+circle(545,43,'C','#21816d');
  s+=svgText(165,48,'Hiện tại')+svgText(332,y+40,'−'+loss.toFixed(2))+svgText(545,87,'Kỷ lục mới');
  if(phase>0){
    const threshold=92-75*temp*Math.log(uniform);
    if(threshold<300)s+=line(80,threshold,608,threshold,'#91630b','7 6',2);
    s+=line(192,98,304,y,colors[1],'6 5');
    if(phase===2&&accepted)s+=line(356,y,521,52,'#21816d','6 5');
    if(phase===2&&!accepted)s+=line(305,y,192,101,colors[0],'',3);
  }
  return chart(s,307)+rowStats(['P = exp(−Δ / T)',(prob*100).toFixed(3)+'%'],['Mẫu U',uniform.toFixed(2)],['Quyết định',phase===2?(accepted?'Nhận B':'Giữ A'):'Chưa xét']);
}
function routeScene(){
  const relay=chapter===3;
  const P={A:[0,1],B:[0,7],1:[3,1],2:[9,1],3:[3,7],4:[8,7],5:[5,5],X:[10,7]};
  if(!relay){P[2]=[7,6];P[4]=[7,2];P[5]=[10,3]}
  const paths=(relay?[[['A',1,2],['B',3,4]],[['A',1,5,2],['B',3,4]],[['A',1,5],['B',3,4]],[['A',1,5],['B',3,4,'X']]]:
    [[['A',1,2],['B',3,4]],[['A',1],['B',3]],[['A',1,4,5],['B',3,2]],[['A',1,4,5],['B',3,2]]])[phase];
  const xy=k=>[65+P[k][0]*54,31+P[k][1]*35];
  let s='',dist=[0,0];
  for(let y=0;y<9;y++)s+=line(40,31+y*35,640,31+y*35,'#d8e1de','2 7',1);
  paths.forEach((path,i)=>path.slice(1).forEach((q,k)=>{
    const prev=path[k], [x,y]=P[q];
    dist[i]+=Math.hypot(x-P[prev][0],y-P[prev][1]);
    s+=line(...xy(prev),...xy(q),colors[i],'',5);
  }));
  for(const key of Object.keys(P)){
    if(key==='X'&&!relay)continue;
    const i=paths.findIndex(path=>path.map(String).includes(key)),[x,y]=xy(key);
    s+=circle(x,y,key==='X'?'2′':key,i<0?'#8999a6':colors[i],21);
    if(i<0&&key==='5')s+=svgText(x,y-34,'Còn thiếu',colors[1]);
  }
  const budget=relay?12:12;
  const marks=dist.map(n=>n.toFixed(2)+' / '+budget+(n>budget?' !':''));
  return chart(s,325)+rowStats(['Xe A',marks[0]],['Xe B',marks[1]],['Nhãn dự kiến',paths.flat().length-2]);
}

function workerScene(d){
  if(phase<2){
    if(day===6)return '<h3>Chỉ còn hôm nay</h3><p>Không gọi Anchor. Beam một ngày tạo cha trực tiếp cho Chain. Sang bước 3 để xem 20 kết quả.</p>'+rowStats(['Cha vòng đầu',d.rounds[0].k],['TC2 trước Chain',d.rounds[0].start]);
    if(phase===0){
      return '<div class="scroll"><table><thead><tr><th>Ứng viên</th><th>TC2 trung tâm</th><th>robust2</th></tr></thead><tbody>'+
      d.anchors.map(([id,v,w])=>`<tr><td>Gốc ${id}</td><td>${v}</td><td>${w}</td></tr>`).join('')+
      '</tbody></table></div>'+rowStats(['Lịch thắng Anchor',d.anchor],['Tốt nhất trước Chain',d.rounds[0].start]);
    }
    let s='';
    const k=d.rounds[0].k;
    for(let i=0;i<20;i++){
      const x=40+(i%10)*66,y=210+Math.floor(i/10)*55;
      s+=line(340+(i%k-(k-1)/2)*100,68,x,y,hues[i%k],'',1.4);
      s+=circle(x,y,i,hues[i%k],19);
    }
    for(let j=0;j<k;j++)s+=circle(340+(j-(k-1)/2)*100,56,'P'+(j+1),hues[j],25);
    return chart(s)+rowStats(['Cha',k],['Worker',20],['Phân công','i mod '+k]);
  }
  const round=phase-2,r=d.rounds[round],job=r.jobs[worker];
  return '<div class="workers">'+r.jobs.map(([tc2,tc3,t],i)=>
    btn('worker',i,`<b style="color:${hues[i%r.k]}">P${1+i%r.k} · W${i}</b><strong>${tc2}</strong> / ${tc3}<i style="--c:${hues[i%r.k]};--w:${t}%"></i>`,worker===i)).join('')+
    '</div><small>TC2 / TC3 · Vạch màu là mốc lập kỷ lục cuối trong lượt.</small>'+
    rowStats(['Worker '+worker,'P'+(1+worker%r.k)],['Kỷ lục cuối',job[2]+'%'],['Nhiệt đầu',(.35*[1,.6,1.6,1][worker%4]).toFixed(2)],['Relay',(Math.floor(worker/2)+round)%2?'Tắt':'Bật']);
}
const hues=['#155892','#b03c27','#147463','#8b5a9f','#9c6000','#1d758c','#5c627d','#9d315c','#496d27','#774b31'];
function chainScene(d){
  if(phase===0||phase===3){
    const scores=[d.rounds[0].start,d.rounds[1].start,d.to];
    const vals=['Trước Chain','Sau vòng 1','Sau vòng 2'];
    const min=Math.min(...scores)-1,max=Math.max(...scores)+1;
    const y=v=>260-(v-min)*215/(max-min);
    let s='';
    scores.forEach((v,i)=>{
      const x=105+i*235;
      if(i)s+=line(x-235,y(scores[i-1]),x,y(v),colors[0]);
      s+=circle(x,y(v),v,i===2?'#16816c':colors[0],30)+svgText(x,288,vals[i]);
    });
    return chart(s)+rowStats(['Lần thử',fmt(d.iter)],['Đã nhận',fmt(d.accepted)],['Cứu kỷ lục',d.rescued]);
  }
  const [a,b,c]=d.ops[chosenOp],col=phase===1?0:2,max=Math.max(...d.ops.map(x=>x[col]));
  return '<div class="ops">'+d.ops.map((r,i)=>btn('op',i,`<span>${opNames[i]}</span><i style="width:${r[col]*100/max}%"></i><b>${fmt(r[col])}</b>`,chosenOp===i)).join('')+'</div>'+
    rowStats([opNames[chosenOp],fmt(a)+' thử'],['Được nhận',(100*b/a).toFixed(2)+'%'],['Kỷ lục',c]);
}
function rank(group,omit,goal){
  return group.map(r=>{
    const samples=r.samples.filter((_,i)=>!omit.has(i));
    const scored=samples.filter(v=>v[0]!==1&&v[0]!==2);
    const sum=k=>scored.reduce((t,v)=>t+v[k],0);
    return {id:r.id,hits:samples.filter(v=>v[1]>=goal).length,two:sum(2),three:sum(3),count:scored.length};
  }).sort((a,b)=>b.hits-a.hits||b.two-a.two||b.three-a.three);
}
function raceScene(d){
  if(day===6)return '<h3>Ngày 7 không chạy Race</h3><p>Không còn đuôi để sửa. Chọn lịch đứng đầu theo bộ ba điểm. Chọn ngày 1–6 để xem hai vòng so sánh.</p>'+rowStats(['TC2 chốt',d.projected],['Số lịch',d.roots]);
  if(phase===0){
    let s='';
    const first=d.race[0][0];
    first.samples.forEach(([q,a,b,c],i)=>{
      const y=34+60*i;
      s+=line(145,154,311,y,colors[0])+line(315,y,477,y,'#71919a','5 4');
      s+=circle(318,y,q,'#1f7464',22)+svgText(549,y,b+' / '+c);
    });
    s+=circle(128,154,'ID '+first.id,colors[0],40);
    return chart(s)+rowStats(['Mục tiêu TC1',d.forecast1],['Lịch trước Race',d.roots],['Tải bổ sung','Theo kiểu xe']);
  }
  const round=phase===1?0:1,group=d.race[round],rows=group[0].samples;
  const ranked=rank(group,excluded,d.forecast1);
  const winner=ranked[0],what=excluded.size>0;
  let html='<div class="scroll"><table class="race"><thead><tr><th>Mẫu</th>'+group.map(x=>'<th>ID '+x.id+'</th>').join('')+'</tr></thead><tbody>';
  rows.forEach(([q],i)=>{
    const stress=q===1||q===2,off=excluded.has(i);
    html+=`<tr data-block="${i}" class="${off?'omit':stress?'stress':''} ${block===i?'focus':''}"><td><button data-block="${i}">${i+1} · ${q===0?'Gốc':q===1?'Cao':q===2?'Thấp':'M'+q}</button></td>`+
     group.map(x=>'<td>'+x.samples[i].slice(1).join(' / ')+'</td>').join('')+'</tr>';
  });
  html+='</tbody></table></div><small>TC1 / TC2 / TC3 · Cao và thấp chỉ kiểm TC1.</small>';
  const own=ranked.map(x=>['ID '+x.id+' · '+x.hits+' đạt'+(group.length===2&&x.count?' · TB '+(x.two/x.count).toFixed(2):''),x.two+' / '+x.three]);
  return html+rowStats(...own)+`<div class="result">${what?'Giả định':'Theo log'} · ${winner.count?'ID '+winner.id+' dẫn đầu · TB '+(winner.two/winner.count).toFixed(2)+' TC2':'Không có mẫu chấm TC2'}${what?' <button id="restoreSamples">Khôi phục</button>':''}</div>`;
}
function interact(d){
  if(chapter===1&&phase!==3)return [['temp','Nhiệt T',.01,1,.01,temp],['loss','Mức giảm Δ',.05,2,.05,loss],['uniform','Số rút U',.01,.99,.01,uniform]].map(([key,name,min,max,step,v])=>
    `<label>${name}<output>${v.toFixed(2)}</output><input type="range" id="${key}" min="${min}" max="${max}" step="${step}" value="${v}"></label>`).join('');
  if(chapter===0)return '<p><b>Trong MA</b><br>Với 20 luồng, beam của Anchor có bề rộng danh nghĩa 18. Lượt thăm dò giữ tối đa 6 trước khi xét giới hạn thời gian.</p>';
  if(chapter===2||chapter===3)return '<p><b>Cách đọc hình</b><br>Đường xanh và đỏ là hai xe cùng một đội. Điểm xám chưa có trong tuyến. 2′ là quán khác của cùng nhãn 2. Hình minh họa không mô phỏng luật hex.</p>';
  if(chapter===4)return '<p><b>Ghi chú</b><br>TC2 dự phóng trung tâm tính cả ngày đã qua. robust2 = 0,7 × trung bình + 0,3 × mức thấp nhất của ba kịch bản. Còn phải so TC1 trước.</p>';
  if(chapter===5)return '<p><b>Phạm vi đo</b><br>Hai vòng trên toàn bộ '+(7-day)+' ngày còn lại. Số lần thử không phải số lịch khác nhau. Xem thêm chương 3 và 5 của D1.</p>';
  if(chapter===6&&day!==6){
    if(phase===3)return '<p><b>Thử thay đổi mẫu</b><br>Bấm một dòng để loại hoặc đưa lại mẫu. Khóa gốc không đổi. Nếu bỏ nhóm bắt buộc, đây chỉ là so tổng giả định, không áp dụng cơ chế dự phòng của MA.</p>';
    if(phase)return '<p id="sampleNote"></p>';
    return '<p><b>Đọc từ trái qua phải</b><br>Lệnh đầu → mô hình tải → TC2 / TC3 khi sửa đuôi. 0 là trung tâm, 1 và 2 là tải cao và thấp. Các số lớn hơn là mô hình hành vi.</p>';
  }
  return '';
}
function paintScene(){
  const d=DATA.traces[seed][day];
  const view=[beamScene,saScene,routeScene,routeScene,workerScene,chainScene,raceScene][chapter];
  $('scene').innerHTML=view(d);
  if($('sampleNote')){
    const g=d.race[phase-1],v=g[0].samples[block][0];
    $('sampleNote').innerHTML='<b>Khối '+(block+1)+' · Mô hình '+v+'</b><br>'+g.map(x=>'ID '+x.id+' · '+x.samples[block].slice(1).join(' / ')).join('<br>');
  }
}
function showLesson(reset=true){
  if(reset){block=0;excluded.clear()}
  const d=DATA.traces[seed][day];
  const [title,detail]=lessons[chapter][phase];
  $('topic').textContent='· Seed '+seed+' · Ngày '+(day+1);
  $('labDays').innerHTML=games[seed].map((_,i)=>btn('morning',i,'N'+(i+1),day===i)).join('');
  $('chapters').innerHTML=titles.map((t,i)=>btn('chapter',i,'0'+(i+1)+'  '+t,i===chapter)).join('');
  $('dots').innerHTML=[0,1,2,3].map(i=>btn('phase',i,i+1,i===phase)).join('');
  $('backStep').disabled=chapter===0&&phase===0;
  $('nextStep').textContent=chapter===6&&phase===3?'Xem trận →':'Tiếp →';
  const last=day===6&&(chapter===6||chapter===4&&phase<2);
  $('explain').innerHTML=`<div class="kicker">${chapter<4?'MINH HỌA':excluded.size?'GIẢ ĐỊNH':'LOG THẬT'} · BƯỚC ${phase+1}/4</div>
    <h2>${last?'Ngày cuối':title}</h2><p>${last?'Không còn ngày kế tiếp. Solver phân bổ thời gian cho beam một ngày và hai vòng Chain.':detail}</p>
    ${last?'':interact(d)}
    <div class="context"><b>${names[0]} · Kết quả hết ngày ${day+1}</b><br>${current.scores[0].join(' / ')} · TC1 / TC2 / TC3</div>
    <button id="case906">Xem quyết định 157 hay 158 ↗</button>`;
  $('case906').onclick=()=>{seed=906;day=0;tick=0;updateDay();chapter=6;phase=2;showLesson()};
  paintScene();
}
function moveStep(dir){
  let index=chapter*4+phase+dir;
  if(index>=28)return mode(false);
  index=Math.max(0,index);chapter=Math.floor(index/4);phase=index%4;showLesson();
}
function mode(lab){
  pause();$('replay').hidden=lab;$('lab').hidden=!lab;
  $('replayMode').classList.toggle('on',!lab);$('labMode').classList.toggle('on',lab);
  if(lab)showLesson();else{updateDay();size()}
}
$('labMode').onclick=()=>mode(true);
$('replayMode').onclick=()=>mode(false);
$('backStep').onclick=()=>moveStep(-1);
$('nextStep').onclick=()=>moveStep(1);
bind('chapters','chapter',i=>{chapter=i;phase=0;showLesson()});
bind('labDays','morning',i=>{day=i;tick=0;updateDay();showLesson()});
bind('dots','phase',i=>{phase=i;showLesson()});
bind('scene','worker',i=>{worker=i;paintScene()});
bind('scene','op',i=>{chosenOp=i;paintScene()});
bind('scene','width',i=>{beamWidth=i;paintScene()});
bind('scene','block',i=>{
  block=i;
  if(phase===3){
    if(!excluded.delete(i))excluded.add(i);
    $('explain').querySelector('.kicker').textContent=(excluded.size?'GIẢ ĐỊNH':'LOG THẬT')+' · BƯỚC 4/4';
  }
  paintScene();
});
$('scene').addEventListener('click',e=>{
  if(e.target.id==='restoreSamples')showLesson();
});
$('explain').oninput=e=>{
  const n=Number(e.target.value);
  if(e.target.id==='temp')temp=n;
  if(e.target.id==='loss')loss=n;
  if(e.target.id==='uniform')uniform=n;
  e.target.previousElementSibling.value=n.toFixed(2);paintScene();
};
document.addEventListener('keydown',e=>{
  if($('lab').hidden||$('guide').open||e.target.tagName==='INPUT')return;
  if(e.key==='ArrowLeft'||e.key==='ArrowRight'){e.preventDefault();moveStep(e.key==='ArrowLeft'?-1:1)}
});
let guided=0;
function stopGuide(){
  clearInterval(guided);guided=0;
  $('autoSteps').textContent='▶ Tự chạy';
}
$('autoSteps').onclick=()=>{
  if(guided)return stopGuide();
  if(chapter===6&&phase===3){chapter=phase=0;showLesson()}
  $('autoSteps').textContent='Ⅱ Dừng';
  guided=setInterval(()=>{
    moveStep(1);
    if(chapter===6&&phase===3)stopGuide();
  },6000);
};
document.addEventListener('click',e=>{if(e.target.id!=='autoSteps')stopGuide()},true);
document.addEventListener('keydown',e=>{if(e.target.id!=='autoSteps')stopGuide()},true);
document.addEventListener('visibilitychange',()=>{if(document.hidden)stopGuide()});
if(params.get('mode')==='lab'){
  chapter=Math.max(0,Math.min(6,(parseInt(params.get('chapter'))||1)-1));
  phase=Math.max(0,Math.min(3,(parseInt(params.get('step'))||1)-1));mode(true);
}
