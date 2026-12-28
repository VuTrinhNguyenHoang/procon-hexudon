# ORBIT — Tối ưu lộ trình đội xe trong HEXUDON

[Báo cáo 26 trang](ORBIT-D4.pdf) · [Mở Visualizer](../visualize/index.html) · [Video minh họa](../visualize/demo.mp4)

## 01. Mở đầu

Một xe lấy thêm một suất hôm nay có thể khiến cả đội mất một nhãn ngày mai. ORBIT đánh giá lựa chọn này như thế nào?

## 02. Nội dung báo cáo

| Trang | Phần |
|---|---|
| 03–07 | Giới thiệu HEXUDON |
| 08–15 | Phương pháp Multi-Anchor |
| 16–19 | Dự báo và chọn lệnh |
| 20–23 | Kết quả thực nghiệm |
| 24–26 | Trình diễn và kết luận |

## 03. Một đội xe chơi HEXUDON như thế nào?

Trên bản đồ Final, mỗi đội có bảy ngày để ghé 32 quán thuộc 25 nhãn khác nhau.

**Sáu xe tuần tra**

Mỗi sáng, đội gửi lệnh di chuyển và chờ cho từng xe. Xe tuần tra ghé quán còn suất để lấy điểm.

**Một xe tiếp tế**

Trong các trận thử, xe số 5 tiếp xăng cho đồng đội. Vị trí và xăng cuối ngày chuyển sang sáng hôm sau.

Bản đồ 32 × 32 ô. Số trên quán chỉ nhãn, màu xanh và đỏ phân biệt hai đội.

> Giới thiệu các xe trên bản đồ trước khi nói tới cách tối ưu.

[Đối chiếu D1](../D1/01-model.md)

## 04. Ba tiêu chí quyết định thứ hạng

Hai đội so TC1 trước, sau đó mới xét TC2 và cuối cùng là TC3 nếu vẫn hòa.

| Một lượt lấy suất | TC1 | TC2 | TC3 |
| --- | --- | --- | --- |
| Nhãn mới trong trận | +1 | +1 | +1 |
| Nhãn mới trong ngày | +0 | +1 | +1 |
| Xe khác lấy trùng nhãn | +0 | +0 | +1 |

**TC1 và TC2**

TC1 đếm số nhãn khác nhau cả trận. TC2 cộng số nhãn khác nhau của từng ngày.

**TC3 đếm tổng suất**

Hai xe có thể cùng lấy suất của một nhãn. Lượt thứ hai trong ngày chỉ tăng TC3.

Ví dụ trên giả sử quán còn suất. Một xe quay lại cùng quán trong ngày không được tính thêm.

> Bắt đầu từ nhãn đội đã có hôm qua nhưng chưa lấy hôm nay.

[Đối chiếu D1](../D1/01-model.md)

## 05. Xe phải cân đối thời gian và nhiên liệu

Mỗi lệnh di chuyển tính chi phí theo ô xe rời đi. Một tick là một nhịp mô phỏng.

| Ô xuất phát | Tick | Xăng |
| --- | --- | --- |
| Đường thoáng | 1 | 2 |
| Đường bận | 2 | 2 |
| Đường tắc | 4 | 2 |
| Đất thường | 2 | 1 |
| Núi | 3 | 2 |

**Cùng lượng xăng**

Rời đường tắc mất bốn lần thời gian so với đường thoáng. Cả hai đều tiêu hao hai đơn vị xăng.

**Đường vòng qua đất**

Rời đất thường tiết kiệm một đơn vị xăng so với rời đường. Xe có thể dành phần xăng đó cho ngày sau.

Mỗi xe tuần tra có bình 100 đơn vị. Xe phải dùng đủ số tick của ngày, kể cả thời gian chờ.

> Hỏi khi nào một đường vòng lại giúp đội có thêm điểm.

[Đối chiếu D1](../D1/01-model.md)

## 06. Tiếp tế phụ thuộc vào thời điểm gặp nhau

Xe vẫn ở ô xuất phát cho tới nhịp cuối của lệnh di chuyển.

**Một cuộc hẹn ở tick 2**

Giả sử xe tuần tra cần bốn tick để rời ô tắc. Xe tiếp tế đến ô đó sau hai tick vẫn có thể cấp xăng.

**Nếu tới sau khi xe rời ô**

Hai tuyến cùng đi qua một ô vẫn có thể lỡ hẹn. ORBIT kiểm tra vị trí của từng xe ở từng tick.

Hình cho thấy tuyến xe số 5 trên Final. Cuộc hẹn bốn tick là ví dụ minh họa luật.

> Theo nét đứt của xe tiếp tế và phân biệt thời gian đến với quãng đường.

[Đối chiếu D1](../D1/01-model.md)

## 07. Tắc đường có thể xuất hiện từ ngày thứ hai

Tải của một ô đường bằng tổng số tick các xe của mọi đội ở ô đó trong hai ngày trước.

**Ngưỡng trên Final**

Với hai đội, ô đường bận từ 2 tick tải và tắc từ 4 tick. Ngưỡng tăng theo số đội tham gia.

**Trận 906, sáng ngày 2**

Chỉ sau ngày đầu tiên, bản đồ đã có 93 ô bận và 14 ô tắc. Màu cam và đỏ cho biết hai mức này.

Một lệnh hôm nay có thể trực tiếp làm đổi chi phí đi đường trong hai ngày tiếp theo.

> Ngày 1 xuất phát thông thoáng. Ngày 2 dùng tải ngày 1 cộng với 0.

[Đối chiếu D1](../D1/01-model.md)

## 08. ORBIT phân bổ 60 giây mỗi sáng ra sao?

Ví dụ khi còn ngày tiếp theo, với 20 luồng và khoảng 41,3 giây sau khi tạo lịch gốc.

| Giai đoạn | Thời gian gần đúng |
| --- | --- |
| Dự báo đối thủ | 0,25 giây |
| Anchor tạo lịch gốc | 17,80 giây |
| Chain sửa lịch | 33,29 giây |
| Race vòng 1 | 4,16 giây |
| Race vòng 2 | 3,47 giây |

**Tìm lịch cho cả trận**

Anchor tạo nhiều hướng xuất phát. Chain dùng phần lớn thời gian để cải thiện lịch của toàn đội.

**Chọn lệnh hôm nay**

Race so các lệnh đầu dưới nhiều kịch bản. Sáng hôm sau, ORBIT cập nhật trạng thái và tìm lại.

Phần thời gian còn lại dành cho dự phòng và điều chỉnh hạn chót.

> Ngày 7 bỏ Anchor và Race.

[Đối chiếu D1](../D1/04-race.md)

## 09. Beam Search giữ nhiều cách mở đầu

Mỗi nhánh trong ví dụ là một lịch cho toàn đội. Số trên nhánh là TC2 trong ngày.

**Nếu chỉ giữ lịch A**

Ngày đầu, A lấy 24 nhãn và B lấy 23. Chỉ mở tiếp A cho kết quả hai ngày tốt nhất là 44.

**Nếu giữ cả A và B**

B đưa xe tới vị trí thuận lợi hơn. Ngày sau lấy thêm 24 nhãn, nâng tổng hai ngày lên 47.

Ví dụ D3 chỉ xếp theo TC2. ORBIT còn xét xăng, độ phủ và sự khác biệt giữa các vị trí cuối ngày.

> Thay độ rộng beam từ 1 sang 2 để thấy B.

[Đối chiếu D1](../D1/02-anchor.md)

## 10. Multi-Anchor chia lịch gốc cho 20 luồng

Mỗi luồng bắt đầu từ một lịch cha rồi tự tìm cách cải thiện lịch đó.

**Vòng đầu**

Các ô cùng màu bắt đầu từ cùng một lịch cha. Mỗi luồng có thể dùng một nhiệt độ tìm kiếm khác.

**Vòng sau**

ORBIT nhóm lịch theo lệnh ngày đầu, chọn lại các lịch cha rồi phân phối chúng cho các luồng.

Mỗi ô hiển thị TC2 và TC3 dự báo của một luồng. Màu nhóm chỉ có ý nghĩa trong cùng một vòng.

> Ảnh ngày 4 trận 901. Nhóm cha suy ra từ quy tắc phân công.

[Đối chiếu D1](../D1/03-chain.md)

## 11. Chain đánh giá một lần sửa như thế nào?

Một điểm ghé thay đổi có thể khiến vị trí và xăng của xe lệch tới tận ngày cuối.

**Thử 15 phép sửa**

Các luồng đổi thứ tự ghé, chuyển điểm sang xe khác hoặc thay lịch tiếp tế. ORBIT mô phỏng lại phần lịch chịu ảnh hưởng.

**Đếm kỷ lục của từng luồng**

Ngày 4 trận 901, Extra lập 133 kỷ lục cục bộ và Relay lập 9. Một kỷ lục có thể chỉ cải thiện TC3.

Số lần lập kỷ lục không đo trực tiếp số điểm mà từng phép sửa đóng góp cho cả đội.

> Một phép thử có thể không sinh ra lịch hợp lệ.

[Đối chiếu D1](../D1/03-chain.md)

## 12. ALNS bỏ điểm rồi chèn lại vào tuyến khác

Ví dụ minh họa giới hạn quãng đường 12 đơn vị cho mỗi xe.

**Bỏ hai điểm ghé**

Tạm rút điểm 2 và 4 khỏi hai tuyến. Khoảng trống cho phép đổi thứ tự ghé và phân công lại xe.

**Chèn thêm điểm 5**

A ghé 1, 4 và 5 với tổng đường 10,29. B ghé 3 và 2 với tổng đường 7,12. Cả hai đều còn dư.

Ví dụ dùng khoảng cách Euclid. Trong trận, bộ mô phỏng còn kiểm tra thời gian, xăng và tồn kho.

> Lượt bỏ điểm diễn ra bên trong một đề xuất.

[Đối chiếu D1](../D1/03-chain.md)

## 13. Relay chuyển nhiệm vụ qua nhiều xe

Một tuyến có thể tạm vượt giới hạn trong lúc ORBIT phối hợp lại cả đội.

**Xe A nhận điểm 5**

Nếu A vẫn giữ điểm 2, tuyến mới dài quá 12. ORBIT cần tìm xe khác có thể phụ trách nhãn 2.

**Xe B nhận phần còn lại**

B ghé quán 2′ có cùng nhãn. Sau khi chuyển việc, A cần 7,47 đơn vị đường và B cần 10.

ORBIT đánh giá cả chuỗi thay đổi để tránh loại phương án ngay khi xe đầu tiên vượt giới hạn.

> Trong ví dụ D3, vị trí 2 màu xám là điểm cũ.

[Đối chiếu D1](../D1/03-chain.md)

## 14. SA giúp tìm kiếm vượt qua cực trị cục bộ

Simulated Annealing cho phép thử một bước giảm điểm với xác suất phụ thuộc nhiệt độ.

**Xác suất nhận bước**

Khi mất Δ điểm ở nhiệt độ T, xác suất đi tiếp là exp(−Δ/T). Với Δ = 1 và T = 0,35, xác suất xấp xỉ 5,74%.

**Một lần thử cụ thể**

Số ngẫu nhiên 0,04 nhỏ hơn 0,0574 nên luồng đi từ A đến B. Nó vẫn giữ kỷ lục cũ nếu không tìm được C.

Khi hạ T xuống 0,05, cùng bước lùi này gần như luôn bị từ chối.

> Đường cong chỉ minh họa. Luồng có thể khởi động lại từ kỷ lục.

[Đối chiếu D1](../D1/03-chain.md)

## 15. Chain ưu tiên nhãn thường bị bỏ sót

Cứ 1.024 lượt, Chain cập nhật trọng số. Ví dụ dưới đây giả sử một nhãn liên tục vắng mặt.

| Mốc | 0 | 10 | 20 | 30 | 40 | 50 |
| --- | --- | --- | --- | --- | --- | --- |
| Trọng số | 1 | 1.274 | 1.499 | 1.682 | 1.831 | 1.954 |

**Cách cập nhật**

Chain giữ 98% phần trọng số vượt 1 và cộng thêm 0,03 nếu lịch vẫn thiếu nhãn đó.

**Khi đã lấy được nhãn**

Nếu nhãn liên tục xuất hiện trở lại, phần vượt 1 giảm một nửa sau khoảng 34 lần cập nhật.

Trục ngang đếm số lần cập nhật. Sau 50 lần thiếu liên tiếp, trọng số tăng từ 1 lên 1,954.

> Trọng số sau m lần thiếu là 1 + 1,5 × (1 − 0,98ᵐ).

[Đối chiếu D1](../D1/03-chain.md)

## 16. ORBIT dự báo đường đi của đối thủ ra sao?

Solver thử giải một ngày từ vị trí xe và nhiên liệu mà đối thủ để lộ vào đầu ngày.

| Cách mô phỏng | Điều chỉnh |
| --- | --- |
| Mặc định | Giữ cấu hình gốc |
| Ưu tiên lấy suất | Hệ số suất 0,09 |
| Tiết kiệm xăng | Hệ số xăng × 1,9 |
| Đi theo cụm | Khởi tạo theo cụm |

**Ngân sách tối đa 250 ms**

Với 20 luồng và một đối thủ, ORBIT nhắm tới 20 mẫu. Mỗi mẫu ước tính thời gian xe đối thủ ở từng ô.

**Hiệu chỉnh theo quan sát**

ORBIT kết hợp các dự báo rồi so với tình trạng đường sáng hôm sau. Ô đội mình thường đi qua có trọng số cao hơn.

Mô hình không biết lệnh kín hay toàn bộ lịch sử nhãn của đối thủ.

> Dự báo bốn kiểu hành vi và hai dự báo tổng hợp tạo sáu nguồn để phối trộn.

[Đối chiếu D1](../D1/04-race.md)

## 17. Rollout thử lại phần còn lại của trận

Giữ nguyên lệnh hôm nay rồi tối ưu lại những ngày sau dưới từng kịch bản giao thông.

| Vòng Race | Lịch | Mẫu mỗi lịch | Lượt |
| --- | --- | --- | --- |
| Sàng lọc | 4 | 5 | 20 |
| Đối đầu | 2 | 10 | 20 |

**Vì sao dùng cùng mẫu?**

Hai lịch gặp cùng kịch bản và cùng hạt giống ngẫu nhiên. Nhờ đó có thể đối chiếu kết quả theo từng hàng.

**Thứ tự so sánh**

Đếm lần đạt mục tiêu TC1. Nếu hòa, so tổng TC2 rồi TC3. Hai mẫu tải cao và thấp chỉ kiểm tra TC1.

Đến ngày 7, không còn ngày sau để tối ưu lại nên ORBIT bỏ qua Race.

> Dùng một ví dụ hai lệnh khác nhau nhưng cùng tình trạng giao thông.

[Đối chiếu D1](../D1/04-race.md)

## 18. Vì sao ORBIT chọn 157 thay vì 158 TC2?

Ngày đầu trận 906, lịch số 2 thua lịch số 0 một điểm trong dự báo trung tâm.

| Chỉ số | Lịch số 2 | Lịch số 0 |
| --- | --- | --- |
| TC2 trung tâm | 157 | 158 |
| Lượt đạt TC1 | 10/10 | 10/10 |
| Tổng TC2 trên 8 mẫu | 1.238 | 1.214 |
| TC2 trung bình | 154,75 | 151,75 |
| Tổng TC3 trên 8 mẫu | 1.296 | 1.260 |

**Hai lịch hòa ở TC1**

Cả hai đạt mục tiêu trong cả mười lần thử. Tám mẫu còn lại sau khi bỏ hai mức tải cực đoan quyết định TC2.

**Thứ hạng đảo chiều**

Trên cùng tám mẫu, lịch số 2 hơn 24 điểm cộng dồn, tức 3 TC2 mỗi mẫu. ORBIT chọn lệnh đầu của lịch này.

Các giá trị trong bảng là điểm dự báo cuối trận, kể cả 157 và 158.

> Lệnh đầu của lịch số 0 không có replay đối chứng.

[Đối chiếu D1](../D1/04-race.md)

## 19. Hai mẫu đóng góp 17 trong 24 điểm cách biệt

Chênh lệch TC2 giữa lịch số 2 và lịch số 0 theo từng mẫu tính điểm của Race.

| Mốc | 1 | 4 | 5 | 6 | 7 | 8 | 9 | 10 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Chênh lệch TC2 | -1 | 0 | 3 | 9 | 4 | -1 | 2 | 8 |

**Mẫu 6 và 10**

Cả hai dùng mô hình tải số 3. Lịch số 2 lần lượt hơn 9 và 8 TC2. Kết quả trung bình phụ thuộc nhiều vào hai lần thử này.

**Nếu bỏ hai mẫu này**

Lịch số 2 vẫn hơn tổng cộng 7 điểm trên sáu mẫu, tương đương khoảng 1,17 TC2 mỗi mẫu.

Đây là phép tính lại trên log. Mẫu 2 và 3 chỉ dùng để kiểm tra TC1.

> Dùng bước 4 trong Race để thử lại phép loại mẫu.

[Đối chiếu D1](../D1/04-race.md)

## 20. Thiết kế thực nghiệm trên bản đồ Final

Bốn phiên bản ORBIT lần lượt đấu riêng với Horizon, ký hiệu HZ.

| Điều kiện | Cấu hình |
| --- | --- |
| Hạt giống ngẫu nhiên | 901 đến 908 |
| Mỗi phiên bản | 8 trận với HZ |
| Tổng cộng | 32 trận |
| Tài nguyên mỗi bên | 20 luồng |
| Giới hạn mỗi ngày | 60 giây |

**Điều kiện chung**

Hai bên dùng xe tiếp tế số 5, nhận cùng trạng thái buổi sáng và không thấy lệnh mới của nhau.

**Đối chiếu mô phỏng**

Hai bộ mô phỏng C++ và Python khớp trên 112 lượt đội trong ngày, từ tám trận Multi-Anchor gặp HZ.

Mỗi trận kéo dài 7 ngày. Tám hạt giống trên một bản đồ không đại diện cho tám bản đồ độc lập.

> Cả hai đội trong một trận dùng cùng hạt giống. Thứ tự gọi đảo giữa các trận.

[Đối chiếu D1](../D1/05-evidence.md)

## 21. Multi-Anchor thắng 7 trong 8 trận với Horizon

Chênh lệch TC2 cuối trận của Multi-Anchor (MA) so với Horizon, theo hạt giống.

| Mốc | 901 | 902 | 903 | 904 | 905 | 906 | 907 | 908 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| MA trừ Horizon | -1 | 2 | 1 | 8 | 5 | 5 | 7 | 6 |

**Lợi thế trung bình**

MA đạt tổng 1.265 TC2 và Horizon đạt 1.232. Khoảng cách 33 điểm tương đương 4,125 TC2 mỗi trận.

**Hai đầu của mẫu**

Trận 901 là lần duy nhất MA thua, cách một điểm. Trận 904 có cách biệt lớn nhất, tới tám điểm.

Hai bên cùng đạt TC1 bằng 25 ở cả tám trận nên TC2 quyết định toàn bộ kết quả.

> Dấu âm nghĩa là MA kém hơn. Dấu dương nghĩa là MA dẫn.

[Đối chiếu D1](../D1/data.md)

## 22. Lợi thế tích lũy thay đổi qua bảy ngày

Chênh lệch TC2 tích lũy trung bình của MA so với Horizon sau mỗi ngày, trên tám trận.

| Mốc | N1 | N2 | N3 | N4 | N5 | N6 | N7 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| TC2 tích lũy | -0.125 | 0.375 | 1.125 | 1.375 | 2.375 | 2.875 | 4.125 |

**Ngày 2 đã vượt lên**

MA kém trung bình 0,125 điểm ở ngày đầu. Sau ngày 2, MA dẫn trung bình 0,375 điểm.

**Ngày 5 và ngày 7**

Hai ngày này đóng góp 18 trong 33 điểm chênh lệch. Ngày cuối dài 96 tick và xe có thể dùng hết xăng.

Dữ liệu chưa tách được tác động của thời lượng ngày cuối và nhu cầu giữ xăng.

> Mỗi giá trị là trung bình chênh lệch lũy kế, không phải số nhãn lấy riêng ngày đó.

[Đối chiếu D1](../D1/05-evidence.md)

## 23. Phiên bản nào đạt kết quả tốt nhất?

Mỗi dòng tổng hợp tám trận riêng với Horizon. Không có trận đấu trực tiếp giữa các bản ORBIT.

| Phiên bản | Thắng | TC2 TB | TC3 TB |
| --- | --- | --- | --- |
| F3ASC | 6/8 | 158,000 | 169,250 |
| P1 | 5/8 | 157,500 | 167,750 |
| MA | 7/8 | 158,125 | 170,125 |
| ME | 8/8 | 157,750 | 167,750 |

**MA dẫn về điểm**

MA đạt TC2 và TC3 trung bình cao nhất. So với F3ASC, mức hơn chỉ là 0,125 TC2 mỗi trận.

**ME thắng nhiều nhất**

ME bổ sung kho lịch tốt cho toàn trận. Bản này thắng cả tám lần gặp Horizon dù TC2 trung bình thấp hơn MA.

Không thể quy chênh lệch cho riêng một phép sửa vì các phiên bản thay đổi nhiều thành phần.

> Khi ghép theo seed, MA hơn ME bốn cặp và kém bốn cặp theo bộ ba điểm.

[Đối chiếu D1](../D1/05-evidence.md)

## 24. Phát lại trận 901 để tìm ngày mất điểm

Trong Visualizer, chọn Trận đấu, seed 901, ngày 4 rồi tua tới tick 80.

**Đọc bảng nhãn**

MA có 21 nhãn, thiếu 15, 20, 21 và 23. Horizon có 24 nhãn. Khoảng cách tích lũy tăng từ một lên bốn điểm.

**Theo dõi một xe**

Chạm một hàng xe để xem tuyến đi. Chọn nhãn còn thiếu để định vị các quán cùng nhãn trên bản đồ.

MA gỡ ba điểm trong những ngày sau, kết thúc với 157 TC2 so với 158 của Horizon.

> Dừng tại tick 54 để nhìn hai xe cùng ô 187. Sau đó chạy tiếp tới cuối ngày.

[Đối chiếu D1](../D1/05-evidence.md)

## 25. Thử lại quyết định của trận 906

Trong Visualizer, chọn Thuật toán, seed 906, ngày 1, Rollout & Race, bước 4.

**Thay đổi tập mẫu**

Chạm hàng 6 và 10 để loại hai mẫu khỏi cả hai lịch. Đọc lại xếp hạng giả định rồi chọn Khôi phục.

**Đối chiếu trận thật**

MA thua một nhãn ngày đầu nhưng vượt lên ngày 2. Trận kết thúc với 161 TC2 cho MA và 156 cho Horizon.

Chỉ lịch đã gửi có kết quả thi đấu. Chưa biết lịch bị loại sẽ đạt bao nhiêu điểm.

> Ảnh cho thấy bảng gốc trước khi thay đổi mẫu. Chuyển sang Trận đấu để đối chiếu.

[Đối chiếu D1](../D1/04-race.md)

## 26. Kết luận và hướng kiểm chứng tiếp theo

Kết quả trên Final ủng hộ việc dùng Multi-Anchor làm mốc phát triển tiếp.

**Điều đã quan sát**

MA giữ nhiều cách mở đầu, sửa lịch toàn đội và thử lại các ngày sau. Trên Final, MA hơn Horizon trung bình 4,125 TC2.

**Điều cần kiểm chứng**

Giữ nguyên trạng thái buổi sáng rồi thay riêng bộ sinh lịch hoặc bộ chọn lệnh. Lặp trên nhiều bản đồ và số đội khác nhau.

Câu hỏi tiếp theo là ORBIT chưa tìm ra lịch tốt hay đã tìm thấy nhưng chọn sai?

> Hai thí nghiệm cần thiết là chấm lại cùng tập lịch và chạy nhiều bộ sinh dưới cùng quy tắc chấm.

[Đối chiếu D1](../D1/05-evidence.md)
