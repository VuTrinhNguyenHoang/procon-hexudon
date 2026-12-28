# Rà soát Fleet Search V2 · 26/12/2026

Đọc cùng [thiết kế gốc](design-v2/README.md), [cận gốc](design-v2/bounds.md), [mốc 16 giờ 35](design-v2/snapshot.md) và kết quả cuối (`../../runs/fleet/report.md`). Các tệp design-v2 được giữ nguyên. MA vẫn là đối chứng. Bản thử nằm riêng, không sửa binary hay cấu hình thi.

## Luật và thời gian

Đối chiếu [thông báo map](../../../nguon_hexudon/JP_thong_bao_map.pdf), [Q62](../../../nguon_hexudon/JP_Q62.pdf), [Q48, Q54, Q56 và Q60](../../../nguon_hexudon/JP_Q22-61.pdf), [thể lệ trang 12](../../../nguon_hexudon/JP_the_le.pdf) và [mô phỏng](../../../hexjp/hexjp/rules.py). Thời gian chọn là 60/90/120 giây cho ba cỡ, giải mỗi ngày 60 giây. Xăng ban đầu trong khoảng S₁ tới 3S₁, không buộc bội nguyên. Nạp sau trừ xăng. Hòa ba tiêu chí mới xét tổng thời gian gửi lệnh hợp lệ cuối từng ngày. Benchmark dùng điểm ba tiêu chí, thời gian solver cục bộ không phải thời gian máy chủ nhận lệnh. Không trông đợi khoảng nghỉ giữa ngày.

Các bảng tính ngân sách F0–F4 cộng đúng. Các tỷ lệ tăng ngân sách khi giảm ứng viên chỉ phản ánh chia đều, cần trừ chi phí khởi tạo cặp và chạy kịch bản. Tỷ lệ ρ tối đa 12/7 hợp với giới hạn bốn ngày, S₁ lớn nhất gấp bốn ngày ngắn nhất. Tỷ lệ này không chứng minh cần tiếp tế. Các quán xa nhau có thể tiêu nhiều xăng để nối, nhưng một xe ngủ ở quán có thể đạt nhãn ngày sau với chi phí xăng bằng 0.

## Cận và xung đột

[Cận mở rộng và bằng chứng](bound-review.md). Cận không tiếp tế trên Final giảm 141 xuống 140. Nếu hôm nay chỉ biết dự báo, đừng loại cứng vị trí vì một rollout ước tính 158. Cần so TC1 trước. Khi B nhỏ, trần TC2 dễ bằng B×D và không giúp so sánh TC3.

Cần thay khoảng cách trong phép kiểm FuelDemand. Ví dụ có thể chạy lại (`example.py`) lấy từ MA số 3, seed 931 (`../../runs/fleet/A3/931-1931/MA/final/replay.json`). Ngày 2 tại tick 27 xe tiếp ở ô 343 cùng xe 1. Tick 33 xe tiếp ở 469 cùng xe 6. Dijkstra từ trạng thái đứng yên trong điều kiện thoáng cho 7, chênh thực là 6. Xe có thể đã bắt đầu một lệnh di chuyển và vẫn được quan sát ở ô nguồn. Một xung đột giả đủ làm ưu tiên nhầm cặp. Trường hợp này nói về khả năng gặp, không khẳng định cả hai lần nạp đều cần.

Với thời điểm sau tick bất kỳ, dùng cận dưới d⁻(u,v) bằng 0 nếu u=v, bằng 1 cộng khoảng cách đường thoáng tối thiểu từ một hàng xóm hợp lệ của u đến v nếu khác ô. Tương đương rút chi phí cạnh đầu còn 1, mọi cạnh sau trả đủ giá đường thoáng. Từ đầu trận, sau biên ngày, hoặc khi biết chắc đang rảnh, dùng chi phí chuẩn. Nếu biết hướng và số bước còn lại của lệnh, tính trên trạng thái mở rộng. Chỉ kết luận xung đột khi cả hai thứ tự đều bất khả thi với cận dưới hợp lệ. Muốn kiểm khả thi thực phải xét biên ngày, traffic và không cho một hành động vắt qua đêm.

Cần phân biệt ba trường hợp.
1. Một tập hẹn cố định ở các tick và vị trí xác định. Gộp cùng tick và ô vì một xe nạp được nhiều xe. Có thể dùng ghép cặp trên đồ thị chuyển tiếp có hướng theo thời gian khi trạng thái tại hẹn được xác định đầy đủ. Ý tưởng tham khảo [Vazifeh và cộng sự, Nature 2018](https://www.nature.com/articles/s41586-018-0095-1). Điểm đầu, xe đang di chuyển và thay đổi traffic khiến ORBIT cần kiểm tra riêng.
2. Hẹn có cửa sổ linh hoạt. Không xung đột từng đôi vẫn có thể xung đột cả ba. Ví dụ ba vị trí khác nhau, cách nhau tối thiểu một bước, cùng cửa sổ hai tick. Mỗi đôi có thể cùng được phục vụ nếu kề nhau và đường thoáng, nhưng không thể phục vụ cả ba bằng một xe. Một xe chỉ ở một ô sau mỗi tick. Xung đột trên các hẹn tùy chọn cũng không chứng minh cả lịch bất khả thi.
3. Cho phép đổi vai trò, tuyến, vị trí và thời điểm. Phải dựng lại nhu cầu và mô phỏng. Không dùng kết luận của lịch cố định để cấm một đội hình.

Kiểm tra hẹn (`meetings.py`) giữ tuyến và mọi thời điểm có tiếp xúc thật. Với mỗi cuộc gặp, lưu lượng xăng tích lũy đã tiêu của từng xe tại lần nạp cuối. Một trạng thái chỉ chuyển được khi mọi xe chưa tiêu quá dung tích trước lần gặp mới. Sau đó đặt mốc của các xe đang cùng ô bằng lượng đã tiêu hiện tại. Tại cùng điểm và tick, vector lớn hơn hoặc bằng theo từng xe sẽ trội. Ghép hẹn bằng d⁻, cho phép bỏ hẹn thừa, không cho thêm điểm mới. Đây là điều kiện cần trong tập điểm quan sát. Cần mô phỏng lại để chứng minh khả thi. Bài toán khác với đổi đội hình thật.

## Phân biệt sai lệch của bộ chọn và nhiễu

232 mẫu (`screen.csv`) khớp tám log. Các mẫu cùng seed và cùng cấu hình map có liên hệ. Đơn vị so sánh là khối seed, tránh đếm mỗi dòng như một quan sát độc lập. Tại vòng đầu, số 6 kém số 5 trung bình 4 TC2. Paired kém 1,5 và rivals kém 6,5. Trong rivals, search đội mình chỉ có khoảng 65% thời gian ở sáu ngày đầu. Hai chế độ còn khác cách chuyển ngày và seed đối thủ. Chưa thể gán chênh này hoàn toàn cho traffic. Cả hai chế độ đang ghép ngân sách, khác nhánh mặc định.

Trong 8 lần chọn, vị trí 6 có 3 lần qua vòng đầu, cả ba còn đến vòng bốn ứng viên rồi bị loại hết. Số 5 vào hai ứng viên cuối 4/8. Riêng paired 942 loại cả 5 và 6 ngay lần đầu. Bảo vệ vị trí đơn đến sau chain rất hợp lý, nhưng vẫn phải kiểm vòng từ bốn xuống hai. Số 1, 2, 4 chưa có nhãn thi đấu sâu. Một bộ chọn có thể đạt trung bình tốt dù không bao giờ chọn 6, nếu ứng viên được chọn cũng mạnh tương đương. Đo regret, không đặt mục tiêu buộc chọn 6.

## Kiểm tra SA độc lập với thi đấu

Chèn phép đo (`probe/patch.py`) trên bản sao MA. Banmkh6, 16 luồng, 3 seed, 30 giây/ngày, đối thủ dùng chính lệnh đội mình, giữ đối xứng để luôn hợp lệ. Chạy giải mã tiếp khi lẽ ra cắt, đo điểm rồi trả về cùng tín hiệu từ chối. Tốn thêm thời gian, có thể đổi lịch tìm kiếm theo đồng hồ. Không suy ra hiệu quả thi đấu. Tổng hợp cả chain chính và những lần giải lại đuôi. Chỉ số ngày trong log là ngày đầu của đoạn được giải.

Trong 473.504.568 đề xuất đã đi tới evaluate, có 234.713.504 lần chạm cắt. 89.851 lần lẽ ra đạt ngưỡng SA sau khi tính hết. 43 lượt vượt kỷ lục worker theo luật gồm 24 lượt tăng TC2 khi TC1 bằng nhau. Còn 164 lượt khác đã được giải mã đầy đủ nhưng vượt kỷ lục mà bị SA từ chối ở worker tắt Relay. Các lượt lặp có thể trùng lịch. Chưa biết bao nhiêu lượt tồn tại đến quyết định cuối. Hướng thử chi phí thấp là lưu riêng kỷ lục thật trên tất cả worker trước khi thay margin. Không bỏ cắt hàng loạt. Mã thống kê (`probe/summarize.py`).

## Kết quả đủ trận

Kiểm lại SHA, trạng thái buổi sáng, thứ tự xe và điểm toàn bộ 20 trận gặp HZ và 8 trận đấu bốn đội bằng audit.py (`audit.py`). Log ALIVU (`../../runs/fleet.log`) và banmkh6 (`remote.log`) có xác nhận BTC. 280 + 224 lượt đội-ngày, lâu nhất lần lượt 59,0094 và 59,0199 giây. Không gộp máy. TC1 của MA đều đạt 25. Đối chiếu từng cặp (`paired.py`).

- ALIVU, số 6 trừ số 5 theo TC2 là +5, −1, −2, −6. Trung bình −1, sai số chuẩn 2,27. Bỏ lần lượt một seed, trung bình dao động từ −3 tới +0,67. Banmkh6 cho +0,25, sai số chuẩn 0,75, bỏ một seed thì từ −0,14 tới +0,57. Dấu của chênh lệch không bền trên từng máy. Số 6 đủ cạnh tranh để bảo vệ qua vòng đầu. Chưa chứng minh ngang nhau theo một biên tương đương cho trước. Số 7 cũng đáng giữ vì 158,5/172 và 4/4 thắng HZ.
- Nhận xét tạm thời về lợi thế ngày 3–6 thay đổi khi đủ mẫu. Trên ALIVU, 6 trừ 5 theo ngày là +0,75, −1,25, +0,50, −0,25, +0,25, −0,25, −0,75. Ngày 3–6 cộng lại chỉ +0,25. Bốn đội có cùng dấu ngày 1, 2, 7. Cần quan sát ảnh hưởng của việc lấy 25 ngay ngày đầu lên vị trí qua đêm, không kết luận quan hệ nhân quả. HZ khi gặp số 5 đạt 151,75 TC2, riêng seed 934 chỉ 146. Khi gặp 6 HZ đạt 155,75. Vì vậy chênh biên trước HZ không phản ánh thuần chênh sức mạnh.
- Lịch hẹn (`../../runs/fleet/meetings.csv`). Cận đi từ trạng thái đứng yên bác 4/16 lịch đơn đã thi hợp lệ. Với d⁻ cả 16 qua. Cả 4 lịch có 5+6 đều không thể thay hai xe bằng một xe xuất phát ở 5 hoặc 6 nếu chỉ chọn trong tập điểm gặp quan sát, giữ đường tuần tra và các thời điểm như cũ. Kết luận không bao phủ các cuộc hẹn mới. Từng lịch 5+6 có lợi ích tiếp tế thật nhưng giảm từ sáu xe phục vụ xuống năm. Số bước chờ dưới ngưỡng rời ô ngày 1–6 giảm từ 60,75 xuống 12,25, còn TC2 giảm 8,25 và TC3 giảm 11,75. Muốn hòa số 5, năm xe còn lại cần đóng góp 31,75 nhãn-ngày phân biệt mỗi xe nếu chia đều, hiện đạt 30,10. Mức tăng năng suất theo cách phân bổ này là 13,8%, chưa đủ 20%. Đủ lý do giảm ưu tiên 5+6 trên Final, chưa đủ để cấm toàn bộ cặp.
- Đếm thiếu (`losses.py`) từ 140 ngày ORBIT với HZ có 361/369 lượt thiếu thuộc nhãn chỉ có một quán. Riêng nhãn 22 thiếu 70 lần. Phải phân biệt số nhãn thiếu và chi phí cứu nhãn. Nên ghi thêm lượng mất khi đổi vai trò và chạy sửa lại với cùng ngân sách. Tránh đặc cách nhãn 22 trên map khác.

## Thử F1 và F2 trên bản sao

Mã thí nghiệm (`fidelity/select.inc`) · Khởi chạy (`fidelity/go.py`) · Chạy lặp (`fidelity/again.py`) · Phân tích (`fidelity/evaluate.py`). 16 luồng banmkh6. 7 đội đơn và cặp 5+6. Tám seed 951–958, lặp nguyên seed, profile, chế độ và binary hai lần. Mỗi lượt 67 giây, ngoài smoke. Dùng 2 worker mỗi đội hình ở F1, chọn lịch mạnh hơn trong hai lịch search từng ngày. Dùng thêm cùng thời gian cho hai nhánh song song, một worker mỗi nhánh và ứng viên. Nhánh restart khởi tạo lại từng ngày, lấy tốt hơn giữa nghiệm mới và F1. Nhánh chain dùng lịch F1 để SA toàn trận có Relay rồi cũng giữ tốt hơn. Kiểm tra mô phỏng và tổng điểm từng lịch. Không chia sẻ giữa các đội hình.

Một nửa seed không dùng tải đối thủ, nửa kia giải riêng một đội số 5 rồi dùng cùng chuỗi tải của nó cho tất cả ứng viên. Tải của mình vẫn được cập nhật. Đối thủ chưa phản ứng với thay đổi traffic do từng ứng viên, seed và profile khác nhau giữa hai chế độ. Không quy kết chênh lệch cho traffic. Đây là thử nghiệm mức đánh giá, không phải trận đấu hoặc bộ chọn F0–F4 hoàn chỉnh. Dữ liệu 20 và 8 trận dùng tham chiếu hậu nghiệm, không còn là holdout độc lập cho lần phát triển sau.

### Kết quả đo

Lần đầu (`fidelity/scores.csv`) · Lần lặp (`fidelity/repeat/scores.csv`) · Thống kê (`fidelity/results.txt`). 16 khối × 8 ứng viên. Tất cả đạt TC1 25. Chain so với restart tăng trung bình 2,602 TC2 dự phóng, cao hơn 101/128, ngang 14 và thấp hơn 13. Các dòng trong cùng khối phụ thuộc nhau. Không coi đây là 128 trận.

| Xe | F1 | Thêm restart | Thêm chain | Biến động tuyệt đối TC2 giữa hai lần chain cùng seed |
|---|---:|---:|---:|---:|
| 1 | 151,50 | 152,75 | 155,94 | 2,88 |
| 2 | 152,50 | 154,06 | 156,50 | 2,00 |
| 3 | 152,50 | 154,50 | 157,25 | 1,25 |
| 4 | 150,50 | 152,63 | 155,38 | 2,75 |
| 5 | 152,00 | 154,44 | 156,44 | 2,13 |
| 6 | 152,81 | 154,50 | 157,38 | 3,25 |
| 7 | 153,13 | 154,25 | 156,94 | 2,13 |
| 5+6 | 149,13 | 149,63 | 151,75 | 2,50 |

Không có đồng hạng nhất theo bộ điểm ở bất kỳ vòng nào. Đội đầu bảng trùng giữa hai lần lặp ở 0/8 khối F1, 0/8 restart và 2/8 chain. Mức dao động này được đo ở bộ chọn rút gọn. Chưa có lặp nguyên seed HZ và MA trong 20 trận thật để tách phương sai của solver thi.

Cần phân biệt hạng có đồng điểm và giới hạn cứng 4 suất. Với đủ 8 ứng viên, ưu tiên theo thứ tự liệt kê khi đồng điểm, chain giữ 5 được 5/16, giữ 6 được 12/16. Nếu cho qua tất cả hạng đồng điểm ở vị trí 4 thì được 6/16 và 13/16. Restart với giới hạn cứng giữ 5 ở 13/16 và 6 ở 12/16. Xen kẽ hai danh sách, lấy chain trước và bỏ trùng, giữ 5 ở 9/16 và 6 ở 13/16. Trên tập này chưa có bằng chứng ghép hai danh sách tốt hơn restart khi cần giữ đồng thời 5 và 6.

Hậu kiểm riêng trên các xe đã thi thật. Chỉ cho phép xếp hạng lại 3, 5, 6, 7 và 5+6 trên ALIVU hoặc 3, 5, 6, 7 trên banmkh6. Regret dưới đây so với trung bình TC2 cao nhất trong tập đã biết, không so theo người thắng từng seed. Với K>1 giả sử có thể chọn đúng đội có trung bình thật tốt nhất còn lại, nên là phần mất do lọc. Các giá trị tham chiếu cũng có nhiễu và được chọn sau khi quan sát.

| Đối chứng | K | F1 | Restart | Chain |
|---|---:|---:|---:|---:|
| ALIVU | 1 | 0,922 | 0,797 | 0,734 |
| ALIVU | 2 | 0,344 | 0,344 | 0,438 |
| ALIVU | 3 | 0,109 | 0,078 | 0,109 |
| banmkh6 | 1 | 0,359 | 0,328 | 0,414 |
| banmkh6 | 2 | 0,156 | 0,172 | 0,102 |
| banmkh6 | 3 | 0,062 | 0,047 | 0,031 |

Điểm dự phóng tăng mạnh nhưng chưa cho thấy sửa được thứ hạng nhất quán. Không dùng mỗi điểm chain để loại. Không thể đánh giá lựa chọn cuối trong cả bảy vị trí vì 1, 2 và 4 chưa thi sâu. Trên bản sao có ghi thời gian 20 luồng (`probe/budget20.log`), vòng đầu mặc định cấp 21,51 giây cho từng vị trí đơn và khoảng 43,04 giây cho 11 trong 21 cặp. 16 luồng (`probe/budget.log`) cấp 21,52 giây cho từng vị trí đơn và khoảng 43,04 giây cho 3 cặp. Thiên lệch giữa nhóm đơn và nhóm cặp đã đo được. Không dùng nó để giải thích vì sao 6 thua 5 trong paired/rivals, vì hai vị trí đơn này được cấp cùng thời gian trong một vòng.

## Quyết định thiết kế đề nghị

1. F0 giữ cận gốc rẻ, cận siết chỉ chạy nếu đủ thời gian và có thể ảnh hưởng quyết định. Ưu tiên cận thời gian theo chính điểm xuất phát còn là tuần tra. Giữ ứng viên 0 nếu cận còn cạnh tranh, bảo vệ TC1. Dùng phòng thời gian đúng một lần theo deadline thực.
2. F1 giữ đủ vị trí đơn. Có các lô cùng hạn, cùng profile và seed. 20 luồng với 10 ứng viên cho đúng hai worker mỗi ứng viên. Với 11 ứng viên dùng hai lô 11 việc hoặc xoay và so khối đầy đủ. Ghi thời gian thực, số mẫu, số lần chuyển ngày và tỷ lệ giải được cả lịch. Dành ngân sách cho seed cặp từ trước F2 để không so cặp vừa khởi tạo với lịch đơn đã chạy lâu.
3. F2 thử hai nhánh trên cùng tập trạng thái. Giữ archive theo điểm luật từng kịch bản, giới hạn số lịch cùng ngày đầu. Vẫn giữ một phần khởi tạo độc lập. Khi đo giá trị của chain, so với restart cùng thời gian và cùng số worker. Chỉ chuyển hướng dẫn ghé, sau đó dựng lại lịch tiếp tế và giải mã từ đầu. Không dùng nguyên lệnh xe cũ.
4. F3 ưu tiên giữ 4–5 ứng viên khi thứ hạng chưa bền. Thử lưu các ứng viên nằm trong sai số lặp, xác định sai số từ dữ liệu ngoài khối đang chấm. Chưa có cơ sở để dùng ngưỡng 1 hay 2 TC2 cố định. Chạy Mini MA theo từng ứng viên hoặc pool con riêng, không gọi lồng trên cùng Pool. Ban đầu thử chia đều. 33 giây mà chạy 5 ứng viên tuần tự chỉ còn khoảng 6,6 giây/ứng viên, phải ghi rõ đoạn nào thực sự chạy.
5. F4 khóa lịch từ giai đoạn trước, dùng seed mới ghép cặp. Khi thử thay đổi lệnh đầu, mô phỏng lại tải và cho đối thủ phản ứng ở sáng kế tiếp. Tách lượt tối ưu khỏi lượt đánh giá. Ưu tiên xác suất đạt TC1 đích, tiếp theo TC2 và TC3. Khi ngang nhau dùng tie-break ổn định, không thưởng riêng lượng xăng. Không cập nhật archive từ lượt kiểm rồi dùng lại điểm đó để tuyên bố thắng.
6. Ưu tiên tiếp theo là đối chứng thực các vị trí 1, 2, 4. Đặc biệt số 2 có 11/16 lượt thuộc top 4 sau chain nếu tính cả đồng hạng. Lặp nguyên cặp seed của 5 và 6 ở cả hai cực 931 và 934 chỉ để chẩn đoán. Sau đó khóa tiêu chí, chạy seed mới, và so trọn quy trình từ select đến hết trận ở map chưa dùng tinh chỉnh. Đo regret ngoài mẫu và độ ổn định top K. Chưa đổi bản mặc định.

## Chạy lại phân tích

Từ experiments/fleet, các lệnh `python3 -B audit.py local four`, `python3 -B paired.py`, `python3 -B selection.py`, `python3 -B meetings.py`, `python3 -B example.py`, `python3 -B losses.py`, `python3 -B probe/summarize.py`, `python3 -B fidelity/evaluate.py`, `python3 -B forest.py`, `python3 -B tiny.py` đọc dữ liệu đã lưu. Các script thử nghiệm dùng phiên bản tách rời. Không chạy lại trên thư mục remote đã có kết quả.


Các đường dẫn tương đối ở dạng mã trong bản ghi lịch sử tham chiếu workspace nghiên cứu gốc.
