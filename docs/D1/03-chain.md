[D1](README.md) / 3 · Tối ưu lịch toàn đội

# Chain · Sửa một quán hôm nay có thể đổi cả tuần

Ngày 3, xe A vừa đủ thời gian đi thẳng đến điểm hẹn. Nếu chèn quán Y trước hẹn, xe đến trễ, không nhận xăng và không thể tiếp tục ngày 4 như dự kiến. Một phép sửa tốt có thể cần đồng thời đổi việc giữa A và B, dời xe tiếp tế và sửa phần đuôi. Đây là lý do MA tìm trên **toàn bộ xe × toàn bộ ngày còn lại**.

## 3.1 Ba cách biểu diễn cùng một nghiệm

| Lớp | Kiểu | Vai trò |
|---|---|---|
| Trận | `vector<Plan>` | Mỗi phần tử là lệnh một ngày cho tất cả xe, dùng để mô phỏng và lưu lịch |
| Tìm kiếm | `Day.routes[i]` là dãy `Stop` | Phép sửa tác động lên mục tiêu, thời gian hẹn và kiểu đường |
| Đã giải mã | `Trip` và `Day` | Vị trí, xăng, quán đã ghé, ô đường đã dùng, tải, giờ, mặt nạ nhãn để tính lại nhanh |

[Stop](../../src/chain.cpp#L31) có ô p, mốc t, mode và link. Với điểm thường, xe cố tới p và có thể chờ đến t. Với điểm liên kết, vị trí phụ thuộc xe tiếp tế được chỉ bởi link tại thời điểm hẹn. Gặp xe tiếp tế khác cũng có thể nạp đầy theo luật. Đặt lịch hẹn không bảo đảm đã nhận xăng.

[load](../../src/chain.cpp#L840) kiểm số ngày, phát lại lệnh gốc với `simulate`, lấy chuỗi vị trí theo tick. `import` giữ các quán, cuộc gặp và đích cuối. Nếu giải mã bản ngắn khác dãy lệnh gốc, `exact` chia đường thành đoạn có thể tái tạo bằng một trong bốn cây, thêm waypoint và mốc chờ khi cần. Cuối cùng chạy `evaluate(true)`. Các kiểm tra bổ sung trong `ORBIT_CHECK_SEARCH` chỉ có khi biên dịch bật macro.

[walk](../../src/chain.cpp#L160) giải mã xe tiếp tế trước, lưu vị trí từng tick. Nếu xe tuần tra thiếu xăng, tìm tick trùng xe tiếp tế. Với bước mất $\tau$ tick, có thể bắt đầu sớm tới `tick_gặp + 1 − τ` vì xăng trừ lúc tới. Nếu không thể thực hiện, dừng phần tuyến đó rồi chờ cho đủ ngày. Điểm dừng dư có thể tồn tại trong biểu diễn tìm kiếm. Lệnh xuất ra vẫn phải hợp lệ. Sau khi nhận một sửa đổi, `accept` cắt bớt phần dư dài, giữ tối đa một điểm dư trên tuyến được cập nhật.

## 3.2 Sổ điểm thật và hàm dẫn hướng

[score](../../src/chain.cpp#L878) cộng phần quá khứ với kết quả các ngày mô phỏng, xếp từ điển $(TC1,TC2,TC3)$. Đây là **điểm đúng dưới kịch bản đã chọn**. Với giao thông tương lai khác, nó vẫn chỉ là dự phóng. Để hướng dẫn SA, [total](../../src/chain.cpp#L369) dùng

$$G_{\rm chain}=20|U_D|+\sum_{d\ge d_0}\left(\sum_{b\in B_d}w_{db}+\beta s_d+0.1\,a_d-0.001\,z_d\right).$$

- $s_d$ là số suất ngày d sau khi giới hạn tồn kho. Các hằng TC2 và TC3 đã chốt trước sáng hiện tại không ảnh hưởng so sánh.
- $a_d=\sum_{i\in patrol,\ e_i=0}(H_d-t_i)/H_d$. Chỉ cộng thời gian dư của xe tuần tra không có điểm dư. Một xe rảnh cả ngày đóng góp 0.1.
- $z_d=\sum_i(2e_i+3m_i+l_i)$. e là điểm không thực hiện, m là bộ đếm `missed` trong nhánh hẹn, l là `idle` ở điểm thường của xe tuần tra khi không thêm quán hoặc không tiêu tốn thêm tick theo điều kiện trong code. Đây là đại lượng phụ, không phải số tick chờ.
- $\beta=0.02$ mặc định. Vòng sau, worker chỉ số lẻ nâng lên 0.2. Ở mức 0.2, thêm 5 suất cải thiện điểm dẫn hướng ngang 1 nhãn có trọng số 1. Lịch lưu kỷ lục vẫn ưu tiên TC2.
- 20 là hệ số mạnh cho hợp nhãn. Không có chứng minh 20 lớn hơn mọi biến thiên TC2 khi sửa cả tuần. Không được dùng G thay cho `score` khi công bố kết quả.

**Tự tăng giá nhãn hay thiếu.** Mỗi 1.024 lượt, kể cả lượt 0, [learn](../../src/chain.cpp#L357) áp dụng

$$w_{db}\gets\min(3,\ 1+0.98(w_{db}-1)+0.03\,\mathbf1[b\notin B_d]).$$

Nếu liên tục thiếu một nhãn bắt đầu từ 1 thì sau m lần cập nhật, $w_m=1+1.5(1-0.98^m)$. Sau 50 lần khoảng 1.954, giới hạn 2.5 với tham số này. Khi liên tục có mặt, phần vượt 1 giảm một nửa sau khoảng 34 lần cập nhật. Đây là trí nhớ về nhãn thiếu của từng ngày bên trong một lần chạy, không phải đạo hàm theo tọa độ xe. Hệ số mặc định `ChainOptions.learn=0` được ghi đè bởi `WindowOptions.chainLearn=0.03` khi gọi [chainOptions](../../src/window_plan.inc#L480).

## 3.3 Xác suất thoát cực trị

Xét một bước mất 1 điểm dẫn hướng. Leo đồi thuần túy luôn bác bỏ. SA ở nhiệt 0.35 nhận với xác suất $\exp(-1/0.35)\approx5.74\%$. Tại 0.05 xác suất chỉ khoảng $2.06\times10^{-9}$. Đó là lý do tái khởi động và phép sửa nhiều xe quan trọng ngay cả khi đã có SA.

Nếu B là số giây của **một lượt worker**, số chu kỳ $K=\mathrm{clip}_{[1,4]}(\lfloor B/1.5\rfloor)$ khi không ép cycles. Với tiến độ p, $e=\lfloor pK\rfloor$, $u=pK-e$,

$$T_h=0.35\,m_i\,0.75^e,\qquad T=T_h(0.05/T_h)^u,\qquad m_i\in(1,0.6,1.6,1)$$

theo `i%4` ở hai vòng chính. Tại biên chu kỳ, khôi phục kỷ lục, thử tạo lại cây đường cho các ngày sau với traffic hiện tại và nhận nếu không làm giảm điểm quá sai số. Đồng hồ kiểm mỗi 16 vòng. Trong Race, nhiệt đầu bị chặn trên ở 0.3.

```text
nạp lịch hợp lệ, lưu best theo bộ ba điểm
lặp đến hạn
    nếu qua chu kỳ, phục hồi best và thử cập nhật cây
    nếu tới nhịp học, cập nhật trọng số và tính lại G
    lấy operator theo bảng khối lượng
    nếu không tạo được thay đổi, hoàn tác và tiếp tục
    U ← ngẫu nhiên trong [0,1)
    floor ← G hiện tại + T log(max(U, 10⁻³⁰⁰))
    G' ← đánh giá gia tăng, có thể dừng sớm trừ operator Relay
    nếu G' ≥ floor
        nhận bước, tính lại G sau khi rút gọn tuyến
        nếu (worker bật relay hoặc ΔG khác 0) và bộ ba tốt hơn, lưu best
    nếu không
        nếu worker bật relay và đã đánh giá đủ và bộ ba tốt hơn, lưu best
        hoàn tác
khôi phục best, giải mã tất cả lệnh, kiểm độc lập trước khi nhập kho
```

Với $T>0$ và đánh giá đầy đủ, điều kiện nhận tương đương $U\le\exp((G'-G)/T)$. Rút U trước cho phép biết ngưỡng cần đạt sớm. Khi nghiệm cũ đã phủ đủ nhãn, nếu ước lượng tạm cộng `margin=1` vẫn dưới floor thì [evaluate](../../src/chain.cpp#L268) có thể dừng. Đây là cắt nhánh heuristic. Phần tương lai có thể bù hơn 1. Không có bảo đảm giữ mọi cải thiện. Relay tắt cắt sớm cho chính phép sửa đó. Cơ chế `rescued` áp dụng cả những operator khác trên worker bật relay.

## 3.4 Mười lăm phép sửa

[alter](../../src/chain.cpp#L623) cùng [bảng base](../../src/chain.cpp#L907). Tổng khối lượng trước khi chuyển Ruin sang Relay là 116.05. Khác với `selectMove` của search một ngày, bảng này không cập nhật theo thưởng.

| Phép | Khối lượng | Thao tác |
|---|---:|---|
| Missing | 24 | Chọn ngày theo số nhãn thiếu, thử bổ sung quán, có thể đẩy một điểm ra |
| Extra | 10 | Chèn quán bổ sung để tăng suất, đôi khi bỏ điểm khác |
| Drop | 4 | Xóa một điểm, mở chỗ cho bước sau |
| Relocate | 10 | Dời điểm trong tuyến hoặc chuyển xe |
| Swap | 6 | Hoán đổi hai vị trí, có thể khác xe |
| Reverse | 3 | Đảo một đoạn |
| Tails | 6 | Trao đổi hai đuôi, xác suất 3/4 đổi luôn các ngày sau |
| Border | 10 | Đưa quán sáng mai về tối nay, dời ngược lại hoặc đi trước một đoạn |
| Mode | 6 | Đổi cách chọn đường |
| Supply | 8 | Thay đổi tuyến xe tiếp tế |
| Meet | 8 | Tạo hoặc sửa cơ hội tiếp tế |
| Ruin | 15 | Phá chuỗi 1–4 điểm ở tối đa hai xe rồi chèn bù, hoặc ép nhãn thiếu với xác suất 1/2 trong nhánh Ruin |
| Tree | 0.05 | Thay cây đường theo tình trạng đường |
| Shift | 6 | Dịch mốc thời gian hoặc vị trí hẹn và sửa các liên kết cùng hẹn |
| Relay | 0 trực tiếp | Worker bật relay chuyển một nửa lần lấy Ruin sang Relay |

Với Extra, Relocate và Swap, xác suất 1/8 ghép thêm Reverse. Lần ghi công vẫn thuộc phép chính. [place](../../src/chain.cpp#L413) ước lượng phí chèn p giữa a và b bằng $d(a,p)+d(p,b)-d(a,b)+\epsilon$ với $\epsilon\in\{1,2,3,4\}$. Cuối tuyến chỉ dùng $d(a,p)+\epsilon$. Đây là sàng lọc nhanh, chưa xử lý lịch hẹn và xăng.

### Ví dụ Relay

[relay.inc](../../src/relay.inc) chọn một cặp ngày–nhãn thiếu. Giả sử cần Y. Chèn một quán Y gần tuyến A. Tìm quán X lân cận mà A từng ghé, bỏ qua hẹn và mốc có giờ. Duyệt xe B khác và **mọi quán cùng nhãn X**, chọn chỗ chèn rẻ trên tuyến còn dưới 24 điểm. Xóa điểm X cũ ở A rồi gắn X vào B. Chỉ đánh giá sau cả lần sửa. Không cần nhận riêng bước trung gian mất X. Nếu B đã quá tải, thay đổi này vẫn có thể thất bại khi giải mã. `Relay` chuyển nhiệm vụ lấy nhãn, không phải truyền nhiên liệu giữa hai xe tuần tra.

## 3.5 Tính gia tăng và hoàn tác

```text
Tìm ngày đầu và cuối bị sửa trực tiếp.
Từ ngày đầu bị sửa, đi về cuối trận
    kiểm lại các ô có tải đổi trong một hoặc hai ngày trước
    lập mặt nạ ô đã đổi cấp traffic
    giải mã xe tiếp tế bị ảnh hưởng trước
    giải mã xe tuần tra nếu đổi tuyến, cây, vị trí, xăng đầu,
        gặp ô đổi tốc độ hoặc quỹ đạo xe tiếp tế thay đổi
    trừ tải cũ, cộng tải mới, lưu mọi thay đổi vào nhật ký hoàn tác
    nếu tập quán thay đổi, đếm lại tồn kho và nhãn
    tính lại slack và waste
    dừng nếu qua vùng sửa và không còn ảnh hưởng cần truyền
```

`touch` có 16 từ 64 bit, đủ cho 1.024 ô đường. `shops` và `brands` là hai mặt nạ khác nhau. `T.shops` giúp loại ghé lặp của cùng xe, `tally` áp giới hạn tồn kho trên **tất cả xe**, sau đó mới gộp theo nhãn. `fresh` giữ chuyến tính lại, `redone` đánh dấu bản nào có hiệu lực. [accept và reject](../../src/chain.cpp#L384) chốt hoặc phục hồi cả routes, cây, tải, cấp traffic và điểm.

Nếu chỉ một tuyến ngày cuối đổi và không đổi xe tiếp tế, số chuyến cần giải mã có thể chỉ là một. Nếu thay tuyến xe tiếp tế ngày đầu làm sai điểm ngủ toàn đội, tác động có thể lan đến mọi xe của mọi ngày. Chi phí giải mã thô tỷ lệ tổng tick phải chạy lại, cộng cập nhật tải, quét mặt nạ, thao tác tuyến và xây cây khi thiếu cache. Không nên gọi toàn bộ phép sửa là $O(1)$.

## 3.6 Hai vòng tìm kiếm song song

[Pool](../../src/pool.hpp) gồm 19 thread nền và thread gọi khi yêu cầu 20. [chains](../../src/window_plan.inc#L599) chia giờ còn lại đều cho các vòng chưa chạy. Mỗi vòng đọc bản sao danh sách cha bất biến.

1. Vòng 0 ưu tiên Anchor, bổ sung lịch khác nếu có, tới tối đa 10 cha ở 20 luồng. Worker i dùng cha `i%k`. Nếu có 5 cha thì mỗi cha có 4 lần thử. Lịch mang sang có thể nâng k lên 6.
2. Sau khi các job kết thúc, kiểm từng kết quả bằng `simulate` và `stepWindow`, so bộ ba với worker. `save` chỉ giữ một đuôi tốt nhất cho mỗi lệnh đầu giống hệt. Vòng 1 lấy tối đa năm cha đứng đầu. Worker lẻ ưu tiên thêm suất.
3. Bật relay theo `(i/2 + round)%2 == 0`, chia nguyên. Hai nhóm đổi vai qua vòng. Cấu hình MA không dùng `MatchElite::pick`. Cuối hai vòng giữ tối đa 48 lịch, trước khi lấy tối đa bốn vào Race.

Một hạn chế nằm ở chính điểm gộp. Hai đuôi khác nhau cho cùng lệnh đầu có thể chịu tải xấu khác nhau. Sau khi gộp, Race chỉ nhìn thấy đuôi có điểm trung tâm tốt hơn. Bản ME thử giữ đa dạng lâu hơn, kết quả ở [chương 5](05-evidence.md).

[Tiếp theo · Traffic và Race](04-race.md)
