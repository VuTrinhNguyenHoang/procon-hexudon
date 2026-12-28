[D1](README.md) / 4 · Quyết định trong 60 giây

# Traffic, rollout và lựa chọn lệnh đầu

## 4.1 Sáng hôm sau ta biết gì?

[Planner::plan](../../src/planner.cpp#L364) đọc vị trí, loại xe, xăng và trạng thái đường. Nếu thiếu điểm quá khứ, lấy từ lịch sử. Khi máy chủ yêu cầu lại cùng ngày, phục hồi trạng thái trước dự báo và xóa lịch mang sang. Nếu lệnh bị từ chối và ngày tăng đúng một, mô phỏng ngày chờ toàn bộ để sửa lịch sử. Không được giả định lệnh dự định đã chạy.

Gọi $Q(x)=\mathbf1[x\ge Pb]+\mathbf1[x\ge Ph]$. Giả sử bận khi tổng tải từ 2 đến 3. Quan sát bận chỉ cho biết một **khoảng**. Không thể kết luận chính xác xe nào đã đi qua. [Forecast::update](../../src/forecast.cpp#L10) lấy tổng ước lượng gồm tải cũ, tải thật của ta hôm qua và dự báo đối thủ hôm qua. Chiếu tổng về khoảng phù hợp cấp đường, trừ hai phần đã biết hoặc ước lượng, chặn dưới bằng 0. Từ đó dựng `s.prev`. Đây là hiệu chỉnh ước lượng, không thể giải duy nhất bài toán ngược.

## 4.2 Hai lớp dự báo

**Lớp rẻ.** Tạo ba vector tải trên đường.

1. Từ vị trí xe đối thủ, mô phỏng các hành trình ngắn tới quán, có xét nhiên liệu và độ phủ của đội.
2. Giữ tải đối phương đã suy ra hôm trước. Sáng đầu dùng mô hình 1 của danh sách này.
3. Dùng $\mathrm{round}(0.4M_0+0.3\sigma(P-1))$ theo từng ô, với $M_0$ là vector đầu.

Độ lỗi $L_k$ là trung bình có trọng số của sai lệch tuyệt đối về **cấp** đường, hệ số 3 ở ô ta dùng hoặc đang bận/tắc, còn lại 1. Cập nhật $a_k\gets\max(0.025,a_k^{0.8}e^{-4L_k})$, chuẩn hóa và lấy trung bình tải làm tròn. Ba hệ số khởi đầu bằng nhau.

**Lớp giải thay đối thủ.** Khi còn ngày mai, có đối thủ và còn hơn 0.4 giây, [rivalSamples](../../src/forecast.cpp#L139) dựng trạng thái từng đội từ `others`. Không truy cập lệnh kín hay lịch sử nhãn ẩn. Dùng `search` một ngày với chung đường sá. Các kiểu thử là mặc định, tăng serving lên 0.09, nhân fuelScale với 1.9 và khởi tạo theo cụm. Seed cơ sở là `12345+1000*root.day`, độc lập bộ sinh ngẫu nhiên của MA.

Ngân sách là tối đa 250 ms hoặc khoảng 5% giờ còn lại nếu ngắn hơn. 20 worker gặp một đối thủ có mục tiêu 20 mẫu. Với m đối thủ, nếu $\lfloor n/m\rfloor\ge4$, làm tròn xuống bội số 4. Nếu ít hơn nhưng vẫn đủ một worker mỗi đội, dùng 4 mẫu qua nhiều lượt. Mỗi mẫu cộng tải m đội, thiếu bất kỳ đội nào thì loại mẫu đó. Nhánh ensemble 64 tổ hợp đòi hỏi `multi`, cờ này không bật trong MA. Số đội vẫn ảnh hưởng cả tải lẫn ngưỡng.

[blend](../../src/forecast.cpp#L222) tạo sáu vector $R_k$ gồm trung vị chung, dự báo rẻ và bốn trung vị theo kiểu. Trọng số ban đầu $(0.5,0.1,0.1,0.1,0.1,0.1)$. Lỗi dựa trên

$$L_k=\frac{\sum_c u_c|Q(older_c+own_c+R_{kc})-\sigma_c|}{\max(1,\sum_c u_c)},\qquad u_c=1+2\min(4,own_c).$$

Cập nhật $t_k\gets\max(0.005,t_ke^{-6L_k})$, chuẩn hóa, rồi dự báo

$$\widehat L_{\rm opp}(c)=\mathrm{round}\left(0.45R_{0c}+0.55\sum_k t_kR_{kc}\right).$$

Như vậy lúc đầu trung vị chung có hệ số thực 0.725. Mẫu không đủ theo số dự kiến thì quay về nhánh trung vị của các mẫu sẵn có. Các hệ số học dựa trên sai số quan sát, không có dữ liệu huấn luyện cho thấy chúng tối ưu xác suất thắng.

## 4.3 Kịch bản tương lai

[Forecast::predict](../../src/forecast.cpp#L114) nhân dự báo với $H_d/H_{d_0}$ rồi làm tròn. Khi không có low/high riêng của ensemble, với v là dự báo trung tâm và $M_0,M_1$ là hai vector rẻ đầu tiên, tải trước khi nhân hệ số ngày là

| ID | Tải | Vai trò |
|---|---|---|
| 0 | v | Trung tâm, dùng để xếp và sửa lịch chính |
| 1 | $\max(1.4v,M_0,M_1)$ | Thử tải cao |
| 2 | $\min(0.6v,M_0,M_1)$ | Thử tải thấp |
| 3 trở lên | Tối đa bốn trung vị theo kiểu, bỏ trùng và bỏ bản giống trung tâm | Đa dạng giả định hành vi |

Không chạy lại toàn bộ MA của từng đối thủ tại từng nút. Hình dạng tải tương lai của đối thủ chủ yếu là mẫu sáng hiện tại được đổi tỷ lệ. Tải của chính ta được mô phỏng lại theo từng lịch. Hai lịch có thể tạo traffic khác nhau ngay cả khi dùng chung mẫu đối thủ. Mô hình này không biết chính xác đối thủ sẽ đổi chiến thuật ra sao sau ngày hôm nay.

## 4.4 Một lịch được đánh giá nhiều lần

[carried](../../src/window_plan.inc#L197) lấy phần đuôi hôm qua. Kiểm từng ngày theo sáng vừa dựng. Nếu lệnh không còn đúng, dùng `rebuild` từ trạng thái nguồn sang trạng thái mới. Bỏ chuỗi nếu sửa không thành. Sau khi đủ ngày, đưa vào kho làm cha. Dòng `wcarry kept` đếm ngày giữ nguyên lệnh khi thử trực tiếp. Không đếm số quán còn được bảo toàn sau sửa.

[shortlist](../../src/window_plan.inc#L676) lấy tối đa bốn lịch đầu cùng số nhãn toàn trận với lịch dẫn đầu. Các lịch đã được gộp theo lệnh ngày đầu. [chainTail](../../src/window_plan.inc#L488) trả giá trị của lệnh a dưới mẫu q.

```text
phát lại lịch gốc dưới q, sửa những lệnh sai thời lượng hay xăng
nếu không sửa được, trả mẫu thiếu
giữ trạng thái ngay sau ngày đầu, khóa lệnh a
cho Chain cải thiện chỉ các ngày còn lại, nhiệt đầu tối đa 0.3
nếu không hơn bộ ba của lịch vừa sửa, giữ lịch vừa sửa
trả trạng thái cuối và lịch hoàn chỉnh
```

Cơ chế này gần với đánh giá một quyết định có quyền sửa sai trong tương lai. Nó vẫn phụ thuộc đuôi khởi tạo và thời gian tối ưu. `chainOptions` không bật lại relay cho các lượt kiểm đuôi ở đây, khác với một nửa worker của vòng Chain chính.

### So theo khối ghép cặp

[race](../../src/window_plan.inc#L524) tạo $J=\max(n,3k)$ job cho k ứng viên. Mỗi nhóm k job có cùng ID kịch bản và cùng seed `salt+10007*group`. Chỉ lấy nhóm đủ k kết quả. Ba nhóm đầu là 0, 1, 2. Nhóm sau xoay qua các mô hình khác theo pha, nếu thiếu mô hình thì dùng 0. Thiếu một trong ba nhóm bắt buộc thì giữ ứng viên đầu.

[meanOrder](../../src/window_plan.inc#L115) gọi T là TC1 của đầu bảng trung tâm, $\mathcal B$ là các nhóm đủ và $M=\{b:q_b=0\ \text{hoặc}\ q_b\ge3\}$. So từ điển giảm dần

$$K_i=\left(\sum_{b\in\mathcal B}\mathbf1[C_{1ib}\ge T],\sum_{b\in M} C_{2ib},\sum_{b\in M} C_{3ib}\right).$$

Hai kịch bản cao/thấp tham gia **đếm lần đạt TC1**, không cộng vào TC2 hay TC3. Mỗi ứng viên có cùng số mẫu M nên so tổng tương đương so trung bình. Mô hình lặp lại được tính lặp lại. Hòa toàn bộ giữ thứ tự vào. Nếu bản thử trung tâm tốt hơn lịch đang giữ, có thể thay đuôi trong kho.

Vòng 1 với 4 ứng viên và 20 worker có 5 nhóm đủ. Vòng 2 so người thắng vòng 1 với đầu bảng trung tâm, hoặc á quân trung tâm nếu đầu bảng thắng vòng 1. Hai ứng viên cho 10 nhóm. Đối thủ vòng 2 không nhất thiết là người đứng nhì theo khóa vòng 1.

## 4.5 Tính tay quyết định seed 906 ngày đầu

[Dòng log nguồn](traces/906.txt) và [replay](../../results/multi-anchor/906.json). Rollout **bên trong Anchor** đánh giá ứng viên 0 có lịch trung tâm 154, điểm robust2 khoảng 138.145. Ứng viên 1 có lịch 151 nhưng robust2 khoảng 144.507 và thắng lượt đó. Kho vẫn giữ lịch 154. Chain bắt đầu với 5 cha, dẫn đầu 154, sau vòng đầu 156 và kết thúc 158. Tổng 72.453.520 lần thử. ID sau Chain thuộc mảng khác ID của Anchor.

Race ngoài chọn ID 2 ở vòng 1. Đây là toàn bộ TC2 của vòng 2, với TC1 đều đạt 25.

| Khối | Mô hình | ID 2 | ID 0 | Cộng TC2? |
|---:|---:|---:|---:|---|
| 1 | 0 | 157 | 158 | Có |
| 2 | 1 | 147 | 148 | Không |
| 3 | 2 | 158 | 157 | Không |
| 4 | 5 | 153 | 153 | Có |
| 5 | 6 | 156 | 153 | Có |
| 6 | 3 | 155 | 146 | Có |
| 7 | 4 | 153 | 149 | Có |
| 8 | 5 | 152 | 153 | Có |
| 9 | 6 | 156 | 154 | Có |
| 10 | 3 | 156 | 148 | Có |

Khóa ID 2 là (10, 1238, 1296), ID 0 là (10, 1214, 1260). Trung bình so sánh 154.75 và 151.75. Hai khối của mô hình 3 đóng góp 17 trên 24 điểm chênh. Đây là quyết định nhạy với mẫu giả lập. Điểm TC2 thật ngày 1 là 24, cuối trận 161. Sáng ngày 2, lịch mang sang sau sửa chỉ dự phóng 99, Chain và Race tìm lại được lịch 159. Một dự báo giảm mạnh chưa đồng nghĩa với mất điểm trận thật.

## 4.6 Thời gian thực

[main.cpp](../../src/main.cpp#L155) đặt hạn bằng $ms-\min(450,\lfloor ms/8\rfloor)$ mili giây. Với runner cục bộ gửi 60.000 ms, hạn ban đầu là 59.55 giây. Client HTTP còn trừ khoảng gửi riêng. [planWindow](../../src/window_plan.inc#L685) gọi Anchor khi còn nhiều ngày và hơn 1.5 giây. Dành 30% **thời gian còn lại** cho Anchor. Sau đó đặt lại start, giảm deadline thêm $0.55/59$ lần khoảng đã dùng kể từ start cũ. Gọi B là ngân sách sau điều chỉnh. Mốc `at(t)` bằng $start+B\,t/59.55$.

| Giai đoạn, còn ngày mai | Mốc cục bộ | Ví dụ khi B ≈ 41.3 giây |
|---|---|---:|
| Hai vòng Chain nếu đã có lịch | 0 → 48 | 33.29 s |
| Race 1 | 48 → 54 | 4.16 s |
| Race 2 nếu có ứng viên khác | 54 → 59 | 3.47 s |
| Khoảng còn lại trước hạn nội bộ | 59 → 59.55 | 0.38 s |

Khoảng 0.25 giây dò đối thủ và 17.8 giây Anchor nằm **trước** bảng. `window day elapsed` dùng start mới, do đó log 40.96 giây của seed 906 ngày 1 không có nghĩa solver bỏ phí 19 giây. Kiểm đồng hồ ngoài bằng `days[].seconds` của replay.

- `chain_share=1` làm phần beam ngoài bằng 0 nếu đã có lịch. Nếu chưa có, cấp ít nhất 15% mốc trước Race để cứu bằng beam.
- Ngày cuối không gọi Anchor hay Race. Mốc cuối 59, beam được ít nhất một nửa, Chain dùng phần sau. Đây là lúc tối ưu suất không còn đánh đổi với ngày kế tiếp.
- Khi còn dưới 0.4 giây, tắt Chain và carryChain tại lần gọi. Nếu kho rỗng dùng backup hợp lệ từ gợi ý hoặc lịch chờ. Chỉ gửi ngày đầu sau `simulate`, giữ các trạng thái dự kiến để sửa lịch sau. Kiểm `sameMorning` nhằm phát hiện lệch khi ghép đuôi.

[Tiếp theo · Thực nghiệm](05-evidence.md)
