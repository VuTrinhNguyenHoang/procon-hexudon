# Engine C++

| Thư mục | Engine | Dùng ở đâu |
|---|---|---|
| `hexa4u/` | HEXA4U: ALNS lập kế hoạch một ngày, nhìn cửa sổ 2 ngày | ứng viên của horizon, dự báo đối thủ, phương án dự phòng |
| `hexa5/` | HEXA5: bản sao của HEXA4U với cách tính ngân sách xăng riêng | chơi thử cả trận khi chọn đội hình |
| `m3/` | M3: SA trên lộ trình xe tuần tra và điểm hẹn xe tiếp | dự báo đối thủ |

`bash engines/build.sh` build cả ba vào `engines/bin/` bằng `g++ -O3 -std=c++17 -pthread -DNDEBUG`, và chỉ build lại khi mã nguồn mới hơn file chạy.

Mã nguồn giữ nguyên như gói `hexthi` ngày 15/12/2026. Ba file chạy build ra trùng từng byte với file của gói đó (cùng md5).

Giao tiếp:
- **HEXA4U và HEXA5:** input dạng text trên stdin (xem `hexjp/engines.py: build_input`). Engine in ra các khối `RESULT … END`; khối hoàn chỉnh cuối cùng là đáp án.
- **M3:** `m3 day --input in.json --output out.json --time S --threads T --seed X`.

Giấy phép: `hexa4u/` và `hexa5/` thuộc HEXUDON CLI contributors, giấy phép MIT (`LICENSE-hexa`). `m3/` là mã của đội.
