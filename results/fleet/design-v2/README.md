# Fleet Search V2 · Thiết kế trước thực nghiệm

26/12/2026 · Phạm vi Hexa Udon Procon 37 Nhật. Đây là đề xuất nghiên cứu. Binary MA và benchmark Fleet đang chạy giữ nguyên. [Kế hoạch Fleet gốc](../PLAN.md) · [Phụ lục tính cận](bounds.md) · [Mốc kết quả](snapshot.md).

## Điều cần tối ưu

Dự đoán thứ hạng đội hình sau khi MA dùng đủ 60 giây mỗi ngày. Giữ mọi lựa chọn đúng một xe tiếp tế cho đến khi đã chạy chain toàn trận ít nhất một lượt. Xét phương án 0 xe dựa trên cận và chất lượng thực. Duyệt rẻ mọi cặp nhưng chỉ đưa 1–3 cặp triển vọng vào tối ưu sâu. Chưa ưu tiên 3 xe tiếp tế trở lên. Đây là lựa chọn phân bổ tài nguyên, không phải giới hạn của BTC. Không gán sẵn vị trí xe theo tên map.

## Căn cứ luật và dữ liệu

Nguồn trong thư mục [nguon_hexudon](../../../../nguon_hexudon/). [Thể lệ tr. 8–12](../../../../nguon_hexudon/JP_the_le.pdf), [Q9–20](../../../../nguon_hexudon/JP_Q01-21.pdf), [Q30–31, Q44–45, Q60](../../../../nguon_hexudon/JP_Q22-61.pdf), [đính chính Q62](../../../../nguon_hexudon/JP_Q62.pdf), [thông báo bản đồ](../../../../nguon_hexudon/JP_thong_bao_map.pdf). Đối chiếu [15 JSON](../../../../hexjp/maps/) và [simulator](../../../../hexjp/hexjp/rules.py).

* W, H từ 8 đến 32. N từ 3 đến 8 xe, 4–10 ngày. Số quán từ N đến max(W,H), mỗi ô tối đa một quán. Nhãn từ 1 đến số quán, tồn mỗi quán 1–N, riêng mỗi đội và hồi đầy từng ngày. Một xe tuần tra nhận tối đa một suất ở mỗi quán trong ngày. Xe tiếp tế không lấy suất. Xe xuất phát ở ô đồng bằng không có quán. Vai trò cố định suốt trận.
* W+H ≤ S_d ≤ 4(W+H), bao gồm cả cận trên. Cả đội dùng cùng S_d. Biết trước toàn bộ lịch, không cần giả định tăng dần. S₁ ≤ F ≤ 3S₁, F nguyên dương, tỷ lệ có thể lẻ. Q62 xác nhận S₁ = 50 cho F từ 50 đến 150, đính chính ví dụ JSON. Tuần tra đầy bình đầu trận, giữ xăng qua đêm. Xe tiếp tế không tiêu nhiên liệu, nguồn cung không giới hạn. Khi gặp đúng pha, xe tuần tra đầy bình. Không dùng xăng vừa nhận ở đích để trả cho chặng đến đó. Xem [phụ lục Q6](../../../../nguon_hexudon/JP_Q06_phu_luc.pdf).
* Chi phí theo ô rời đi. Đồng bằng 2 bước và 1 xăng, núi 3 và 2, đường 1/2/4 và 2, ao cấm, chờ không tốn xăng. Fuel/step khi di chuyển từ 0,5 đến 2. Không có tỷ lệ địa hình cố định. Đường thông ngày 1, ngày 2 tính ngày 1, sau đó cộng lượt ở ô đường hai ngày trước trên mọi xe rồi chia số đội. Mức đường cố định trong ngày. Busy 1–5, jammed 2–10, số nguyên dương. Không biết trước quỹ đạo đối phương khi chọn loại.
* So theo TC1 số nhãn cả trận, TC2 tổng nhãn mỗi ngày, TC3 tổng suất, rồi tổng thời gian trả lời hợp lệ cuối mỗi ngày. Đừng đánh đổi TC1 khi lọc theo TC2. Khi gặp hòa cả ba, tách kết quả benchmark theo ba tiêu chí khỏi phân xử thời gian chính thức.

| Vòng | N | Quán | Nhãn theo BTC | Bước/ngày hợp lệ | Chọn xe | Mỗi ngày |
|---|---:|---:|---:|---:|---:|---:|
| 16×16 vòng đầu và hồi sinh | 4 | 16 | 10–14 | 32–128 | 60s | 60s |
| 24×24 bán kết | 5 | 24 | 14–20 | 48–192 | 90s | 60s |
| 32×32 chung kết | 7 | 32 | 20–28 | 64–256 | 120s | 60s |

| Map đã đọc | Số map | Nhãn | S_d | F | F/S₁ | F/ΣS |
|---|---:|---:|---|---:|---:|---:|
| Practice và Round | 7 | 10 | 32,36,40,40,48 | 40 | 1,250 | 20,41% |
| Revival | 3 | 12 | 32,36,40,40,48 | 40 | 1,250 | 20,41% |
| Semi | 4 | 18 | 48,56,68,68,56,72 | 80 | 1,667 | 21,74% |
| Final | 1 | 25 | 64,72,80,80,72,64,96 | 100 | 1,5625 | 18,94% |

Cả 15 map đều có S₁ = W+H và ngưỡng 1/2. Không suy rộng ra đề mới. ρ = F/ΣS mô tả mức xăng ban đầu trên tổng thời gian mỗi xe. Cùng F/S₁ nhưng số ngày và lịch khác có thể cần tiếp tế khác hẳn. Cận đủ F ≥ 2ΣS để không bao giờ cần nạp trên mọi đường không xảy ra theo luật, vì ρ ≤ 3×4/(4+3) = 12/7 < 2. Một lịch cụ thể vẫn có thể không cần nạp nhờ ít di chuyển, chờ tại quán hoặc tận dụng ô ngủ. Không dùng ρ làm ngưỡng loại cứng.

## Chẩn đoán bộ chọn cũ

Planner::select (`../../multi-anchor/src/planner.cpp`) xét 1+N+N(N−1)/2 đội hình, Final đi từ 29 → 15 → 8 → 4 → 2 → 1. Nhánh mặc định tìm từng ngày bằng search cục bộ, chuyển ngày với tải đối phương bằng 0. So trung bình (TC2 + 0,01 TC3 + 2 TC1 + potential)/depth. Potential bằng 0 khi kết thúc trận. Hai chế độ sàng lọc paired và rivals ở máy phụ dùng mẫu ghép cặp, chế độ rivals có tải đối thủ. Không đồng nhất chúng với MA mặc định. Các phép đo nhanh thiếu toàn bộ quá trình Multi-Anchor, full-chain SA, Relay và race của MA. Một đội hình khó khai thác cục bộ có thể đảo hạng sau khi phối hợp xuyên ngày.

232 dòng sàng lọc (`../screen.csv`) gồm 8 lượt 120 giây trên 16 luồng, seed 941–944 và hai chế độ. TC2 là mẫu vòng đầu, top 2 là số lượt còn ở vòng cuối. Hạng thi đấu dùng seed khác nên chỉ là tín hiệu.

| Xe tiếp | TC2 vòng đầu TB | Qua vòng đầu | Vào top 2 |
|---|---:|---:|---:|
| 0 | 92,375 | 0/8 | 0/8 |
| 1 | 146 | 5/8 | 0/8 |
| 2 | 148 | 7/8 | 3/8 |
| 3 | 151,625 | 7/8 | 4/8 |
| 4 | 145,625 | 4/8 | 0/8 |
| 5 | 149,375 | 6/8 | 4/8 |
| 6 | 145,375 | 3/8 | 0/8 |
| 7 | 148 | 6/8 | 2/8 |
| 5+6 | 147,25 | 6/8 | 2/8 |

Xe 6 xếp cuối trong bảy phương án một xe, bị loại ngay 5/8 lần. Mốc ALIVU 931–932 cho kết quả ngược. Trên banmkh6 sau 931–934, MA-6 đạt 158 TC2, MA-5 đạt 156,75, MA-3 đạt 156,5 và MA-7 đạt 155,5. Chưa đo sâu 1, 2, 4. Không thể gọi 6 tối ưu toàn cục.

| ALIVU 931–932 | TC2 trung bình theo ngày | TB trận | Tick chờ dưới xăng rời ô trước ngày cuối |
|---|---|---:|---:|
| 3 | 25 / 23 / 20 / 21 / 21 / 21,5 / 25 | 156,5 | 94,5 |
| 5 | 24 / 23,5 / 21 / 23 / 19,5 / 22 / 25 | 158 | 38,5 |
| 6 | 25 / 22,5 / 22 / 23 / 21 / 22,5 / 24 | 160 | 27,5 |
| 7 | 24 / 23 / 22 / 20,5 / 22 / 21,5 / 24,5 | 157,5 | 34,5 |
| 5+6 | 22 / 22 / 20,5 / 21 / 20,5 / 19,5 / 24,5 | 150 | 6,5 |

6 hơn 5 chủ yếu ngày 3–6. Chờ có thể là chủ động. Cặp 5+6 chờ ít nhất nhưng mất năng lực phục vụ. Xăng có giá trị khi giúp lấy thêm nhiệm vụ. Cần đo nhãn độc quyền mà xe bị đổi vai trò bỏ lại, xe thay thế khả thi, độ vòng tới cuộc hẹn và vị trí ngủ, số lần thực nạp, lượng nạp hữu dụng, tắc đường và ảnh hưởng ngày sau. Vị trí trung tâm hình học không đủ để xác định xe tiếp tế tốt.

## Thiết kế tìm kiếm đề xuất

Mất xe tuần tra thứ hai khiến số xe phục vụ giảm 33,3%, 25%, 16,7% trên ba cỡ map. Để giữ cùng sản lượng, năng suất trung bình của mỗi xe còn lại cần tăng 50%, 33,3%, 20%. Đây là so sánh về năng lực, chưa tính nhãn trùng, thời gian chờ và cơ hội mới do tiếp tế. Xét giá trị hỗ trợ trừ chi phí cơ hội cộng phối hợp như khung phân tích, không biến thành tổng trọng số gán theo tên map.

| Cỡ | Số ứng viên cũ | 0 xe | Một xe | Cặp vào sâu | Tổng | Giảm | Tỷ số ngân sách chia đều |
|---|---:|---:|---:|---:|---:|---:|---:|
| 16 | 11 | 1 | 4 | 1 | 6 | 45,5% | 1,83 |
| 24 | 16 | 1 | 5 | 2 | 8 | 50% | 2,00 |
| 32 | 29 | 1 | 7 | 3 | 11 | 62,1% | 2,64 |

Với Final nếu hạ ưu tiên 0 xe, còn 10 ứng viên cho 20 worker. Các tỷ số trên chỉ là lý thuyết. Số cặp 1/2/3 là cấu hình thử, có thể chọn ít hơn khi trùng. Lấy thời hạn thực từ API và chỉ dùng phần còn lại sau dự phòng, tránh trừ hai lần nếu client đã đặt hạn sớm.

| Pha | 60s | 90s | 120s | Công việc |
|---|---:|---:|---:|---|
| F0 | 1 | 2 | 3 | Đồ thị xăng, thời gian, khả năng thay thế, cận, khu vực tách biệt và ρ |
| F1 | 12 | 18 | 24 | Lịch cả trận cho mọi đội hình một xe, thêm 0 nếu cạnh tranh. Ghi nhu cầu nạp |
| F2 | 20 | 30 | 40 | Full-chain SA và Relay, 1–3 cặp được cấp thời gian khởi tạo. Không loại đội hình một xe trước lượt chain đầu |
| F3 | 17 | 25 | 33 | 3–5 ứng viên, Mini Multi-Anchor, kho Elite, nhiều nhiệt độ, traffic |
| F4 | 8 | 13 | 18 | 2–3 ứng viên, race mẫu ghép cặp, so TC1 rồi TC2 rồi TC3 và kiểm ổn định |
| Dự phòng | 2 | 2 | 2 | Kiểm hợp lệ và gửi đúng hạn |

* F1 phân phối 2–3 worker cho mỗi vị trí ở Final, xoay worker dư và ghép các lần thử có ngân sách ngang nhau. Dùng cùng seed, profile, giả định số đội và chính sách đối thủ trong từng cặp. Cho traffic diễn biến theo lệnh thực của mỗi ứng viên. Chạy lần lượt trên cùng máy khi đánh giá sức mạnh.
* Mỗi FleetCandidate lưu kind, archive các EliteChain, lịch sử trial, thời gian, tốc độ tiến bộ và kỷ lục TC1/2/3. Tái sử dụng lịch ở vòng sau. Dùng cả kỷ lục, phân bố kết quả, tiến bộ theo thời gian, độ bất định và cơ hội vượt người dẫn đầu để quyết định cấp thêm tài nguyên. Tốc độ tăng cao có thể do xuất phát thấp. Đối chứng với chia đều trước khi tự động điều chỉnh. Kiểm tra giao thức và vòng đời tiến trình trước khi dùng lại lịch cho ngày 1.
* Chuyển cấu trúc giữa đội hình bằng hoán đổi nhiệm vụ. Ví dụ đổi xe tiếp 5 sang 6 thì cho 5 thử tiếp quản tuyến tuần tra cũ của 6, cho 6 thử lịch tiếp của 5. Giữ các tuyến khác làm gợi ý, giải mã lại từ vị trí thật, sửa hẹn, kiểm xăng và traffic đến cuối trận rồi SA. Giữ worker khởi tạo độc lập để tránh cùng mắc một cực trị.
* FuelDemand gồm xe, ngày, thời điểm sớm nhất và muộn nhất, vị trí, xăng cần và hậu quả nếu lỡ. Đổi về cùng đồng hồ toàn trận. Với hai cuộc hẹn cố định A, B, nếu cả eA + dist(A,B) > lB và eB + dist(B,A) > lA thì một xe không kịp cả hai. Dùng khoảng cách thời gian lạc quan khi muốn chứng minh xung đột. Nếu đổi vị trí hoặc cho phép sửa tuyến, phải tính lại. Xây đồ thị xung đột. Một xe tiếp tế có thể nạp nhiều xe, không bị giới hạn xăng. Cặp có ích khi các vùng xa nhau, ao ngăn cách, các hẹn xung đột hoặc xe phải chờ và đi vòng lớn.
* Duyệt rẻ mọi cặp. Ưu tiên lần lượt giải quyết nhiều xung đột nhất, giảm vòng và chờ nhất, ít mất nhãn khó thay thế nhất. Khử trùng, thử ít nhất một cặp khi chưa có bằng chứng. Không mặc định 5+6 cho map mới. Đo riêng tổn thất do giới hạn số cặp.

## Kiểm chứng và thứ tự triển khai

1. So bộ chọn cũ với full-chain SA, sau đó thêm bảo vệ mọi ứng viên một xe. Kiểm tra số worker và thời gian thực của từng ứng viên, lượt bị cắt, số mẫu đủ, thời gian gửi, tính hợp lệ BTC.
2. Thêm kế thừa lịch giữa các vòng và transfer giữa đội hình, kiểm tra giải mã từ vị trí thật. Sau đó kiểm kịch bản ghép cặp, cấp thời gian theo bất định, cuối cùng học đặc trưng liên map. Thay từng yếu tố để phân biệt nguyên nhân.
3. Đo tỷ lệ giữ được đội hình tốt qua từng vòng, top 1, top 2, tương quan thứ hạng và regret TC2 = điểm cao nhất trong tập đối chứng cùng TC1 trừ điểm đội được chọn. Báo riêng mất TC1 và TC3 khi hòa TC2, kết quả thắng HZ, biên và dao động giữa lần lặp. Chỉ gọi là regret trên tập đã đo. Seed chọn và seed kiểm tra phải tách. Hai máy khác số đội, phần cứng và đối thủ nên báo cáo riêng.
4. Giữ 15 map gốc làm mốc. Kiểm thử bổ sung với Final S₁=64 và F thuộc 64,80,96,128,160,192. Lịch ngắn đều [64,64,64,64,64], tăng [64,80,96,112,128], giảm [128,112,96,80,64], biến động [64,192,80,160,96], dài [64,72,80,80,96,96,112,128,128,160]. Luôn sinh lại F trong khoảng hợp lệ theo S₁. Thử 2/4/8/10 đội, ngưỡng traffic, mật độ đường và chia cắt địa hình khác nhau, giữ liên thông và ràng buộc quán. Đo nhanh tìm đảo hạng, xác nhận bằng thời gian chuẩn. Tách map biến đổi khỏi kết quả đề BTC.
5. Thử biên 4/10 ngày, S_d = W+H và 4(W+H), F = S₁ và 3S₁, các tỷ lệ lẻ, nhiều quán cùng nhãn, chờ tại quán qua đêm, hòa TC2, gặp xe tiếp cuối ngày. Đối chiếu cận với vét cạn trên map nhỏ trước khi dùng để loại ứng viên thật.

Chưa có kết luận vị trí tối ưu cho mọi bản đồ. Chưa tích hợp thay đổi vào solver. Số liệu mới hơn xem [bản chụp](snapshot.md).



Các đường dẫn tương đối ở dạng mã trong bản ghi lịch sử tham chiếu workspace nghiên cứu gốc.
