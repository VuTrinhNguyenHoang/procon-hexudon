# Kiểm tra cận của Fleet Search V2

Giữ nguyên [bản đề xuất](design-v2/bounds.md). Kết quả chạy lại (`recount.txt`) khớp 15/15 dòng. Mã mở rộng (`forest.py`) chạy từ thư mục experiments/fleet với lệnh `python3 -B forest.py`. Dòng kết quả lần lượt ghi nhiên liệu tối thiểu để phủ đủ theo cận cũ/mới, trần không tiếp tế cũ/mới và trần thời gian một rồi hai xe cũ/mới. Kết quả (`forest.txt`).

## Kiểm tra lập luận ban đầu

Mỗi đại diện là lần phục vụ có thật. Gán đúng một đại diện cho mỗi nhãn được phục vụ trong ngày. Trên từng xe, đoạn giữa hai đại diện rời nhau về thời gian di chuyển. Thứ tự đại diện tạo các đường đơn trên tập nhãn, mỗi đỉnh có tối đa một cạnh vào và một cạnh ra. Gom các điểm đầu về một siêu nguồn vẫn cho cây hoặc rừng vì các đường không có chung nhãn. Cho phép nhảy giữa hai quán cùng nhãn miễn phí, bỏ qua kho và lấy chi phí nhỏ nhất giữa hai chiều đều là nới lỏng hợp lệ. Với K nhãn và P xe tuần tra, từ ngày 2 cần ít nhất max(0,K−P) cạnh. Chi phí Kruskal cho số cạnh ấy là cận dưới. Ngày 1 cần K cạnh kể cả nguồn. Cận nguồn tính từ đầu ngày khi xe chưa đi, không có vấn đề đang đi dở như ở cuộc hẹn giữa ngày.

Cần giữ các số 0 cho min(B,P) nhãn đầu ngày sau, kể cả khi B < P. Khi rừng không đủ cạnh, đệm chi phí vô cùng cho các số lượng không thể đạt. Chỉ dùng giá rời ô và chặn ao cả ở nguồn lẫn đích. Với bản đồ liên thông và B ≥ N như 15 JSON đã đọc, script gốc cho kết quả đúng. Số liệu 141 trên Final là trần theo cận, không phải kỷ lục có thể đạt.

## Siết cận bằng giá theo bậc đỉnh

Cảm hứng từ việc thay đổi trọng số cạnh trong [Held và Karp, 1970](https://doi.org/10.1287/opre.18.6.1138). Sau đây là phép suy riêng cho đường mở, nhiều xe và K nhãn tùy ý. Không áp dụng trực tiếp kết quả về chu trình người du lịch.

Dùng cạnh có hướng, giữ cả hai chiều như hai cạnh song song khi Kruskal kiểm tra chu trình vô hướng. Có một gốc chung, nhưng cạnh đầu còn ghi xe i cụ thể. Ngày sau dùng một cạnh 0 từ mỗi xe tới mỗi nhãn. Mỗi nhãn có out ≤ 1, in ≤ 1 và out ≤ in vì nhãn đầu đã nhận một cạnh nguồn. Mỗi xe có out ≤ 1. Với các số không âm a, b, h, cộng vào tổng chi phí

    Σ a_i(out_i−1) + Σ b_j(in_j−1) + Σ h_j(out_j−in_j)

Tổng thêm luôn ≤ 0 trên lịch hợp lệ. a áp dụng cho cả xe và nhãn, b và h chỉ cho nhãn. Do đó với cạnh i→j, dùng giá c_ij+a_i+b_j+h_i−h_j, đặt h của xe bằng 0. Chạy Kruskal lấy đúng K cạnh rồi trừ Σa + Σb. Phải giữ cạnh âm nếu có. Mọi nghiệm hợp lệ có K nhãn cho một rừng K cạnh, nên cực tiểu trên mọi rừng nới lỏng cho cận dưới, kể cả khi nghiệm Kruskal không thỏa bậc.

Mỗi lượt tăng giá của ràng buộc bị vi phạm và hạ giá thừa về tối thiểu 0. Tối đa hóa cận trên các lượt, luôn giữ cận gốc. Bước cập nhật chỉ ảnh hưởng độ chặt, không ảnh hưởng tính an toàn. Tính số nguyên theo đơn vị 1/32, làm tròn lên vì xăng và thời gian thật là số nguyên. Lấy cực đại tiền tố vì lịch đạt K có thể bỏ bớt đại diện. Các chi phí biên mới chưa chắc tăng dần, do đó dùng quy hoạch động min-plus để ghép ngày, tránh sắp chênh lệch như thể mỗi đơn vị độc lập.

## Kiểm chứng và giới hạn

Vét cạn đường có thứ tự cho 80 bài nhỏ có 1–6 nhãn và 1–3 xe, gồm chi phí hai chiều khác nhau, nguồn miễn phí và cạnh nguồn không thể đi. So với chi phí cực tiểu cho từng tập nhãn. Đây là kiểm tra bài toán rừng rút gọn. Phép kiểm động học riêng nằm ở mục dưới. Chương trình còn kiểm cận gốc trên đủ 15 JSON. Trên Final, 140 cần ít nhất 699, 141 cần 716, 158 cần 1.008 và 175 cần 1.336 đơn vị xăng. Không tiếp tế chỉ có 700, do đó TC2 ≤ 140. Cận số 0 xe chặt hơn trên 11/15 map. Vẫn không tách được 7 vị trí một xe ở Final, cả bảy đều có trần thời gian 175. Một hay hai xe tiếp ở đây tính tổng số xe tiếp tế. Cận mới chỉ phục vụ chẩn đoán, chưa dùng để bỏ ứng viên trong thi đấu.

Cận TC2 chỉ đủ loại một ứng viên nếu có bảo đảm thứ tự TC1 và điểm sàn tương ứng của ứng viên khác trong cùng điều kiện. Lịch dự báo với giả định tải chưa biết không cho bảo đảm này. Trên map mới nên dùng để ưu tiên ngân sách và có phương án dự phòng khi thời gian tính cận vượt hạn.

## Kiểm tra động học bổ sung

Chương trình (`tiny.py`) dùng simulate_day của hexjp, thử 36 bài tổng hợp hai xe trên lưới 2×3, 2 hoặc 3 ngày. Liệt kê mọi lệnh di chuyển và chờ một bước, tương đương mọi chuỗi chờ dài. Giữ TC2 lớn nhất khi vị trí, xăng và cả hai tải đường gần nhất trùng nhau. Có địa hình đồng bằng, đường, núi, ao, trùng nhãn, kho một suất, không tiếp tế và đổi vị trí xe tiếp tế. Kiểm từng chặng trong ngày bằng cận thời gian, thêm cận xăng khi không tiếp tế, rồi kiểm tổng cuối. Kết quả (`tiny.txt`) gồm 30.486 chuyển trạng thái hợp lệ, 11.232 chuyển trong sáng có traffic, 13.182 lần hết xăng bị bác. Không gặp phản ví dụ. 22/36 trường hợp trần bằng tối ưu. Đây là kiểm thử lưới nhỏ ngoài kích thước thi với simulator Python, tách biệt với kiểm replay BTC của benchmark. 15 mốc F3ASC một tiếp tế cũng đều nằm dưới hoặc bằng trần thời gian mới.


Các đường dẫn tương đối ở dạng mã trong bản ghi lịch sử tham chiếu workspace nghiên cứu gốc.
