# Fleet V2 · thử nghiệm 26/12/2026

Xem [thiết kế ban đầu](../fleet/design-v2/README.md) và [phản biện](../fleet/review-v2.md). Mục tiêu là thử giá trị của toàn bộ bộ chọn trong điều kiện thi. Chưa tách được ảnh hưởng từng pha. Giữ gốc và dữ liệu cũ.

## Lịch đánh giá đã định trước

- ALIVU 20 luồng, Final Nhật. Bổ sung vị trí 1, 2, 4 trên seed 931–934, HZ 1931–1934. 12 trận cùng giao thức cố định trước đây. Tách đợt chạy và ghi rõ sai khác ngày giờ. Không dùng kết quả để đổi thuật toán đang thử.
- ALIVU 20 luồng. Bốn khối mới 971–974 × HZ 1971–1974. MA gốc và V2 đều tự chọn 120 giây, giữ nguyên tiến trình qua 7 ngày. HZ cố định xe tiếp tế số 5 để khớp đối chứng. Mỗi bên 60 giây/ngày, cùng trạng thái buổi sáng, chạy lần lượt. Đảo thứ tự theo khối. Thống kê TC1/2/3, chênh với HZ, số lần thắng. Đối chiếu chính là điểm của MA và V2 cùng seed.
- Banmkh6 16 luồng. 8 trận 971–978 có MA gốc và V2 tự chọn trong 120 giây, MA cố định 5 và MA cố định 6 làm đối chứng. Đổi lượt cân bằng, mỗi bên 60 giây/ngày. Các đội cùng tác động lên traffic. MA cố định bỏ qua bước chọn, vì thế không cùng trạng thái RNG với hai đội tự chọn. Không gộp hai máy.
- Kiểm hạn, log, SHA và replay BTC. Rút gọn thời gian chỉ cho kiểm thử. Không tính TC4 do không có thời gian đến máy chủ thi thật. Dừng xét thay bản chính khi chưa có đủ bằng chứng. Cùng seed không đảm bảo kết quả giống nhau.

## Chi tiết triển khai

Trong [fleet.inc](src/fleet.inc), khi bật fleet_v2, tạo luồng số ngẫu nhiên riêng cho bộ chọn. RNG thi được tiến bằng đúng số vòng loại mặc định nếu đủ giờ. Không dùng điểm thi hoặc tên map trong solver. Hạn kế thừa từ main.cpp đã trừ dự phòng. Khi quá ngắn dưới 0,5 giây chọn dự phòng. Đối với 3–8 xe, 1–10 đội và tối đa 10 ngày, áp dụng lịch tỷ lệ theo đồng hồ còn lại. Ngoài phạm vi quay về MA.

- F0 đến 3%. Kruskal cận xăng gốc, lấy tải ngày đầu từ các đội giả lập rồi co giãn theo số bước cho F1–F3. Chưa dùng cận tăng cường. Từ 3–8% thử nhanh mọi cấu hình 0, 1, 2 xe. Loại 0 theo heuristic nếu lịch dẫn đạt đủ TC1 và vượt trần TC2 của 0. Nếu thiếu thời gian quay lại kết quả pha hoàn tất gần nhất.
- F1 đến 23%. Giữ toàn bộ vị trí đơn và tối đa 1/2/3 cặp theo số xe. Giải từng ngày, ghép seed và profile, các lô chia cùng hạn. Không cấp thời lượng gấp đôi cho worker dư.
- F2 đến 57%. Dành 10% tổng ngân sách thử lại độc lập rồi dành 24% cho chain và Relay. Giữ lịch tốt theo thứ tự điểm. Tối đa 5 ứng viên vào pha sau trên máy 16/20 luồng.
- F3 đến 84%. Mỗi ứng viên dùng toàn bộ pool lần lượt. Tạo Planner độc lập, nạp lịch F2, lấy thêm lịch từ Anchor và tối ưu chain nhiều nhiệt độ. Không gọi pool lồng nhau.
- F4 phần còn lại. Ba đội hình so cùng tập seed mới. Đóng băng lịch gợi ý nhưng giải lại cả ngày đầu. Từng đối thủ mô phỏng bằng search một ngày riêng, có thay đổi trạng thái theo traffic của ứng viên. Chỉ dùng khối đủ. Ưu tiên số lần đạt TC1 đích của nhóm, tổng TC1, TC2 rồi TC3. Không dùng kết quả F4 cập nhật lịch thi.

Chưa tích hợp chuyển tuyến giữa đội hình, đồ thị xung đột FuelDemand hoặc cấp giờ theo độ bất định. Sàng lọc cặp dựa trên lịch thử. Đây là thử nghiệm đầu tiên của F0–F4. Không sửa mã SA ngày thi.
