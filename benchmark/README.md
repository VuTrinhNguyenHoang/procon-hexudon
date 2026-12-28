# Đối chứng MA với Horizon trên Final

## Đọc lại kết quả đã lưu

Từ gốc repo chạy `python3 benchmark/final.py verify`. Với mỗi seed 901–908, runner dựng lại map và hai đội, kiểm quan sát buổi sáng, giới hạn thời gian đã ghi, mô phỏng lệnh rồi đối chiếu điểm của cả hai đội sau mỗi ngày và [CSV](../results/multi-anchor/scores.csv). Đây là kiểm tra bằng simulator Python cục bộ. [Báo cáo lịch sử](../results/multi-anchor/report.md) ghi riêng kết quả kiểm bằng BTC.

MA thắng 7/8, TC2 trung bình 158,125. Seed 901 thua 157–158. Seed 906 thắng 161–156. Tất cả đều dùng xe tiếp tế ở vị trí thứ 5 cho cả hai bên. Không dùng kết quả này để đánh giá bộ tự chọn xe. Xem riêng [Fleet](../results/fleet/report.md) và [Fleet V2](../results/fleet-v2/report.md).

## Chạy mới khi cần

Chỉ chạy một lệnh thi đấu tại một thời điểm. Dùng Linux với đúng 20 CPU logic khả dụng. Nếu máy lớn hơn có thể dùng taskset để giới hạn vào 20 CPU hợp lệ. Runner build engine Horizon trước khi tính giờ. Chạy từ gốc repo.

```bash
make
python3 benchmark/final.py smoke --seed 901
python3 benchmark/final.py play --seed 901
```

Smoke là 12 giây mỗi bên mỗi ngày. Play là 60 giây mỗi bên mỗi ngày, 7 ngày. Cả hai nhận trạng thái buổi sáng giống nhau theo góc nhìn riêng rồi lần lượt dùng toàn bộ 20 luồng. Mỗi trận đầy đủ mất khoảng 14 phút cộng thời gian chuẩn bị. Hai bên cùng seed theo thí nghiệm gốc. MA chạy trước ở seed 901, 903, 906 và 908. Bước chọn xe bị bỏ qua. Cờ `fuel=False` áp dụng cho Horizon.

Để chạy cả bộ từ đầu, dùng lệnh dưới thay cho lệnh play đơn lẻ.

```bash
for seed in {901..908}; do
  python3 benchmark/final.py play --seed "$seed" || break
done
```

Mỗi trận ghi vào `runs/<mode>/<seed>/`. Không ghi đè thư mục có sẵn. Chỉ nhận kết quả khi có `verified.json`. Xem `inputs.json` để đối chiếu SHA, `replay.json` để đọc lệnh và điểm, `orbit/orbit.log` và `hz/day*.log` để kiểm worker. Số vòng tìm kiếm phụ thuộc CPU và đồng hồ thực nên chạy lại cùng seed có thể khác điểm.
