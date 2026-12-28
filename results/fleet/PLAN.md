# Final Nhật · kiểm tra đội hình MA

Ngày 26/12/2026. Không sửa binary MA. Mục tiêu là đo mức độ nhạy với vị trí xuất phát của xe tiếp tế và khả năng bộ chọn cũ dự báo chính xác kết quả. Giữ số 5 làm đối chứng. Số 6 đến từ lựa chọn seed 921, số 3 từng được các đời trước chọn, số 7 có ít thương hiệu độc quyền ngày đầu ở các lịch MA số 5.

- ALIVU 20 luồng. Bốn khối 931–934, HZ 1931–1934 cố định số 5. Mỗi khối chạy bốn vị trí 3, 5, 6, 7 và một cặp X. Hai bên lần lượt nhận cùng buổi sáng. 60 giây mỗi bên × 7 ngày. So TC1, TC2 rồi TC3 từng cặp, báo cả chênh với HZ. Dùng lịch so sánh cố định trong duel.py, đảo bên chạy trước giữa các khối. Không chọn lại X sau khi xem điểm.
- Banmkh6 16 luồng. X lấy từ vòng đầu đủ 29 ứng viên của 8 lần select 120 giây, chế độ matched_fleet có hoặc không bật fleet_rivals, mô phỏng hai đội, cùng 4 seed 941–944. Trong 21 cặp, xếp theo số lượt đạt 25 TC1, tổng TC2 rồi TC3 và chuỗi loại xe nếu hòa. Dùng vòng đầu vì chưa có loại mẫu. Đây là phép sàng lọc, không khẳng định đã đo sức mạnh của 21 cặp. Thuật toán mặc định của MA không bật hai cờ này.
- Banmkh6 8 trận bốn đội 931–938, cùng MA ở 3, 5, 6, 7. Mỗi đội dùng 16 luồng lần lượt, 60 giây/ngày, đổi thứ tự cân bằng. Điểm bằng nhau cùng hạng. Tách khỏi ALIVU. Smoke và replay được kiểm bằng BTC. Hai máy khác phần cứng, đối thủ và số đội.
- Sau khi banmkh6 hết trận, nếu còn thời gian chạy riêng bản chẩn đoán để đo chi phí chọn xe và các bước SA bị cắt. Không trộn trận chẩn đoán với kết quả chính.

Bốn cặp chỉ đủ phát hiện tín hiệu. Hàng ngày dùng cùng seed nhưng có sai khác do đồng hồ và lịch luồng. Không coi số ngày là số trận độc lập. Chênh điểm trước HZ bao gồm thay đổi của HZ khi traffic khác đi. So 6 với 5 là đối chiếu chính, các vị trí còn lại là thăm dò.

## Tài liệu đối chiếu

Dùng Successive Halving làm đối chứng có thời lượng bằng nhau cho mỗi ứng viên trong một vòng. [Jamieson và Talwalkar 2016](https://proceedings.mlr.press/v51/jamieson16.html). Xem từng mức giải đơn giản, chain, MA đầy đủ như các phép đo có chi phí và độ lệch khác nhau. [Poiani và cộng sự 2022](https://proceedings.neurips.cc/paper_files/paper/2022/hash/71c31ebf577ffdad5f4a74156daad518-Abstract.html). Đề xuất cho ORBIT là đo thứ hạng chéo và xác suất bị loại sớm trước khi tăng ngân sách cho bộ chọn. Chưa có cận độ lệch phù hợp để áp dụng bảo đảm lý thuyết của các công trình này.
