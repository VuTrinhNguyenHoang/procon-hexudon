# Từ một buổi sáng tới quyết định cả trận

[▶ Video giới thiệu ORBIT](video/orbit-readme.mp4) · [Báo cáo D5](pdf/ORBIT-D5.pdf) · [Bản in slide](pdf/ORBIT-Slides-Print.pdf)

[▶ Mở ORBIT · Trận đấu và thuật toán](visualize/index.html) · [Phát lại D2](visualize/README.md) · [28 bước tìm kiếm D3](visualize/D3.md) · [Slide D4](slides/ORBIT-D4.pdf) · [Lời thuyết trình](slides/README.md)

[Báo cáo kỹ thuật D1](D1/README.md) · [Kế hoạch D1–D5](PLAN.md) · [Bảng thực nghiệm](D1/data.md)

Bắt đầu với [trận 906](../results/multi-anchor/906.json). Trong replay, đội 0 là MA và đội 1 là Horizon. Mỗi phần tử của `days` chứa quan sát trước ngày, lệnh hai đội, thời gian tính và điểm tích lũy sau ngày đó.

## Đọc mã theo luồng dữ liệu

1. [main.cpp](../src/main.cpp) nhận yêu cầu select và plan. [MA.json](../configs/MA.json) xác định các nhánh được bật. Benchmark cố định xe tiếp tế số 5 để tách ảnh hưởng chọn đội.
2. [forecast.cpp](../src/forecast.cpp) dự báo tải. [planner.cpp](../src/planner.cpp) tìm lịch, [anchors.hpp](../src/anchors.hpp) giữ tối đa 20 chuỗi, tối đa hai chuỗi chung lệnh ngày đầu.
3. [window_plan.inc](../src/window_plan.inc) dành khoảng 30% ngân sách cho Anchor ở ngày còn tương lai. Với 20 luồng, lấy tối đa năm lịch gốc từ AnchorBank, ưu tiên đa dạng lệnh đầu. Có thể bổ sung lịch mang sang. Phân worker theo lịch và thử cải thiện cả phần tương lai bằng [chain.cpp](../src/chain.cpp) và [relay.inc](../src/relay.inc).
4. Race so sánh các ứng viên trên các kịch bản tải dùng chung. Solver gửi lệnh hôm nay. Sáng hôm sau, vị trí, xăng và traffic thực giúp sửa lịch còn lại. Ngày cuối không còn tương lai để rollout.
5. [match.py](../reference/hexjp/match.py) cập nhật đồng thời sau khi nhận đủ lệnh. Nếu Bᵈ là tập nhãn đã phục vụ ngày d, TC1 là số phần tử trong hợp các Bᵈ, TC2 là tổng kích thước từng Bᵈ, TC3 là tổng suất. So sánh theo thứ tự TC1, TC2, TC3. Một nhãn lặp vào ngày khác vẫn tăng TC2.

## Tài liệu trình bày

| Thư mục | Nội dung |
|---|---|
| slides/ | Bài toán, ràng buộc xăng, một lượt search, quyết định nhiều ngày, đối chứng |
| pdf/ | Thuyết minh toán và giả mã, giao thức đo, giới hạn suy luận từ tám seed |
| visualize/ | Đọc replay 906, chuyển ngày và bật tắt lớp xe, xăng, traffic. Đặt cạnh trận thua 901 |
| video/ | Dùng lại hình từ replay và slide, giải thích một quyết định rồi đối chiếu điểm cuối |

Replay lưu những lệnh thực thi. Muốn minh họa các lịch bị loại bên trong search cần thêm dữ liệu truy vết hoặc ghi rõ là sơ đồ minh họa.
