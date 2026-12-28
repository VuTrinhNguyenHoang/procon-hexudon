[D1](README.md) / 2 · Sinh nghiệm

# Từ 29 đội hình đến năm lịch khởi tạo

Hai xe có thể cùng chọn quán tốt nhất rồi tranh suất, bỏ hẹn hoặc kết thúc ở góc xa. MA có ba thang quyết định. Bộ chọn xe thử cả trận bằng thuật toán rẻ. Tìm kiếm cục bộ sửa lộ trình dưới cùng một trạng thái sáng. Beam giữ nhiều **trạng thái sáng kế tiếp** để trì hoãn quyết định chọn tuyến.

## 2.1 Chọn xe trước trận

[Planner::select](../../src/planner.cpp#L222) xét không xe tiếp tế, N lựa chọn một xe và $\binom N2$ lựa chọn hai xe khi $N\ge3$. Final có 29 ứng viên. `matchedFleet` và `fleetRivals` mặc định tắt. Cần đọc nhánh [từ dòng 326](../../src/planner.cpp#L326).

```text
A ← danh sách đội hình, đưa đội có xe tiếp tế số 1 lên đầu
khi |A| > 1 và còn trên 20 ms
    k ← |A|, J ← max(số worker, k)
    dành phần r của thời gian còn lại cho vòng này
    h ← số ngày dò theo thời gian vòng và J
    song song cho j trong 0..J−1
        đội ← A[j mod k], tất cả đầy bình
        chạy h ngày, mỗi ngày gọi search, kiểm lệnh, chuyển trạng thái
        không cộng tải đối thủ trong phép dò
        ghi điểm V nếu hoàn tất
    nếu một trong k lượt đầu thiếu, ngừng vòng
    cộng V/h vào thống kê từng đội, giữ ceil(k/2) theo trung bình tích lũy
trả đội đứng đầu
```

Với $k>2$, $r=\max(0.36,1/(1+\lceil\log_2 k\rceil))$. Khi còn hai đội, r bằng 1. Với t giây ngân sách vòng và n worker, $h=\min(D,\max(1,\lfloor tn/(0.025J)\rfloor))$. Sàng lọc đủ vòng đi qua 29 → 15 → 8 → 4 → 2 → 1. Giá trị trước chia độ sâu là

$$V=C_2+0.01 C_3+2|U|+\Phi(S).$$

Seed tìm ngày d theo `base+101*d+j/k`, chia nguyên. Các nhóm đủ k có chung seed, phần dư có thể khiến số mẫu không đều. Mỗi đội tích lũy cả điểm của vòng ít thời gian. Bộ dò chỉ gọi `search` một ngày, trong khi bộ thi có Chain và Race. Đội phối hợp tốt nhờ nhiều ngày có thể bị loại sớm. Trong đối chứng 901–908 hai bên cố định xe 5. [Chương 5](05-evidence.md) dùng dữ liệu khác để đánh giá bước này.

## 2.2 Đường đi là một biến quyết định

[Paths](../../src/core.cpp#L135) lập cây ngược về đích. Với cạnh $p\to v$, t là thời gian rời p, f là xăng rời p.

| Mode | Chi phí cạnh ở Paths | Lý do |
|---|---|---|
| 0 | $4096t+f$ | Ưu tiên nhanh, phá hòa bằng xăng trên các tuyến ngắn |
| 1 | $4096f+t$ | Giữ xăng, chấp nhận tốn tick |
| 2 | $t+f$ | Đổi trực tiếp thời gian với xăng |
| 3 | $4t-3\mathbf1[v\text{ có quán}]$ | Khuyến khích ghé quán trên đường |

Hai tuyến giả định có tổng (tick, xăng) là (5,10) và (7,6). Mode 0 chọn tuyến đầu, mode 1 và 2 chọn tuyến sau. Nếu còn 6 tick và 8 xăng, cả hai đều không đủ. Không thể thay hai ràng buộc bằng một điểm cộng đơn nhất. Mode 3 cũng không biết tồn kho.

[Chain::Trees](../../src/chain.cpp#L40) lưu khóa chính trong 16 bit cao, phá hòa trong phần thấp và dùng 17 bucket vòng. Tạo cây khi cần theo đích và mode. Chi phí chính lớn nhất là $4\times4=16$. Ma trận `fuelMatrix` tĩnh dùng cạnh giá 1 hoặc 2 và 3 bucket. Cây thời gian phụ thuộc traffic, ma trận xăng thì không.

## 2.3 Một ngày · hàm dẫn hướng cục bộ

[Engine::evaluate](../../src/search.cpp#L151) giải mã xe tiếp tế trước rồi xe tuần tra. Mỗi tuyến giữ mặt nạ quán đã ghé. Cộng theo tồn kho rồi quy về nhãn. Ký hiệu x là số nhãn hôm nay, u là số nhãn mới, y là số suất. Nhánh thường dùng

$$G=x+\nu u+\beta y+\lambda R.$$

| Trường hợp | $\nu$ | $\beta$ | $\lambda$ |
|---|---:|---:|---:|
| Ngày 1 còn tương lai | 0 | 0.013 | 1 |
| Ngày giữa | 65 | 0.013 | 1 |
| Ngày cuối, kể cả trận một ngày | 65 | 0.009 | 0.0001 |

Ngày đầu u=x nên thêm 65 chỉ phóng đại cùng một tín hiệu. Ngày giữa 65 ưu tiên rất mạnh việc lấy nhãn mới. Nó không tăng tuyến tính theo ngày. Đây là sức ép có thể khiến tập ứng viên cục bộ thiên về phủ sớm dù tầng sau đánh giá cả trận.

Với xe tuần tra i, $e_i,m_i,t_i$ là số điểm dư, bộ đếm hẹn lỗi và tick đã dùng theo decoder, $f_i$ là xăng cuối, $d_i$ là khoảng cách xăng đến xe tiếp tế gần nhất, lấy F làm trần và mặc định. Ký hiệu $[z]_+=\max(0,z)$.

$$R=-0.002\sum_{\rm all} e_i-\sum_{\rm patrol}(0.003m_i+0.00017t_i)+\mathbf1_{\rm còn\ ngày}\sum_{\rm patrol}R_i,$$

$$R_i=0.0018\min(f_i,\lfloor F/2\rfloor)-\rho[d_i-f_i]_+-1.03\mathbf1[f_i<c(p_i)].$$

$\rho$ lấy lần lượt 0.003, 0.005, 0.008, 0.010, 0.013, 0.017, 0.024 theo `profile % 7` rồi nhân `fuelScale`. Xe còn 8 xăng, giá rời ô 2, profile dùng 0.010. Nếu xe tiếp tế cách 6 xăng thì phần R bằng 0.0144. Cách 18 xăng thì còn −0.0856. Chênh 0.1 chỉ phản ánh khoảng cách cuối ngày, chưa xác nhận giờ hẹn. Khi xăng dưới giá rời ô, hình phạt 1.03 vẫn xuất hiện ngay cả khi xe tiếp tế gần đó.

Nhánh `polish` trong Anchor đặt $\beta=0.085$ cho lượt được chọn nếu chưa cuối, nhân `fuelScale` với 0.6, bật `stockRepair`. Đó là một cách dành một phần lượt thử cho TC3.

## 2.4 ALNS và SA của một ngày

Giả sử xe A giữ quán X. Chèn Y vào A làm mất X. Nếu chỉ cho bước cải thiện ngay, không có cơ hội chuyển X sang B sau khi đổi đường B. Destroy bỏ một phần lời giải, Repair thử chèn lại theo lợi ích **cả đội**. Trong [repair](../../src/search.cpp#L235), nếu hai giá trị chèn tốt nhất là $g_1,g_2$, điểm ưu tiên là $g_1-0.92\max(0,g_2)+0.002U$ khi bật regret. Ưu tiên việc có ít lựa chọn thay thế. Ví dụ 1.0 và 0.1 cho 0.908, cao hơn 1.1 và 1.0 chỉ cho 0.18, bỏ qua nhiễu.

[selectMove](../../src/search.cpp#L576) dùng khối lượng lấy mẫu trước điều chỉnh, chưa phải phần trăm.

| Phép | Khối lượng | Chức năng |
|---|---|---|
| Insert, Erase, Relocate | 16, 12, 15 | Thêm, xóa, dời điểm dừng |
| Reverse, Swap, Path | 7, 9, 7 | Đảo thứ tự, trao đổi, đổi mode đường |
| Meeting, Supplier | 8, 13 | Sửa hẹn, sửa tuyến tiếp tế |
| Destroy, Beam | 1, 0.6 | Phá sửa một phần, xây lại bằng beam |
| Pair, Joint | 6, 4 | Tìm phối hợp nhiều tuyến |

Bỏ phép không áp dụng được. Đặt $n_i,r_i$ là số lần và thưởng suy giảm, t là số vòng, p là profile. Lấy ngẫu nhiên theo

$$w_i=b_i(1+\mathbf1[i=p\bmod 12])\ \mathrm{clip}_{[0.4,4]}\left(0.4+\frac{r_i}{n_i+1}+0.5\sqrt{\frac{\log(2+t)}{n_i+1}}\right).$$

Sau khi thử phép i mất $\delta$ nano giây, $n_i\gets0.98n_i+1$. Đặt $\Delta=G'-G$, thưởng tức thời $u=10\mathbf1[\text{kỷ lục}]+\min(3,[\Delta]_+)$. Cập nhật $r_i\gets0.98r_i+u\min(10,20000/\max(1,\delta))$. Ưu tiên phép nhanh nếu cải thiện tương đương. Thưởng không đo lợi ích bước xấu mở đường cho bước sau.

[Vòng search](../../src/search.cpp#L694) chia thời gian B giây thành $\mathrm{clip}_{[1,12]}(1+\lfloor18B\rfloor)$ chu kỳ. Gọi u là phần chu kỳ đã qua, L khởi đầu 0.7 và cập nhật $L\gets0.98L+0.02(-\Delta)$ khi $-6<\Delta<-0.001$.

$$T=(0.19+0.07(p\bmod7))\cdot heat\cdot L\cdot0.008^u.$$

Sau 92% tổng giờ nhân thêm 0.05. Nhận mọi bước không kém. Đa số profile nhận bước xấu với xác suất $\exp(\Delta/T)$. Profile `p%4==3` so với lịch sử cách 48 bước, chỉ cho giảm trước mốc 92%. Sang chu kỳ, khởi động lại từ kỷ lục, có thể trộn từng tuyến với lịch nhận từ kho chung và phá sửa tiếp. Công bố kỷ lục có khoảng cách khoảng 20 ms.

## 2.5 Beam qua các buổi sáng

[WindowPlanner::anchor](../../src/window_plan.inc#L220) tạo `Planner other`, sao chép dự báo, lịch mang sang và dùng cùng pool. Nó đặt `width=0` nên [baseline](../../src/planner.cpp#L419) tự chọn $\mathrm{clip}_{[3,32]}(n-2)=18$ ở 20 luồng. Mục tiêu giữ 6 gốc. Khi đủ giờ, 78% ngân sách Anchor cho beam, phần còn lại so rollout. Lượt thăm dò đầu dùng 12% phần beam với bề rộng danh nghĩa 6. Lượt sau có thể giữ 18, còn phụ thuộc thời gian.

```text
beam ← {trạng thái sáng thật, chuỗi rỗng}
mỗi tầng ngày d
    tạo Archive riêng cho từng trạng thái cha
    chạy search nhiều profile, đưa lệnh vào Archive sau mô phỏng
    chuyển từng lệnh thành trạng thái ngày sau dưới tải trung tâm
    nếu là tầng cuối, đưa lịch đầy đủ vào AnchorBank và tập finalist
    nếu chưa cuối, giữ các gốc được bảo vệ và trạng thái đa dạng
so rollout trên tối đa sáu lệnh đầu cùng mức TC1
chọn lịch thắng và bổ sung các lịch khác từ AnchorBank
```

[estimate](../../src/planner.cpp#L79) dùng TC2 tích lũy và tập nhãn toàn trận.

$$E(S)=C_2+0.012C_3+\alpha|U|+\Phi(S)+V_\theta(S),\qquad \alpha=0.20\ \text{khi }S.day=1,\ \text{còn lại }3.$$

`S.day=1` là trạng thái sau ngày thi đầu tiên. Gọi R là hợp nhãn có thể tới theo khoảng cách xăng của từng xe tuần tra, chưa giới hạn tick. Khi chưa kết thúc trận,

$$\Phi=\sum_i(0.007\min(f_i,\lfloor2F/3\rfloor)-0.009[d_i-f_i]_+-0.6\mathbf1[f_i<c(p_i)])+0.045|R|+0.18|R\setminus U|.$$

$\Phi=0$ khi hết ngày thi. [prune](../../src/planner.cpp#L148) dùng khoảng cách trung bình theo xe của $\mathbf1[p_i\ne p'_i]+0.025\min(20,|f_i-f'_i|)$, cộng $0.10|U\triangle U'|$. Xếp điểm E cộng 0.45 lần khoảng cách gần nhất, 0.65 nếu gốc chưa có và $10^5$ cho gốc bảo vệ, kèm hạn ngạch gốc. Mục đích là tránh cả beam tập trung vào nhiều bản chỉnh nhẹ của cùng lệnh.

[Nhánh joint](../../src/planner.cpp#L685) dùng $C_2+0.055C_3+3|U|+0.12\Phi+0.05C_{2,\text{bước đầu}}$ khi còn ngày, chuyển sang $10^9|U|+10^5C_2+C_3$ nếu chạm cuối trận. `nextCoverage=0.35` còn điều kiện tối đa 256 ô và 16 quán nên không áp dụng cho Final.

**Thích nghi cấp profile.** Tám profile khởi đầu cùng `opt.local`. Một số job sau tám job đầu thi đấu cặp theo $quality+terminal+0.6/\sqrt{1+visits}$. Điểm quality cập nhật $0.9Q+0.1\mathbf1[\text{lệnh đứng đầu Archive}]$. Khi mỗi profile có ít nhất tám lượt, profile yếu sao chép profile mạnh và nhân riêng heat, fuelScale với 0.8 hoặc 1.25, chặn trong [0.4,2.5].

**Giới hạn học.** [ValueModel](../../src/learning.hpp) dùng sáu đặc trưng chuẩn hóa về xăng, thiếu xăng, bất động, độ phủ tới được, nhãn mới tới được và tải. Với chênh đặc trưng x, dự đoán $\mathrm{clip}_{[-1,1]}(\theta^\top x)$. Sai số e của chênh phần dư rollout được chặn ở ±2.

$$\theta\gets\mathrm{clip}_{[-2,2]}(0.998\theta+0.12e\,x/(0.1+\|x\|^2)).$$

Nhưng `other` là đối tượng mới mỗi sáng. [observe](../../src/planner.cpp#L980) nằm cuối rollout sau khi đã xếp ứng viên, không có bước chuyển lại trọng số này cho planner ngoài. Vì thế `learnValue=true` không chứng minh MA học giá trị xuyên ngày. Điều tương tự cần lưu ý với `terminal`. Dự báo tải thuộc đối tượng ngoài có lịch sử riêng.

## 2.6 Rollout trong Anchor và cách giữ nhiều lịch

Trong [baseline](../../src/planner.cpp#L795), tối đa sáu phương án bằng TC1 với lịch đầu được so dưới ba kịch bản. Sau khi chuẩn hóa theo phân bổ, gọi $m_0,m_1,m_2$ là TC2 trung bình. Khóa ưu tiên theo thứ tự là TC1 thấp nhất, tổng TC1, $0.7\bar m+0.3\min m_i$, rồi TC3 tổng chuẩn hóa theo trọng lượng. Race ngoài dùng quy tắc khác.

[AnchorBank::offer](../../src/anchors.hpp) diễn ra trước khi gộp theo lệnh đầu. Từ chối chuỗi thiếu ngày hay trùng từng lệnh. Giữ tối đa 20 lịch, tối đa hai lịch chung ngày đầu, xếp theo bộ ba điểm cuối. `pick` đưa lịch thắng rollout vào trước, tiếp theo là lịch đứng đầu kho nếu khác, ưu tiên các lệnh đầu chưa có rồi mới điền thêm đuôi khác. Hạn mức $\max(2,\lfloor n/4\rfloor)=5$. Hai lịch có cùng lệnh hôm nay nhưng đuôi khác vẫn có thể dẫn tới hai vùng tìm kiếm khác nhau.

## 2.7 Nhánh cửa sổ hai ngày và giá xăng F3

[windowKey](../../src/window.hpp#L48) dùng x là TC2 tăng của cửa sổ, y là TC3 tăng, a là TC2 tăng ngày đầu. Nếu chạm cuối trận hoặc profile 2, khóa là $(|U|,x,y)$. Profile 1 dùng $(a,x,y)$. Profile 3 dùng $(v,x,a)$ với v bằng y nếu x đạt sàn, ngược lại bằng x trừ sàn. Profile 0 và 4 có bảng giá dùng $(x+P,y,a)$. Mặc định dùng $(x,y,a)$. Trong `windowProposal`, điểm một ngày là $x+y/(1+n_p|J|)$ cộng giá xăng nếu có, cộng $(1+|J|)u$ khi bật ưu tiên nhãn mới.

[solveWindow](../../src/window_local.inc#L260) có điểm chọn phép sửa $pay/(1+use)+\sqrt{\log(2+t)/(1+use)}+0.1U$. Nhiệt đầu lấy trung vị tối đa 63 độ giảm đầu chia $-\log(0.25)$ để bước xấu cỡ trung vị được nhận khoảng 25% ở đầu chu kỳ. Làm nguội theo $0.01^u$, chỉ cho giảm khi tiến độ dưới 95%.

Trong [probeMorning](../../src/fuel_probe.inc), tạo cặp xăng thấp và cao cách $w=\max(1,\lfloor F/4\rfloor)$. Dùng cùng seed tìm hai kế hoạch rồi kiểm chéo mỗi kế hoạch ở cả hai mức. Lấy tốt nhất khả thi mỗi mức. Bỏ cặp nếu TC1 khác nhau. Ghi chênh TC2 và chênh xăng. [FuelBook](../../src/price.hpp) mode 3 tính giá co về trung bình đội

$$p_0=\frac{\sum\Delta C_2+0.007w}{\sum\Delta f+w},\quad p_i=\frac{\sum_i\Delta C_2+p_0w}{\sum_i\Delta f+w},\quad P=-\sum_i p_i[\lfloor2F/3\rfloor-f_i]_+.$$

Giá chỉ sống trong một lần lập kế hoạch. Trên 48 buổi sáng còn tương lai trong mẫu chính, `expanded=0` ở beam ngoài. Ngày cuối giá tương lai không còn. Cờ `fuel_mode=3` không đủ để kết luận F3 đã điều khiển Chain. Ảnh hưởng xăng còn qua khả thi, R, $\Phi$ và những lượt ghé bị mất trong mô phỏng.

[Tiếp theo · Chain](03-chain.md)
