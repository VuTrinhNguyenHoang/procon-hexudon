# ORBIT · Lộ trình tài liệu D1–D5

Mốc nguồn `hexudon-2026-ma`, commit `f36ad9f`. Dùng tiếng Việt và giữ tên hàm C++ để người đọc đối chiếu. Không chạy lại benchmark để minh họa khi đã có replay.

| Đợt | Sản phẩm | Tiêu chí hoàn thành |
|---|---|---|
| D1 | [Báo cáo kỹ thuật](D1/README.md) | Mô hình, giả mã, hàm điểm, nguồn trọng số, liên kết code, kết quả tái tính, giới hạn |
| D2 | `visualize/` · Trình xem trận | Chọn 901/906, ngày và tick. Hiện vị trí, xăng, quán, cung ứng, traffic, so hai đội. Đối chiếu 14 điểm cuối ngày với replay |
| D3 | `visualize/` · Giải thích tìm kiếm | Minh họa beam, thay lộ trình, SA, AnchorBank, Race. Tách số liệu log thật khỏi ví dụ dựng. Cho thay nhiệt độ và xem xác suất nhận bước |
| D4 | `slides/` · 25–35 slide | Mỗi slide trả lời một câu hỏi. Bắt đầu từ quyết định 157/158, trình bày luật, nhận xét, cơ chế, bằng chứng, thất bại và giới hạn |
| D5 | `pdf/` · Bản in | Xuất báo cáo và slide. Kiểm font tiếng Việt, công thức, bảng, mục lục, ghi nguồn và phiên bản |

D1 là bản nguồn cho các đợt sau. [D2 đã có trình xem ngoại tuyến](visualize/README.md) cho hai seed 901 và 906. [D3 đã hoàn thành 28 bước](visualize/D3.md), gồm ví dụ tương tác và các vòng tìm kiếm từ log. [D4 có 26 trang và lời thuyết trình](slides/README.md). Bản PDF xem nhanh dùng ảnh từng trang. [D5](pdf/README.md) gồm báo cáo kỹ thuật 31 trang và bản ghi chú 13 trang. Trước khi xuất bản, kiểm quyền phân phối dữ liệu và tài liệu bên thứ ba.

## Cách kể chuyện

Tham khảo bản Markdown Marp ngày 23/09/2026 trong workspace `akashi/src/docs/slide/slide.md`. README Akashi gọi solver là C013. Slide đi từ luật, đặc tính bài toán, trực giác SA đến lời giải. Học cách tách thời gian và nhiên liệu, giải thích leo đồi trước nhiệt độ, dùng ví dụ trước công thức. Không gán cấu trúc solver Akashi cho ORBIT. Dùng dữ liệu MA riêng và đối chiếu trận thắng 906 với trận thua 901.
