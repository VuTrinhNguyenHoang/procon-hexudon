[D1](README.md) / 6 · Thực hành

# Lần theo một trận từ JSON đến lệnh của từng xe

## 6.1 Cài và kiểm tra mà không thi đấu

Dùng Ubuntu hoặc WSL, Python 3.10 trở lên, GNU Make và g++ có C++20. Trên máy chưa có công cụ có thể cài `sudo apt install build-essential python3`. Chạy từ thư mục chứa [Makefile](../../Makefile).

```bash
make
sha256sum build/orbit configs/MA.json
python3 -B benchmark/final.py verify
python3 -B docs/D1/crosscheck.py
python3 -B docs/D1/analyze.py
git diff -- docs/D1/data.md
```

Kỳ vọng tám cặp điểm, `OK: 56 days, 112 team-days` và bảng không đổi. So SHA với [README gốc](../../README.md) nếu dùng cùng môi trường ALIVU. `analyze.py` ghi lại [data.md](data.md), chạy với Python thông thường để giữ các assertion. `make test` kiểm thêm AnchorBank và HTTP giả lập. Không cần token để chạy các bước trên.

[benchmark/README.md](../../benchmark/README.md) hướng dẫn khởi chạy trận mới khi có nhu cầu. Không dùng kết quả smoke 12 giây để xếp hạng. Runner kiểm 20 CPU logic. `live.py` dùng số CPU khả dụng, có khoảng trừ dành cho việc gửi HTTP. Đây là hai đường chạy riêng.

## 6.2 Giao thức của tiến trình

[main](../../src/main.cpp#L128) duy trì một `Pool` và một `Planner` trong suốt trận. Một dòng JSON vào, một dòng JSON ra. Ghi log ở stderr. Với các pha select và plan, khung yêu cầu có `protocolVersion`, `requestId`, `phase`, `timeLimitMs`. Trả về `requestId` và `answer`. Dùng giao thức nội bộ này giữa Python và C++, không gửi nguyên dạng lên BTC.

| Pha | Dữ liệu chính | Thao tác |
|---|---|---|
| select | `problem` gồm map, xe, quán, giờ, ngưỡng | `readGame → Planner::select`, trả vector loại xe |
| plan | `state`, `previousAccepted`, tùy chọn `proposals` | `readState → Planner::plan → planWindow`, trả mảng lệnh theo xe |
| simulate | `problem`, `state` của đội đầu gồm các đội khác, `plans` | `check → simulate`, trả valid, kết quả từng đội và traffic, không yêu cầu select |

Khi benchmark cố định, [FixedOrbit](../../benchmark/final.py) vẫn gọi select với 1 ms để tạo planner rồi bỏ kết quả. Loại xe thật đến từ quan sát sáng. Không khởi tạo lại tiến trình mỗi ngày vì sẽ mất dự báo và lịch đang mang sang.

[Client HTTP](../../live.py#L205) dùng [OpenAPI](../../btc/openapi.json). `PROCON_TOKEN` chỉ dùng ở adapter. `DAY_RESERVE=1.1` giây và `SEND_GUARD=0.4` giây trong [client.py](../../btc/hexjp/client.py) tách hạn tính và gửi. Nếu không lấy được lệnh có thể gửi chờ, lưu revision và replay. Khi kiểm log cần phân biệt lệnh đề xuất và lệnh thực sự chấp nhận.

## 6.3 Bài thực hành · chỉ phát lại ngày đầu

Từ gốc repo, đoạn dưới đọc nguyên lệnh từ seed 906. Không gọi optimizer. Ngày đầu tải trước bằng 0. Với ngày khác cần truyền mảng `prev` chứa tổng tải ngày trước để so traffic đúng.

```python
from pathlib import Path
import json
import subprocess
import sys

sys.path.insert(0, "benchmark")
from final import configuration, spec

cfg, game, kinds = configuration(spec(906))
match = json.loads(Path("results/multi-anchor/906.json").read_text())
day = match["days"][0]
req = dict(phase="simulate", problem=cfg,
           state=day["obs"][0], plans=day["plans"])
raw = subprocess.check_output(
    ["build/orbit", "--threads", "1"],
    input=json.dumps(req) + "\n", text=True)
result = json.loads(raw)
assert result["valid"]
for team in result["results"]:
    print(len(team["brands"]), team["servings"], team["fuel"])
assert [len(x["brands"]) for x in result["results"]] == [24, 25]
assert result["traffic"].count(1) == 93
assert result["traffic"].count(2) == 14
```

[crosscheck.py](crosscheck.py) mở rộng ví dụ này cho tất cả ngày. Phía Python, `Match.advance` nhận cả hai lệnh, trả trạng thái và tổng hợp tải. Phía C++, `simulate` nhận đúng snapshot trước chuyển. So kết quả trước khi dùng trong báo cáo. Tải thật đã biết chỉ phục vụ kiểm tra offline, không đưa vào lúc search.

## 6.4 Trình tự đọc hàm và bất biến

| Dừng ở đâu | Kiểm tra gì | Nếu sai, xem tiếp |
|---|---|---|
| [readGame](../../src/core.cpp#L63) | Đúng 32×32, 7 xe, 32 quán, ngưỡng 1 và 2 | Chuyển đổi JSON trong `problem` của runner |
| [simulate](../../src/core.cpp#L180) | Mỗi xe đủ tick, xăng hợp lệ, mỗi cặp xe–quán chỉ tính một lần | Ô nguồn và thứ tự trừ xăng, nạp, tính tải |
| [plan](../../src/planner.cpp#L364) | Không cộng điểm hai lần khi gọi lại cùng ngày | `before`, `history`, `previousAccepted` |
| [anchor](../../src/window_plan.inc#L220) | Lịch đủ ngày và hợp lệ khi mô phỏng lại | Bản sao `other`, `anchorPaths`, `carry` |
| [Chain::load](../../src/chain.cpp#L840) | Lịch ngắn khôi phục lệnh, nếu không thì chuyển exact | `traceCells`, `import`, `exact` |
| [evaluate](../../src/chain.cpp#L268) | Trạng thái sau nhận và hoàn tác đúng khi đổi xe tiếp tế | `fresh`, `redone`, `loadUndo`, `flips` |
| [chains](../../src/window_plan.inc#L599) | Bộ ba worker đúng bằng mô phỏng toàn chuỗi | `chain mismatch`, `failed` và log từng vòng |
| [race](../../src/window_plan.inc#L524) | Chỉ so khối đủ, không so nhầm ID qua ngày | `wtrial` và `wrace` |
| [planWindow](../../src/window_plan.inc#L742) | Gửi đúng ngày đầu, phát lại toàn bộ đuôi cho cùng trạng thái cuối | `sameMorning`, `carryStates`, `forecast.own` |

### Kiểm thử sâu khi sửa C++

```bash
make build/check
build/check reference/maps/*.json
```

[tests/chain.cpp](../../tests/chain.cpp) dùng kế hoạch chờ làm mốc, thay số đội, hành vi tiếp tế và ngày bắt đầu. Mỗi map có 6 tình huống × 2 lượt. Tổng 180 trường hợp nếu cấp đủ 15 map. Khi soạn D1, cả 180 trường hợp đều qua trên ALIVU. Kiểm lệnh hợp lệ, bộ ba khớp khi phát lại và không kém mốc đầu vào. Target bật sanitizer và `ORBIT_CHECK_SEARCH`. Đo hiệu suất bằng bản biên dịch tối ưu.

## 6.5 Trọng số thực sự đến từ đâu?

Đọc theo thứ tự [Options](../../src/planner.hpp), [SearchOptions](../../src/search.hpp), [WindowOptions](../../src/window.hpp), [ChainOptions](../../src/chain.hpp), sau đó [options](../../src/main.cpp#L62), [MA.json](../../configs/MA.json) và các thay đổi cục bộ. Một số tham số tồn tại nhiều giá trị ở các lớp khác nhau.

| Nhóm | Ví dụ | Diễn giải đúng |
|---|---|---|
| Luật | Ngưỡng traffic, số tick, tồn kho | Dữ liệu map, không tune |
| Cấu hình MA | novelty 65, stranded 1.03, width 12 | Cố định lúc chạy, có thể bị nhánh con thay |
| Mặc định C++ được dùng | chainLearn 0.03, margin 1, ruin 15, rounds 2 | Truyền từ WindowOptions vào chainOptions, không lấy nguyên mặc định struct cuối |
| Thay theo worker | Hệ số nhiệt, relay, serving 0.2 | Đa dạng cách đi qua cùng không gian nghiệm |
| Cập nhật theo trải nghiệm | Lỗi traffic, thưởng operator, giá nhãn thiếu | Thay trong phạm vi lịch sử của đối tượng cụ thể |
| Có điều kiện | F3, coverageBound, MatchElite | Phải xem điều kiện gọi và log hoạt động |

Không tìm thấy bằng chứng trong snapshot này về quy trình tối ưu toàn cục cho mọi hằng số. Có thể giải thích **tỷ lệ đánh đổi** từ công thức. Chẳng hạn ở $\beta=0.02$, 50 suất tương đương một đơn vị dẫn hướng, còn $\beta=0.2$ chỉ cần 5 suất. Không thể suy ra 0.02 là hệ số tốt nhất. Muốn kiểm từng tham số, sao chép cấu hình, đổi duy nhất khóa đó, xác nhận đường code thật sự chạy, giữ ngân sách và tập đối chứng rồi lặp nhiều seed. Tránh sửa trực tiếp bản mốc.

## 6.6 Ghi chú về dữ liệu và kiểm tra lại

[Traces](traces) là các dòng chọn lọc từ `orbit/runs/multi-anchor/<seed>/MA/final/orbit/orbit.log` trong workspace cũ. Giữ `mixture`, `rival samples`, `rollout candidate`, `wanchor`, `wcarry`, `wchain round/total`, `wtrial`, `wrace` và `window day` theo thứ tự gốc. Ghép chúng với JSON theo seed, ngày và các mốc trong log. Không có toàn bộ lịch bị loại nên chỉ có thể kiểm phép xếp hạng từ điểm in ra. [analyze.py](analyze.py) còn kiểm hai khóa Race của ngày đầu seed 906.

Các gói nguồn Akashi dùng làm tài liệu tham khảo trình bày nằm ngoài repo độc lập. Các con số, ví dụ lệnh và công thức MA bám theo snapshot của dự án này. Khi đọc log, `window day iter` là bộ đếm cửa sổ, còn `wchain total iter` là bộ đếm chính của Chain. Giá trị 0 ở dòng đầu không có nghĩa solver không tìm kiếm.

[Quay lại mục lục](README.md) · [Kế hoạch các phần tiếp theo](../PLAN.md)
