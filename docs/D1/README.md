# ORBIT Multi-Anchor · Tại sao lại chọn lịch 157 khi đã có lịch 158?

**Báo cáo kỹ thuật D1 · HEXUDON · Cấu hình Nhật**
Phiên bản phân tích [MA](../../configs/MA.json) tại `f36ad9f`. Mã C++ trong [src](../../src) là nguồn quyết định khi các ghi chú thí nghiệm cũ khác nhau.

Sáng đầu trận Final seed 906, ORBIT tìm được lịch dự kiến đạt 158 điểm TC2. Nó gửi lệnh thuộc một lịch khác chỉ đạt 157 trong cùng dự báo. Nếu chỉ tối đa hóa điểm dự phóng tốt nhất, đây có vẻ là lỗi. Nhưng chỉ lệnh hôm nay được khóa. Ngày mai, đường có thể đông hơn dự kiến và toàn bộ phần đuôi được phép tìm lại. Khi giữ nguyên lệnh đầu và cho mỗi phương án cùng cơ hội sửa đuôi, lịch 157 có lợi thế 3 TC2 trung bình trên các mẫu dùng để xếp hạng. [Chương 4](04-race.md) tính lại từng số.

Trận đó kết thúc **161–156**. Điểm thật của phương án bị loại vẫn chưa biết. Chính khoảng cách giữa ba đại lượng *điểm lịch dự kiến*, *giá trị của lệnh đầu khi được sửa phần sau* và *điểm trận thật* là lý do cần đọc cả thuật toán lẫn thực nghiệm.

## Lộ trình đọc

| Chương | Câu hỏi | Điểm vào mã |
|---|---|---|
| [1. Mô hình và luật](01-model.md) | Một lệnh hợp lệ là gì, một suất khác một nhãn ra sao? | [core.cpp](../../src/core.cpp) |
| [2. Từ chọn xe tới Anchor](02-anchor.md) | Từ 29 đội hình đến vài lịch toàn trận bằng cách nào? | [planner.cpp](../../src/planner.cpp), [search.cpp](../../src/search.cpp) |
| [3. Tối ưu lịch toàn đội](03-chain.md) | Làm sao thử hàng triệu sửa đổi mà không mô phỏng lại mọi thứ? | [chain.cpp](../../src/chain.cpp), [relay.inc](../../src/relay.inc) |
| [4. Traffic, Race và đồng hồ](04-race.md) | Khi nào nên từ bỏ lịch có điểm cao nhất? | [forecast.cpp](../../src/forecast.cpp), [window_plan.inc](../../src/window_plan.inc) |
| [5. Kiểm chứng và thực nghiệm](05-evidence.md) | MA tốt hơn ở đâu, kết luận nào còn thiếu đối chứng? | [Runner](../../benchmark/final.py), [bảng tái tính](data.md) |
| [6. Hướng dẫn triển khai](06-code.md) | Lần theo một request, kiểm lỗi, thay một trọng số thế nào? | [main.cpp](../../src/main.cpp), [live.py](../../live.py) |

## Toàn bộ thuật toán trong một hình

```mermaid
flowchart TD
  A["Chọn đội hoặc nhận đội cố định"] --> B["Quan sát sáng ngày d"]
  B --> C["Ước lượng tải và sửa lịch hôm qua"]
  C --> D{"Còn ngày mai?"}
  D -->|Có| E["Anchor · Beam qua ngày, tìm kiếm cục bộ, rollout"]
  E --> F["AnchorBank · nhiều lịch khởi tạo"]
  D -->|Không| G["Beam ngày cuối"]
  F --> H["Chain · SA toàn đội trên các ngày còn lại"]
  G --> H
  H --> I{"Có nhiều đội và còn ngày mai?"}
  I -->|Có| J["Race · khóa hôm nay, tối ưu lại đuôi"]
  I -->|Không| K["Lịch tốt nhất"]
  J --> L["Kiểm lệnh hôm nay, gửi, giữ đuôi"]
  K --> L
  L -->|Còn ngày| B
```

Sơ đồ mô tả đường chạy thường gặp. Khi thiếu giờ, thiếu nghiệm hoặc thiếu mẫu, solver dùng các nhánh dự phòng mô tả ở chương 4.

## Ba điều dễ đọc nhầm

1. Beam ở trong Anchor, beam ngoài cửa sổ và beam xây lộ trình một xe có ba vai trò khác nhau. `width=12` không đặt độ rộng cho tất cả.
2. Có hai vòng SA khác nhau. Bộ chọn operator thích nghi của `search.cpp` không điều khiển trực tiếp phân phối operator trong `chain.cpp`.
3. MA trao đổi lịch ở ranh giới các vòng. Cờ `matchElite` mặc định tắt. Không nên dùng thuật ngữ Elite để ngụ ý bản ME đang chạy.
