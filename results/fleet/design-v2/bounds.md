# Cận trên TC2 · 15 map Nhật

[Thiết kế](README.md) · Mốc một xe F3ASC (`../../../runs/f3asc/scores.csv`). Tính từ JSON địa phương. Các cận nới lỏng dùng để sàng lọc. Chưa dùng làm điều kiện loại trong MA.

## Lập luận

Gọi B là số nhãn, D số ngày, N số xe, F dung tích. Khi không có tiếp tế, cả đội dùng tối đa NF xăng. Dijkstra trên ô nguồn, bỏ ao, trọng số xăng đồng bằng 1 và các ô khác 2. Hai đỉnh nhãn nối bằng khoảng cách nhỏ nhất hai chiều giữa mọi cặp quán mang hai nhãn. Cách lấy min cho phép đổi quán trong cùng nhãn miễn phí nên chỉ làm cận lạc quan hơn.

Mỗi ngày, với mỗi nhãn đạt được chọn đúng một lần nhận suất đại diện. Trên từng xe xếp các đại diện theo thời gian. Mỗi đoạn giữa hai đại diện tốn ít nhất chi phí cạnh tương ứng. Các dãy rời nhau tạo rừng vì mỗi nhãn được gán đúng một lần. Nếu đạt K nhãn với N xe thì rừng có ít nhất max(0,K−N) cạnh. Các điểm ghé trung gian, nhãn lặp, kho và xe khác không thể làm giảm chi phí dưới đường đi ngắn nhất. Ngày 1 thêm siêu nguồn nối tới nhãn bằng giá rẻ nhất từ bất kỳ vị trí xuất phát nào. Với mỗi dãy có phục vụ, tính thêm cạnh từ nguồn tới nhãn đầu, tổng cộng K cạnh không chu trình. Từ ngày 2, cho tối đa N nhãn đầu miễn phí, kể cả chờ tại quán.

Kruskal lấy r cạnh rẻ nhất không tạo chu trình sẽ có chi phí tối thiểu cho r cạnh rừng. Dùng mọi nhãn thay vì phải biết trước tập K nhãn, nên chi phí này là cận dưới. Ghép dãy chi phí biên ngày 1 với D−1 bản của dãy ngày sau rồi sắp tăng, bỏ cả giới hạn thời gian, vị trí qua đêm và xăng từng xe. Nếu tổng k phần tử nhỏ nhất vượt NF thì TC2 < k. Giới hạn này độc lập với traffic vì lượng xăng theo ô không thay đổi.

Để xét 1 và 2 xe tiếp, thay trọng số bằng thời gian đường thoáng, bỏ hạn xăng, cho N−k xe phục vụ và ngân sách từng ngày (N−k)S_d. Ngày 1 cho phép dùng mọi vị trí xuất phát để có cận chung. Tính từng ngày rồi cộng. Cận này thường rất lỏng.

## Kết quả

Cột lần lượt là map, B×D, NF, xăng tối thiểu theo cận để phủ đủ mọi ngày, trần TC2 không tiếp tế, trần theo thời gian một xe và hai xe.

```text
final 175 700 1251 141 175 175
practice 50 160 111 50 50 50
revival1 60 160 291 45 60 59
revival2 60 160 312 44 60 57
revival3 60 160 284 43 60 59
round1 50 160 221 43 50 50
round2 50 160 245 40 50 50
round3 50 160 240 43 50 49
round4 50 160 218 44 50 50
round5 50 160 166 49 50 50
round6 50 160 218 44 50 50
semi1 108 400 663 85 108 108
semi2 108 400 547 93 108 106
semi3 108 400 663 82 108 106
semi4 108 400 540 93 108 107
```

Final với NF=700. Chi phí dưới cho 141/142/158/175 lần lượt là 695/709/944/1251. Do đó tối đa 141, không đảm bảo đạt 141. Đối chứng F3ASC một xe từng đạt TC2 lần lượt Final 157, Practice 49, Revival 52/51/55, Round 41/47/45/42/45/44 và Semi 97/98/91/97. Mười map vượt nghiêm ngặt cận không tiếp tế. Round 6 hòa cận nên còn phải xét TC3. Nếu đánh giá đội hình trước trận chỉ có dự báo, cần phân biệt cận chắc chắn của 0 xe với điểm chưa chắc đạt của đội có tiếp tế. Kiểm thử riêng trước khi loại cứng.

## Tái tính chỉ đọc

Chạy từ thư mục gốc procon2027_japan trên WSL. Áp dụng cho 15 map đã kiểm có B ≥ N.

```bash
cd hexjp; python3 -B - <<'PY'
from hexjp.rules import Game
import json,heapq,glob
for f in sorted(glob.glob('maps/*.json')):
 g=Game.from_config(json.load(open(f)));n=len(g.agents);s=g.spots;B=len(set(x['brand'] for x in s));D=g.days
 adj=[[v for i in range(6) if (v:=g.neighbor(u,i))>=0 and g.cells[v]!=3]for u in range(g.n_cells)]
 def cost(u):
  d=[99999]*g.n_cells;d[u]=0;q=[(0,u)]
  while q:
   a,i=heapq.heappop(q)
   if d[i]!=a:continue
   z=a+((1 if g.cells[i]==0 else 2) if fuel else [2,1,3,9999][g.cells[i]])
   for j in adj[i]:
    if d[j]>z:d[j]=z;heapq.heappush(q,(z,j))
  return d
 fuel=True
 dist={i:cost(i) for i in g.agents+[x['pos'] for x in s]}
 b=sorted(set(x['brand'] for x in s))
 def forest(day1):
  edges=[(min(dist[x['pos']][y['pos']],dist[y['pos']][x['pos']]),x['brand'],y['brand']) for x in s for y in s if x['brand']<y['brand']]
  if day1:edges.extend((dist[u][x['pos']],-1,x['brand']) for x in s for u in g.agents)
  p={k:k for k in b+[-1]}
  def root(k):
   while k!=p[k]:k=p[k]
   return k
  vals=[]
  for w,i,j in sorted(edges):
   a,c=root(i),root(j)
   if a!=c:p[a]=c;vals.append(w)
  return vals
 fees=sorted(forest(True)+([0]*n+forest(False)[:B-n])*(D-1))
 cap=g.fuel_limit*n
 def ub(xs,budget):
  return max(i for i in range(len(xs)+1) if sum(xs[:i])<=budget)
 if n==7:assert [sum(fees[:i]) for i in (141,142,158,175)]==[695,709,944,1251]
 fuel=False
 dist={i:cost(i) for i in g.agents+[x['pos'] for x in s]}
 def timebound(k):
  r=min(B,n-k)
  return sum(ub(forest(True) if d==0 else [0]*r+forest(False)[:B-r],(n-k)*h) for d,h in enumerate(g.day_steps))
 print(f[5:-5], B*D, cap, sum(fees), ub(fees,cap),timebound(1),timebound(2))
PY
```


Các đường dẫn tương đối ở dạng mã trong bản ghi lịch sử tham chiếu workspace nghiên cứu gốc.
