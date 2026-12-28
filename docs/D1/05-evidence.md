[D1](README.md) / 5 · Thực nghiệm

# MA thắng nhờ đâu và ta biết đến mức nào?

**Kết luận có bằng chứng mạnh nhất trong bộ dữ liệu này** là MA thi đấu tốt trước Horizon trên Final với đội hình cố định. **Chênh lệch giữa MA và các họ hàng F3ASC, P1, ME nhỏ hơn nhiều.** Việc chọn MA làm mốc lưu trữ có cơ sở thực dụng. Chưa thể coi đó là bằng chứng MA tốt nhất mọi map, mọi số đội.

## 5.1 Thiết kế phép đo

[32 trận gốc](../../results/multi-anchor/report.md) dùng Final, seed 901–908, bốn phiên bản, mỗi phiên bản gặp HZ **riêng**. Cả hai bên dùng cùng seed trong một trận, cùng xe tiếp tế số 5, mỗi bên lần lượt 20 luồng, 60 giây/ngày, 7 ngày. Hai đội nhận quan sát từ cùng buổi sáng trước khi bên nào gửi lệnh. HZ không thấy lệnh của MA khi được tính sau. Lịch gọi đầu đảo giữa các seed.

MA có tám replay đầy đủ trong repo, các bản khác có CSV và báo cáo. Phát lại 8 × 7 × 2 = 112 lượt đội-ngày qua [crosscheck.py](crosscheck.py), C++ và Python khớp vị trí, xăng, tải từng ô, nhãn, suất và traffic ngày sau. Đây là kiểm tính nhất quán. Kiểm bằng BTC là kết quả ghi trong báo cáo lịch sử. Không gửi lệnh mới tới server.

| Bản | Thay đổi trọng tâm | W/D/L trước HZ | TC2 TB | TC3 TB | SD mẫu TC2 |
|---|---|---|---:|---:|---:|
| F3ASC | Mốc Chain | 6/0/2 | 158.000 | 169.250 | 2.673 |
| P1 | Relay và cứu kỷ lục | 5/0/3 | 157.500 | 167.750 | 1.414 |
| MA | Nhiều lịch gốc | 7/0/1 | 158.125 | 170.125 | 1.356 |
| ME | Thêm kho Elite toàn trận | 8/0/0 | 157.750 | 167.750 | 1.282 |

TC1 cuối đều đạt 25. ME thắng HZ nhiều nhất, MA có trung bình TC2 và TC3 cao nhất trong mẫu. Câu hỏi “thắng thường xuyên” và “điểm trung bình cao” có thể cho hai lựa chọn khác nhau. Cùng seed, đối thủ có thể phản ứng khác do đường đông khác và số vòng tìm kiếm theo thời gian thực khác.

Gọi $d_s=C_2^{MA}(s)-C_2^X(s)$. Tính $\bar d=\sum_s d_s/n$, $SE=\sqrt{\sum_s(d_s-\bar d)^2/(n(n-1))}$. [Bảng tính lại](data.md) cho các cặp như sau.

| X | MA − X, TB ± SE | Số cặp MA hơn / bằng / kém theo bộ ba |
|---|---:|---|
| F3ASC | +0.125 ± 1.093 | 3 / 0 / 5 |
| P1 | +0.625 ± 0.653 | 6 / 0 / 2 |
| ME | +0.375 ± 0.706 | 4 / 0 / 4 |

Sai số chuẩn ở đây chỉ mô tả biến động giữa tám seed. Không phải tám map độc lập. Ví dụ với P1, khoảng tham khảo dùng hệ số t khoảng 2.365 là $0.625\pm1.544$, chứa cả giá trị âm. So sánh giữa các mốc thay đồng thời nhiều đường code, nên không thể gán toàn bộ chênh lệch cho một phép sửa.

## 5.2 MA tạo lợi thế vào ngày nào?

MA đạt tổng 1.265 TC2, HZ đối diện đạt 1.232. Tổng chênh 33 tương ứng +4.125 mỗi trận. Bảng dưới dùng **điểm tăng trong ngày**, cột cuối là trung bình chênh lũy kế.

| Ngày | Tick | MA | HZ | Δ ngày | Δ lũy kế |
|---|---:|---:|---:|---:|---:|
| 1 | 64 | 24 | 24.125 | −0.125 | −0.125 |
| 2 | 72 | 23 | 22.5 | +0.5 | +0.375 |
| 3 | 80 | 22 | 21.25 | +0.75 | +1.125 |
| 4 | 80 | 22 | 21.75 | +0.25 | +1.375 |
| 5 | 72 | 21.125 | 20.125 | +1 | +2.375 |
| 6 | 64 | 21 | 20.5 | +0.5 | +2.875 |
| 7 | 96 | 25 | 23.75 | +1.25 | +4.125 |

Ngày 1 hơi kém. Ngày 2 đã dẫn trung bình. Ngày 5 và 7 đóng góp 18 trên 33 điểm chênh. Ngày cuối có 96 tick và không cần bảo toàn xăng cho hôm sau. Hai điều kiện thay đổi cùng lúc, chưa thể tách hiệu ứng. Mẫu này không ủng hộ phát biểu “MA thua cả hai ngày đầu do sợ traffic”. Muốn xác định nguyên nhân phải đối chứng có và không dùng dự báo trên cùng tập trạng thái.

## 5.3 Đọc lại hai trận

### Seed 901 · Thua dù lấy nhiều suất hơn

[Replay](../../results/multi-anchor/901.json) · [Log](traces/901.txt) · [Bảng chi tiết](data.md)

Ngày 1 hai đội cùng 24 và đều thiếu ID 21. Ngày 2 cùng 23, cùng thiếu 2 và 22. Đến hết ngày 3 MA kém 1. **Ngày 4 là điểm gãy**. MA chỉ có 21 nhãn, bỏ 15, 20, 21, 23. HZ có 24, chỉ thiếu 22. Chênh lũy kế xuống −4. Ngày 5 MA gỡ 2, ngày 6 hòa điểm ngày, ngày 7 gỡ 1. Kết thúc MA (25,157,174), HZ (25,158,167).

Một TC2 bổ sung nếu giữ nguyên mọi điểm khác sẽ đưa MA lên 158 và thắng nhờ TC3. Đây là điều kiện số học, chưa tìm được lệnh thay thế đạt điều kiện đó. Cần biết chi phí chèn từng quán, hẹn xăng bị phá và hiệu ứng lên các ngày sau trước khi nói “chỉ cần đi thêm một quán”.

Ngày 3 lịch chọn dự phóng 160. Sang sáng 4, lịch tốt nhất trước Chain chỉ còn 155, sau Chain lên 157. Điều này định vị nơi cần kiểm tra dự báo và độ bền lịch. Không đủ dữ liệu để khẳng định lỗi nằm ở forecast, ở chất lượng sinh nghiệm hay ở lựa chọn cuối.

### Seed 906 · Thắng dù thua ngày đầu

[Replay](../../results/multi-anchor/906.json) · [Log](traces/906.txt) · [Tính tay Race](04-race.md)

Ngày 1 MA thiếu nhãn 21, HZ phủ đủ. Ngày 2 MA chỉ thiếu 22, HZ thiếu 2, 22, 24. MA đảo từ −1 thành +1. Ngày 3 và 4 tăng thêm 3 điểm chênh. Ngày 5 hòa, ngày 6 thêm 1 và ngày 7 cả hai cùng 25. Chung cuộc MA (25,161,166), HZ (25,156,171). Ít hơn 5 suất vẫn thắng do hơn 5 TC2.

### Đặc điểm địa lý từ cả tám trận

Lấy toàn bộ $25\times7\times8=1400$ cặp ngày–nhãn. Mỗi đội có thể lấy tối đa một TC2 trên mỗi cặp. [analyze.py](analyze.py) đọc `spots` để đếm quán có tồn kho dương theo nhãn rồi phát lại lệnh để xác định nhãn thiếu.

| Đội | Cặp bị bỏ | Trong đó chỉ có một quán | Năm nhãn thiếu nhiều nhất |
|---|---:|---:|---|
| MA | 135 | 135 | 22 (31), 21 (21), 20 (18), 2 (13), 24 (12) |
| HZ | 168 | 165 | 22 (37), 2 (29), 21 (16), 24 (13), 15 (10) |

Ba ID 22, 21, 20 chiếm 70/135 lượt thiếu của MA, khoảng 51.9%. Nhãn chỉ có một quán không có vị trí thay thế khi một tuyến quá xa. Điều đó làm chúng thích hợp để minh họa D2. Chưa thể kết luận nên cộng thưởng cố định cho ba ID. Tần suất thiếu cao cũng có thể phản ánh chi phí tiếp cận quá lớn. Bộ [holdout CE](../../results/clusters-holdout/report.md) cũng ghi 129/131 lượt thiếu ở nhãn chỉ có một quán trong tám lịch ORBIT của MA và CE.

## 5.4 Tách sinh nghiệm và chọn nghiệm

Trong log, `wchain total from/to` là điểm trung tâm trước/sau hai vòng chính. `window day projected` là điểm trung tâm của lịch được chọn sau Race. Cả ba đều gồm quá khứ. Ví dụ ngày 3 trung bình từ 156.125 lên 159.5, lịch chọn đạt 159.125. Ngày 6 từ 158 lên 158.125, lịch chọn cũng 158.125. Việc Chain tăng điểm dự phóng không đồng nghĩa với tác động nhân quả trên trận thật.

Trong 48 sáng còn tương lai, số lần ID khác 0 lần lượt là 5, 6, 4, 4, 2, 1, tổng **22/48**. Điều đó chứng minh Race có thay đổi lựa chọn so với đứng đầu kho ở nhiều lượt. Các lịch có thể bằng điểm, và ID 0 vẫn có thể được cải thiện đuôi. Con số này không phải tỷ lệ Race cứu được trận.

Cả 48 bản ghi `wcarry` báo `kept=0`. Điều này nghĩa là ở mỗi lượt phục hồi, không ngày nào dùng lại nguyên vẹn được khi lần lượt kiểm lệnh. Nhiều lệnh chỉ sai thời lượng sau đổi cấp đường. Chưa đo tỷ lệ giữ quán, điểm hẹn hoặc mục tiêu sau `rebuild`. Không thể gọi carry vô dụng từ riêng con số này.

**Thiết kế chẩn đoán nếu nghiên cứu lại.** Đóng băng trạng thái sáng, tập ứng viên A, và bộ kịch bản kiểm tra độc lập. Với mức tham chiếu V tính bằng các rollout dài cùng điều kiện, đặt $a^*=\arg\max_{a\in A}V(a)$ và $\hat a$ là lệnh đã chọn. Đo mất mát chọn bằng $V(a^*)-V(\hat a)$. Mở rộng sang $A'\supset A$ bằng giờ sinh thêm, đo lợi ích sinh bằng $\max_{A'}V-\max_AV$. Chỉ trừ TC2 khi cùng TC1, báo riêng các trường hợp thay đổi TC1 và TC3. Không dùng kịch bản xếp hạng để tự chấm. Đây là đề xuất, chưa phải kết quả thử nghiệm.

## 5.5 Hiệu suất phép sửa

[Tổng hợp operator](data.md) đếm 5.835.979.616 lần thử ở Chain chính, 2.076.578.742 lần nhận, khoảng 35.6%. Có 93 lần lưu kỷ lục dù SA từ chối đi tiếp. Không cộng search trong Anchor hoặc Chain của Race. Số lần thử không phải số nghiệm duy nhất.

- Extra có 6.051 kỷ lục, 12.03 trên một triệu lần thử. Missing có 2.553, 2.12 trên một triệu. Kỷ lục có thể chỉ tăng TC3.
- Mode nhận 92.92% nhưng chỉ 1.01 kỷ lục trên một triệu. Tỷ lệ nhận cao có thể bao gồm hòa điểm. Relay nhận 1.89%, có 369 kỷ lục. Chưa đủ để bỏ hay tăng trọng số phép nào.
- Ngày cuối bình quân 219.43 triệu lần thử, ngày đầu 73.7 triệu. Chân trời ngắn và cấu trúc ngày cuối khác hẳn. Cần đo thời gian CPU từng operator và tách kỷ lục theo TC1/2/3 nếu muốn so hiệu quả.

## 5.6 Đội hình và khả năng khái quát

- [Một xe tiếp tế cố định](../../results/fleet-v2/report.md), seed 931–934. Xe 4 đạt 159 TC2, xe 5 đạt 158.75, xe 7 đạt 158.5, xe 6 đạt 157.75. Riêng xe 6 dao động 154–162. Bốn mẫu không phân định chắc chắn vị trí tốt nhất.
- [Đội 5+6](../../results/fleet/report.md) chỉ đạt 150.5 trên cùng nhóm seed. Đổi thêm xe tiếp tế làm giảm số xe thu thập từ sáu xuống năm. Có thể xăng tốt hơn nhưng không đủ bù số tuyến. Chỉ kết luận cho cấu hình này.
- [Tự chọn trên ALIVU](../../results/fleet-v2/report.md), seed 971–974. MA 159.25, V2 158.75, cả hai thắng HZ 4/4. Chọn 120 giây, mỗi bên 20 luồng. Seed của trình chọn còn tác động trạng thái RNG tìm kiếm sau đó.
- Bốn đội trên banmkh6, 16 luồng, seed 971–978. MA 154.125 và V2 156.75. Ba lần MA chọn hai xe tiếp tế có chênh V2 trừ MA là +5, +10, +8. Năm trận còn lại tổng −2. Không gộp hai máy hay suy rộng mức tăng 2.625 sang trận hai đội.
- [CE trên seed mới](../../results/clusters-holdout/report.md) hơn 0.75 TC2 trung bình nhưng chỉ hơn MA một trong bốn cặp theo bộ ba. Seed 924 mang lại +4. Một ngoại lệ có thể đảo thứ tự trung bình.

Thông điệp khi thuyết trình nên kèm điều kiện đo. “MA thắng 7/8 trên Final, cố định xe 5, 20 luồng, 60 giây mỗi bên mỗi ngày” là phát biểu kiểm chứng được. Không suy ra tỷ lệ thắng đội thật ở trận nhiều đối thủ hay vị trí xếp hạng trên 15 map.

[Tiếp theo · Đọc và kiểm code](06-code.md)
