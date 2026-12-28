[D1](README.md) / 1 · Mô hình toán

# Một ô đường có hai giá

Xe đang ở đường tắc, xe tiếp tế sẽ đi ngang qua sau hai tick. Lệnh rời đường mất bốn tick. Xe có thể nhận xăng trong lúc di chuyển không? **Có**, nếu còn ở ô nguồn tại tick gặp xe tiếp tế. Câu trả lời này ảnh hưởng cả việc biểu diễn tuyến, đánh giá lịch hẹn và cập nhật traffic.

## 1.1 Dữ liệu và trạng thái

Xét đồ thị $G=(V,E)$ có tối đa sáu hàng xóm mỗi ô. Ô $p=yW+x$ đánh số từ 0. [prepare](../../src/core.cpp#L20) dùng hàng lệch, hướng ngược là $(a+3)\bmod 6$. Hai chiều cùng một cạnh có thể tốn khác nhau vì tính chi phí theo ô **rời đi**. Ao bị loại khỏi tập ô đi được.

| Ký hiệu | Ý nghĩa | [Final Nhật](../../reference/maps/final.json) |
|---|---|---|
| $D,H_d$ | Số ngày và số tick mỗi ngày | 7 ngày, 64, 72, 80, 80, 72, 64, 96 tick |
| $N,F$ | Số xe mỗi đội và dung tích bình | 7 và 100 |
| $J,B$ | Tập quán và tập nhãn | 32 quán, 25 nhãn |
| $b_j,q_j$ | Nhãn và số suất tối đa của quán j mỗi ngày cho đội | Đọc `spots.brand` và `spots.stocks` |
| $P,b,h$ | Số đội, ngưỡng bận, ngưỡng tắc | 2 trong đối chứng, 1 và 2 |
| $W,H$ | Kích thước | 32 × 32 |

Đội hình $z_i\in\{0,1\}$ được giữ suốt trận. Loại 0 là xe tuần tra thu thập suất, loại 1 là xe tiếp tế. Trong thực nghiệm, “xe số 5” là phần tử chỉ số 4 của vector `[0,0,0,0,1,0,0]`.

Đầu ngày d, trạng thái làm việc là

$$S_d=(d,z,p_i,f_i,U_{d-1},C_{2,d-1},C_{3,d-1},\sigma_d,\widehat L_{d-1}).$$

$p_i,f_i$ là vị trí và xăng, U là tập nhãn đã có, C là điểm tích lũy. $\sigma$ là traffic quan sát được. $\widehat L$ là tổng tải ngày trước do solver suy ra. Máy chủ biết tải thật, solver chỉ có ước lượng. `State` trong [core.hpp](../../src/core.hpp) chứa các trường này. `Forecast` giữ thêm lịch sử để hiệu chỉnh. Mọi chương dùng ngày 1–7, chỉ số C++ là 0–6.

## 1.2 Từ lệnh đến tick

Mỗi ngày chọn $A_d=(a_{d,1},\ldots,a_{d,N})$. Mỗi $a_{d,i}$ là một dãy số nguyên. Giá trị 0–5 chỉ hướng. Giá trị $-k$ nghĩa là chờ k tick. Tổng thời lượng từng xe phải **bằng** $H_d$. Lệnh đi xuyên biên, vào ao, vượt ngày hoặc âm xăng đều sai.

| Ô rời đi | Mã | Thời gian $\tau$ | Xăng $c$ của xe tuần tra |
|---|---|---|---|
| Đất thường | 0 | 2 | 1 |
| Đường | 1 | $2^{\sigma}$, tức 1, 2 hoặc 4 | 2 |
| Núi | 2 | 3 | 2 |
| Ao | 3 | Cấm | — |

[Game::cost và duration](../../src/core.hpp#L21) và [simulate](../../src/core.cpp#L180) là hai nơi cần đọc cùng nhau. Chờ không mất xăng. Xe tiếp tế không bị trừ nhiên liệu như xe tuần tra. Đầu ngày mới giữ vị trí và xăng từ hôm trước.

```text
Với từng xe tiếp tế, ghi vị trí theo tick 1..H.
Với từng xe tuần tra, xóa tập quán đã ghé hôm nay.
    Với từng lệnh, lấy thời lượng từ ô nguồn.
        Trong từng tick của lệnh
            Nếu là tick cuối của bước đi
                trừ c(nguồn), báo lỗi nếu âm, chuyển sang đích
            Ghi một đơn vị tải nếu đang trên đường
            Nếu gặp quán chưa ghé, đánh dấu và kiểm tồn kho
            Nếu trùng vị trí xe tiếp tế, nạp đầy
    Kiểm tổng số tick.
```

Ví dụ xe còn 1 xăng tại đường tắc, rời ô trong 4 tick. Tick 1–3 vẫn ở nguồn. Nếu xe tiếp tế xuất hiện tại nguồn ở tick 2, bình lên 100. Tick 4 trả 2, còn 98 trước khi xét tiếp tế ở đích. Nếu chỉ gặp tại đích tick 4 và trước đó còn 1, bước đi đã sai ở phép trừ. Cùng vị trí hình học nhưng khác tick cho hai kết quả trái ngược. Tick 0 tự nó không thu được suất.

## 1.3 Điểm, lợi ích biên và cận

Đặt $v_{ijd}=1$ nếu xe tuần tra i đứng trên quán j ở ít nhất một tick trong ngày d. Nhiều lần quay lại của cùng một xe trong ngày chỉ tính một. Đặt

$$s_{jd}=\min(q_j,\sum_i v_{ijd}),\qquad B_d=\{b_j:s_{jd}>0\},\qquad U_d=U_{d-1}\cup B_d.$$

$$C(A)=\left(|U_D|,\sum_{d=1}^D|B_d|,\sum_{d=1}^D\sum_{j\in J}s_{jd}\right).$$

So sánh bộ ba theo thứ tự từ điển. TC1 có quyền ưu tiên tuyệt đối ở kết quả cuối. Hệ số 65 hay 20 ở các chương sau chỉ định hướng tìm kiếm. Các chỉ tiêu đếm những việc khác nhau.

| Biến đổi khi còn suất | ΔTC1 | ΔTC2 | ΔTC3 |
|---|---:|---:|---:|
| Thêm nhãn chưa có ở bất kỳ ngày nào | 1 | 1 | 1 |
| Thêm nhãn hôm nay đã có ở ngày khác | 0 | 1 | 1 |
| Xe khác lấy thêm cùng nhãn trong ngày | 0 | 0 | 1 |
| Cùng xe quay lại cùng quán trong ngày | 0 | 0 | 0 |

Chỉ xét việc thêm một lượt, không mất lượt khác. Ví dụ phản chứng cho chiến lược ép TC1 sớm, lịch A có số nhãn theo ngày 23, 25, 20. Lịch B có 23, 24, 23. Nếu cả hai phủ 25 nhãn khi kết thúc thì B thắng 70–68, dù ngày 2 còn thiếu một nhãn trong hợp. Điều này giải thích tại sao cần nhìn nhiều ngày.

Cận đếm đơn giản là $TC1\le |B|$ và $TC2\le D|B|=175$. Với $n_p$ xe tuần tra, $TC3\le D\sum_j\min(q_j,n_p)$. Đây là cận nới lỏng, chưa trừ thời gian, nhiên liệu và tương tác. Điểm 161 cách trần đếm 14, không chứng minh còn có thể tăng 14. Xem thêm [phân tích cận theo đường đi](../../results/fleet/design-v2/bounds.md) và [rà soát điều kiện áp dụng](../../results/fleet/bound-review.md).

## 1.4 Traffic là phản hồi trễ

Gọi $L_d(c)$ là số tick mọi xe của mọi đội ở ô đường c, gồm cả chờ và các tick trung gian. Đặt $L_0=0$. Mỗi sáng sau ngày d,

$$X=L_{d-1}(c)+L_d(c),\qquad \sigma_{d+1}(c)=\mathbf1[X\ge Pb]+\mathbf1[X\ge Ph].$$

[traffic](../../src/core.cpp#L125) nhân ngưỡng với P. [stepWindow](../../src/window.hpp#L36) cộng tải của ta vào dự báo tải đối phương trước khi cập nhật. Final hai đội bận từ 2, tắc từ 4. Tám đội bận từ 8, tắc từ 16 nếu ngưỡng giữ nguyên. Ngày 1 xuất phát thông thoáng. **Ngay ngày 2 có thể tắc**. Sáng ngày 2 seed 906 có 93 ô bận và 14 ô tắc. Ngày 3 mới là lần đầu sử dụng hai ngày có dữ liệu đầy đủ.

Thay một lệnh ở ngày d có thể đổi traffic ở d+1 và d+2 trực tiếp. Ảnh hưởng kéo dài hơn qua vị trí ngủ, xăng, tuyến mới và tải phát sinh. Đó là lý do khi sửa lịch ngày 2, bộ tính gia tăng đôi khi phải chạy đến ngày 7.

## 1.5 Tối ưu dưới thông tin thiếu

Với kịch bản tải đối phương $\omega$, đặt $S_{d+1}=T(S_d,A_d,\omega_d)$. Một chính sách có thể chọn lại $A_d$ theo thông tin mới. Bài toán lý tưởng là tìm chính sách tốt dưới phân bố hành vi đối thủ chưa biết. ORBIT dùng một xấp xỉ hữu hạn. Nó sinh lịch toàn trận dưới dự báo trung tâm, so sánh một số lệnh đầu dưới nhiều kịch bản rồi gửi một ngày. Nó không tính xác suất thắng chính xác hay cân bằng trò chơi.

[Tiếp theo · Chọn đội và tạo lịch](02-anchor.md)
