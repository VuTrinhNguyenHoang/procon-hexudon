"""Rebuild the evidence tables without launching the solver."""
from pathlib import Path
import re, csv, json, statistics as st
from collections import Counter
if not __debug__:
    raise RuntimeError('Run without -O so the data checks remain active')

here = Path(__file__).resolve().parent
base = here.parents[1] / 'results/multi-anchor'
ops = 'Missing Extra Drop Relocate Swap Reverse Tails Border Mode Supply Meet Ruin Tree Shift Relay'.split()
seeds = range(901,909)
totals = Counter()
days = []
rows = []
def val(s,k):
    return int(re.search(r'\b'+k+r'=(\d+)',s)[1])
def table(headers,records):
    return '\n'.join(['| '+headers+' |','|'+'---|'*(headers.count('|')+1)] +
                     ['| '+' | '.join(map(str,r))+' |' for r in records])
with (base/'scores.csv').open() as file:
    db = {(int(r['seed']),r['tag']):r for r in csv.DictReader(file)}
def series(tag,key):
    return [int(db[s,tag][key]) for s in seeds]
for seed in seeds:
    trace = (here/f'traces/{seed}.txt').read_text().splitlines()
    game = json.loads((base/f'{seed}.json').read_text())
    last = [0,0]
    count = 0
    for line in trace:
        if line.startswith('wchain total'):
            chain = line
            stats = [tuple(map(int,x.split('/'))) for x in line.split('attempts/accepted/best ')[1].split()]
            assert len(stats)==16 and stats[-1]==(0,0,0)
            assert sum(a for a,_,_ in stats)==val(chain,'iter')
            for name,values in zip(ops,stats):
                totals.update({(name,i):v for i,v in enumerate(values)})
        if line.startswith('window day='):
            d = val(line,'day')
            assert count==d
            count+=1
            h = game['days'][d]
            a,b = h['scores']
            assert a[1]-last[0]==val(line,'today') and a[1]==val(line,'tc2_before')+val(line,'today')
            assert val(chain,'failed')==0
            roads = Counter(x['status'] for x in h['obs'][0]['traffics'])
            days.append(dict(seed=seed,day=d+1,tc1=a[0],ma=a[1]-last[0],hz=b[1]-last[1],
                             gap=a[1]-b[1],busy=roads[1],jam=roads[2],
                             start=val(chain,'from'),end=val(chain,'to'),chosen=val(line,'projected'),
                             winner=val(line,'winner'),expanded=val(line,'expanded'),
                             it=val(chain,'iter'),accepted=val(chain,'accepted'),rescued=val(chain,'rescued')))
            last=[a[1],b[1]]
    assert count==7 and last==[int(db[seed,'MA'][k]) for k in ['tc2','hz2']]
    rows.append([seed,*a,*b,a[1]-b[1]])
text=['# Phụ lục số liệu tái tính', 'Chạy `python3 docs/D1/analyze.py` từ gốc repo. Script chỉ đọc replay, CSV và các dòng log đã trích. Ngày hiển thị từ 1. Mỗi bảng dùng cùng tám seed 901–908.', '## Điểm kết thúc',
      table('Seed | MA 1 | MA 2 | MA 3 | HZ 1 | HZ 2 | HZ 3 | ΔTC2',rows)]
comp=[]
for tag in ['F3ASC','P1','MA','ME']:
    x=series(tag,'tc2')
    delta=[a-b for a,b in zip(series('MA','tc2'),x)]
    comp.append([tag,st.mean(x),st.mean(series(tag,'tc3')),st.stdev(x),st.mean(delta),st.stdev(delta)/len(delta)**.5])
text+=['## So theo seed',table('Bản | TB TC2 | TB TC3 | SD TC2 | MA trừ bản này (TC2) | SE chênh lệch',[[r[0],*[f'{v:.3f}' for v in r[1:]]] for r in comp])]
for seed in [901,906]:
    text += [f'## Seed {seed}',table('Ngày | TC1 MA | TC2 ngày MA | TC2 ngày HZ | ΔTC2 lũy kế | Bận | Tắc | Trước Chain | Sau Chain | Lịch chọn | ID',
            [[r[k] for k in 'day tc1 ma hz gap busy jam start end chosen winner'.split()] for r in days if r['seed']==seed])]
text+=['Bận và tắc đếm ô đường sáng đó. Ba cột lịch là TC2 cuối trận dự phóng với tải trung tâm. ID là chỉ số trong finals của riêng buổi sáng đó.']
daily=[]
for d in range(1,8):
    rs=[r for r in days if r['day']==d]
    def avg(k): return st.mean(r[k] for r in rs)
    daily.append([d,avg('ma'),avg('hz'),avg('gap'),avg('start'),avg('end'),avg('chosen'),round(avg('it')/1e6,2),sum(r['winner']!=0 for r in rs),sum(r['expanded']>0 for r in rs)])
text+=['## Trung bình từng ngày',table('Ngày | MA ngày | HZ ngày | Δ lũy kế | Trước | Sau | Chọn | Triệu vòng | ID khác 0 (số trận) | Mở beam ngoài (số trận)',daily)]
def total(k):return sum(r[k] for r in days)
text += ['## Hoạt động của Chain',f"Tổng {total('it'):,} lần thử, {total('accepted'):,} lần nhận, {total('rescued')} lần lưu kỷ lục dù từ chối bước đi. Chỉ tính wchain total của hai vòng chính, loại phần tìm kiếm đuôi trong Race."]
out=[]
for op in ops:
    a,b,c=[totals[op,i] for i in range(3)]
    out.append([op,a,b,f'{100*b/a:.2f}',c,f'{1e6*c/a:.2f}'])
text += [table('Phép sửa | Thử | Nhận | % nhận | Kỷ lục | Kỷ lục / triệu lần thử',out),
         'Kỷ lục là cập nhật tốt nhất riêng của worker, gồm cả rescued. Phép sửa thất bại vẫn tính vào số lần thử. Các số này không đo tác động nhân quả.']
# Recompute the per-day brands from orders, not from the solver's projected score.
import sys
sys.path.insert(0,str(here.parents[1]/'benchmark'))
from final import configuration, spec, Match
missing = [Counter(),Counter()]
cases = []
carry = Counter()
for seed in seeds:
    _,g,kinds=configuration(spec(seed))
    sim=Match(g,[kinds,kinds])
    outlets=Counter(x['brand'] for x in g.spots if x['stocks']>0)
    game=json.loads((base/f'{seed}.json').read_text())
    for day,h in enumerate(game['days'],1):
        assert h['obs']==[sim.obs(0),sim.obs(1)]
        result=sim.advance(h['plans'])
        assert h['scores']==[list(sim.score(i)) for i in [0,1]]
        absent=[]
        for i in [0,1]:
            skipped=sorted(set(outlets)-set(result[i]['brands']))
            missing[i].update(skipped)
            absent.append(', '.join(map(str,skipped)) or '—')
        if seed in (901,906): cases.append([seed,day,*absent])
    trace=(here/f'traces/{seed}.txt').read_text()
    c=re.findall(r'^wcarry .*?kept=(\d+) of=(\d+)',trace,re.M)
    assert len(c)==6
    carry.update(int(k) for k,n in c)
    if seed==906:
        sample=re.findall('^wtrial phase=2 id=(\\d+) .*?samples=(.*)',trace,re.M)[:2]
        computed={}
        for candidate,raw in sample:
            trials=[list(map(int,x.split('/'))) for x in raw.split(',') if x]
            computed[candidate]=(sum(v[1]>=25 for v in trials),*[sum(v[i] for v in trials if v[0] not in (1,2)) for i in (2,3)])
        assert computed=={'2':(10,1238,1296),'0':(10,1214,1260)},computed
text+=['## Nhãn vắng theo replay',table('Seed | Ngày | MA thiếu | HZ thiếu',cases),
       'ID nhãn theo JSON gốc. Mỗi ngày đếm một lần cho từng nhãn vắng.',
       table('Đội | Tổng lượt vắng | Vắng nhãn một quán | Năm ID vắng thường nhất (số ngày)',
       [[name,sum(c.values()),sum(v for b,v in c.items() if outlets[b]==1),', '.join(f'{b} ({n})' for b,n in c.most_common(5))] for name,c in zip(['MA','HZ'],missing)]),
       f'Trong {sum(carry.values())} bản ghi wcarry, {carry[0]} bản ghi không giữ nguyên được ngày nào trước khi sửa.']
(here/'data.md').write_text('\n\n'.join(text)+'\n')
