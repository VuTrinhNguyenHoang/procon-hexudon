# ORBIT

**A parallel heuristic solver for PROCON HEXUDON, developed by IUH Brainiac.**

## 🎬 Video giới thiệu

<!-- video-start -->

https://github.com/user-attachments/assets/97d71e19-9d84-4f3a-8db5-c5e364d5575e

<!-- video-end -->

[📥 Download Full HD Video](https://github.com/VuTrinhNguyenHoang/procon-hexudon/releases/download/v1.0.0/orbit.mp4)

[Slide](docs/slides/ORBIT-D4.pdf) · [Báo cáo kỹ thuật](docs/pdf/ORBIT-D5.pdf) · [Visualizer](docs/visualize/README.md) · [Hướng dẫn benchmark](benchmark/README.md)

## ORBIT tìm lộ trình như thế nào?

Mỗi sáng, ORBIT tìm lịch cho cả đội đến cuối trận rồi gửi lệnh của ngày hiện tại. Phiên bản Multi-Anchor giữ nhiều lịch khởi đầu, phân chúng cho các luồng tìm kiếm và so sánh các lệnh đầu dưới cùng các kịch bản giao thông.

1. **Tạo lịch**. Beam Search giữ nhiều cách phân công xe. Xem [Anchor](docs/D1/02-anchor.md).
2. **Sửa lịch**. Chain đổi tuyến, thay điểm ghé và điều chỉnh cuộc hẹn tiếp tế. Xem [15 phép sửa và quy tắc nhận bước](docs/D1/03-chain.md).
3. **Chọn lệnh**. Race giữ nguyên lệnh hôm nay và cho phép tối ưu lại các ngày sau. Xem [ví dụ hai lịch dự báo 157 và 158 TC2](docs/D1/04-race.md).

## Xem một trận

Tải [index.html](docs/visualize/index.html) bằng **Download raw file** rồi mở bằng trình duyệt. Tệp chạy ngoại tuyến. Trong mục **Trận đấu**, chọn seed 901, ngày 4 để xem hai đội di chuyển. Trong mục **Thuật toán**, chọn seed 906, ngày 1, Rollout & Race để thử thay đổi mẫu. [Hướng dẫn 28 bước](docs/visualize/D3.md).

## Cấu trúc repository

| Thư mục hoặc tệp | Nội dung |
|---|---|
| [src/](src/) | Solver C++20. Bắt đầu từ [main.cpp](src/main.cpp), sau đó xem [window_plan.inc](src/window_plan.inc), [chain.cpp](src/chain.cpp) và [forecast.cpp](src/forecast.cpp). |
| [include/](include/) và [configs/](configs/) | Bộ đọc JSON và [cấu hình Multi-Anchor](configs/MA.json). |
| [live.py](live.py) và [btc/](btc/) | Client HTTP, quy tắc mô phỏng và [đặc tả OpenAPI](btc/openapi.json). |
| [reference/](reference/) | Horizon, các engine đối chứng và [15 bản đồ Nhật](reference/maps/). |
| [benchmark/](benchmark/) và [tests/](tests/) | Chạy trận mới, xác minh replay và kiểm tra lỗi kết nối. |
| [results/](results/) | [32 trận đối chứng](results/multi-anchor/report.md), tám replay của MA, [thử nghiệm đội hình](results/fleet/report.md) và [Fleet V2](results/fleet-v2/report.md). |
| [docs/](docs/README.md) | [Mô hình và giải thuật](docs/D1/README.md), [số liệu](docs/D1/data.md), [slide](docs/slides/README.md), [bản in](docs/pdf/README.md), [video](docs/video/README.md) và Visualizer. |
| [tools/package.py](tools/package.py) | Đóng gói riêng solver và client bằng `python3 tools/package.py ORBIT.zip`. |

## Đọc kết quả

Trên bản đồ Final với xe tiếp tế số 5, MA thắng Horizon 7 trong 8 trận, hơn trung bình 4,125 TC2. Mỗi bên có 20 luồng và 60 giây mỗi ngày. [Phân tích thực nghiệm](docs/D1/05-evidence.md) giải thích phạm vi của kết quả và đối chiếu hai trận 901 và 906.

## Chạy từ thư mục gốc repo

Linux hoặc Ubuntu WSL, Python 3.10+, GNU Make và g++ hỗ trợ C++20. Không cần pip. Trên Ubuntu có thể cài bằng `sudo apt install build-essential python3`.

```bash
make
python3 benchmark/final.py verify
make test
```

Lệnh đầu tạo `build/orbit`. Lệnh thứ hai phát lại 8 trận đã lưu, không chạy search. Lệnh cuối kiểm thêm AnchorBank và 22 tình huống HTTP trên localhost với solver giả. Chạy trận mới theo [giao thức Final](benchmark/README.md).

## Kết nối server

Dùng terminal riêng, đặt URL của server tương thích vào biến BTC_URL. Nhập token kín khi được nhắc. Không lưu token trong Git.

```bash
python3 live.py --help
read -rsp 'Token BTC ' PROCON_TOKEN
PROCON_TOKEN="$PROCON_TOKEN" python3 live.py --url "$BTC_URL" --out runs/live-01 --seed 901
unset PROCON_TOKEN
```

Client dùng CPU khả dụng, tự chọn đội rồi gửi từng ngày. Chỉ dùng `--resume` với đúng thư mục của trận đang diễn ra. Repo không chứa server BTC, khóa truy cập hay các binary đã build.

## Đối chiếu bản dựng

Đối chiếu bản build gốc trên ALIVU bằng `sha256sum build/orbit configs/MA.json`. Khác compiler có thể cho binary khác.

```text
ca961fac8590f30289187a67f622f212138c741c6ea9b135d9527e5e6e959ce7  build/orbit
1cea2c80ef8346fc00686337e0327a128bc09b20a904c1832cb0daeb4f352af4  configs/MA.json
```

Xem [nguồn engine](reference/engines/README.md), [giấy phép HEXA](reference/engines/LICENSE-hexa) và [ghi công BTC](btc/CREDITS.txt). Kiểm tra quyền phân phối của map, code bên thứ ba và tài liệu trước khi công khai.
