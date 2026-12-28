# D2 · Phát lại Final Nhật Bản

**[Mở trình xem](index.html)** bằng Chrome hoặc Edge. Chỉ cần chép một tệp `index.html` để xem ngoại tuyến. Nếu trình đọc Markdown hiện mã HTML, mở tệp từ thư mục bằng trình duyệt. Không cần chạy server, cài Python hay nhập token BTC để xem.

![Ngày 4 trận Final seed 901 tại tick 54](preview.jpg)

Chọn **Thuật toán** để mở [D3 · 28 bước tìm kiếm](D3.md). Khi phát, xe di chuyển giữa hai ô theo thời gian rời ô nguồn, kể cả khi mất nhiều tick. Điểm và xăng cập nhật theo tick. Tạm dừng hoặc tua để đọc vị trí đúng theo luật. Bật giảm chuyển động trong hệ điều hành để bỏ nội suy.

[Xem video giới thiệu 97 giây](demo.mp4)

## Hai tình huống để trình bày

- **Seed 901, ngày 4, tick 54** là điểm mở mặc định. Hai đội đang cùng có xe ở ô 187. Chọn xe ở bảng bên phải để theo toàn bộ tuyến. Tới cuối ngày bằng End để thấy MA chỉ lấy 21 nhãn trong khi Horizon đạt 24. Chọn lần lượt nhãn 15, 20, 21 và 23 để định vị các quán MA bỏ lỡ.
- **Seed 906, ngày 1 rồi ngày 2**. Bấm cột ngày 1 để xem ORBIT thiếu nhãn 21, kém một TC2. Bấm ngày 2 dưới bản đồ rồi phát. Cuối ngày 2 ORBIT dẫn một TC2. So với [phân tích Race trong D1](../D1/04-race.md). Replay chỉ có lịch đã gửi, không hiển thị các lịch solver từ chối.

Có thể thêm `#seed=906&day=1&tick=0` hoặc `#seed=901&day=4&tick=80` vào cuối địa chỉ tệp rồi tải lại. Ngày từ 1 đến 7. Tick 0 là trạng thái trước khi hành động.

## Điều khiển

| Thao tác | Tác dụng |
|---|---|
| Space, nút phát, 0.5× tới 8× | Phát liên tục, tự chuyển ngày. 1× tương ứng 2 tick/giây, không phải tốc độ chạy optimizer |
| ← →, Home, End, thanh trượt | Tua một tick, về đầu hoặc cuối ngày, chọn tick cụ thể |
| Ngày dưới bản đồ / cặp thanh bên trái | Tới đầu ngày / tới cuối ngày |
| ORBIT, Horizon, Tuyến, Traffic trên bản đồ | Bật tắt lớp hiển thị. Tắt lớp không thay đổi mô phỏng |
| Chọn đội ở bảng xe | Đổi đội theo dõi xăng, nhãn trong ngày, danh sách sự kiện và vạch nạp xăng |
| Bấm xe hoặc hàng xe | Tập trung một xe. Nét liền là đường đã đi, nét đứt là phần còn lại **của lệnh đã biết**. Bấm lại hàng xe hoặc Esc để bỏ chọn |
| Nhãn 0–24 | Tô sáng toàn bộ quán cùng nhãn. Chấm xanh và đỏ dưới quán là lượt ghé có suất của từng đội trong ngày |
| Sự kiện | Liệt kê cả ngày theo tick, kể cả phần chưa phát. Bấm một dòng để dừng đúng lúc nhận suất hoặc nạp thêm xăng |
| Rê chuột, chạm ô | Xem mã ô, chi phí rời ô, xe, tồn kho đầu ngày và số suất đã lấy theo đội |
| Con lăn, +, −, kéo, nút phần trăm | Phóng, thu, di chuyển, đặt lại khung bản đồ |

Xe tuần tra hiện xăng còn lại trên 100. Chấm vàng trên xe báo dưới 15 xăng, là ngưỡng hiển thị. Xe 5 có đầu vuông không tiêu thụ xăng, dùng ký hiệu ∞ trên bảng. Viền vàng lóe ở tick nạp. Khi chưa chọn xe, chỉ vẽ 14 tick gần nhất để tránh rối. Xe và quán có thể che nhau ở tỷ lệ nhỏ. Xem chi tiết ô để kiểm tra. Đường bận hoặc tắc là trạng thái thật buổi sáng và giữ nguyên suốt ngày.

## Tạo lại và kiểm thử

Chạy từ gốc repo với Python 3.10 trở lên. Không cần build binary C++.

```bash
python3 -B docs/visualize/build.py
python3 -B docs/visualize/build.py --check
```

[build.py](build.py) đọc [hai replay](../../results/multi-anchor) qua cấu hình [Final](../../reference/maps/final.json), giải mã từng lệnh thành vị trí, xăng, suất và tiếp tế theo tick. Trước tick cuối của một bước dài, xe vẫn ở ô nguồn. Với mỗi tiền tố, chương trình thay phần đang đi dở bằng chờ tại nguồn cho đủ số tick đã qua và so với [simulate_day](../../reference/hexjp/rules.py). Kiểm cả vị trí, nhiên liệu, nhãn, suất, tải đường, quan sát đầu ngày và điểm tích lũy. Hai trận có 1.056 tick thi đấu, tức 2.112 phép kiểm tiền tố của đội, chưa tính tick 0. `--quick` chỉ kiểm ở cuối ngày. `--check` yêu cầu bản HTML có sẵn trùng bản dựng mới.

Giao diện được ghép từ [layout.html](layout.html), [style.css](style.css) và [viewer.js](viewer.js). Chỉnh tệp nguồn rồi chạy lại build, tránh sửa tay bản xuất. Khi mở trang, JavaScript tự đối chiếu 28 bộ ba điểm cuối ngày với replay.

Bài kiểm giao diện [test_browser.py](test_browser.py) cần Playwright Python và Chromium cài riêng. Dùng `python3 docs/visualize/test_browser.py`. Nếu cần, đặt `CHROMIUM_PATH` tới Chromium có sẵn. Biến tùy chọn `PREVIEW` nhận đường dẫn ảnh JPEG. Kiểm thử không gửi lệnh thi hay khởi động benchmark.

[Trở về D1](../D1/README.md) · [Kế hoạch D1–D5](../PLAN.md)
