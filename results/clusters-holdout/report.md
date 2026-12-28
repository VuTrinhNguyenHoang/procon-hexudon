# Kiểm tra CE trên seed mới ở Final

ALIVU, mỗi bên 20 luồng, 60 giây/ngày × 7 ngày. Xe tiếp tế số 5. Mỗi dòng gồm hai trận riêng với HZ. Cùng seed HZ vẫn có thể cho kết quả khác do traffic và tìm kiếm đa luồng. Giữ nguyên binary của đợt 911–914, kể cả cách ghi công theo thứ tự xe trong CE.

BTC đã kiểm 8 replay, 112 lượt đội. Lâu nhất 59.007 giây. TC1 cuối trận đều bằng 25. Các ô điểm ghi TC2/TC3.

| ORBIT / HZ | MA | HZ gặp MA | CE | HZ gặp CE | Δ TC2 | Δ TC3 |
|---|---|---|---|---|---:|---:|
| 921 / 1921 | 160/169 | 153/160 | 160/166 | 152/165 | +0 | -3 |
| 922 / 1922 | 158/172 | 145/152 | 157/173 | 155/171 | -1 | +1 |
| 923 / 1923 | 159/175 | 156/169 | 159/171 | 151/164 | +0 | -4 |
| 924 / 1924 | 156/169 | 152/167 | 160/166 | 155/172 | +4 | -3 |

| Seed | Bản | TC2 TB | TC3 TB | TC2 hơn HZ TB | Thắng / hòa / thua HZ |
|---|---|---:|---:|---:|---|
| 921–924 | MA | 158.250 | 171.250 | 6.750 | 4 / 0 / 0 |
| 921–924 | CE | 159.000 | 169.000 | 5.750 | 4 / 0 / 0 |
| 911–914 | MA | 158.000 | 165.000 | 4.500 | 4 / 0 / 0 |
| 911–914 | CE | 159.750 | 172.000 | 3.750 | 3 / 0 / 1 |
| Cả hai đợt | MA | 158.125 | 168.125 | 5.625 | 8 / 0 / 0 |
| Cả hai đợt | CE | 159.375 | 170.500 | 4.750 | 7 / 0 / 1 |

Đợt 911–914 dùng để chọn CE từ nhiều bản. Chỉ 921–924 là mẫu kiểm tra độc lập với bước chọn này. Bốn cặp chưa đủ để tách biến động giữa seed và biến động do lập lịch luồng.

| TC2 TB theo ngày | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| MA | 24 | 23.75 | 21 | 22.5 | 20.75 | 21.25 | 25 |
| CE | 24 | 24 | 21.25 | 22.25 | 21 | 21.5 | 25 |

## Diễn giải

CE hơn tổng cộng 3 TC2 trong bốn cặp. Riêng seed 924 đem lại +4. Ba cặp còn lại có tổng −1 và MA xếp trên cả ba theo thứ tự TC1, TC2, TC3. Hai bản đều thắng HZ cả bốn trận. HZ đạt trung bình 153,25 khi gặp CE và 151,5 khi gặp MA. Chưa thể quy chênh lệch đó cho traffic vì lịch luồng cũng thay đổi.

Cả tám trận đều đạt 25 TC2 ngày 7. Trong 131 lượt thiếu thương hiệu tính theo từng ngày của ORBIT, 129 lượt thuộc thương hiệu chỉ có một điểm bán trên bản đồ. Khi đo giới hạn sinh và chọn nghiệm ngày 6, nên lưu danh sách điểm bán duy nhất bị bỏ qua và chi phí chèn vào lịch toàn đội. Chỉ tính cải thiện sau khi mô phỏng lại. Đây là gợi ý chẩn đoán, chưa phải bằng chứng rằng có thể chèn được.

Đối chiếu thứ tự xe với thứ tự thời gian trên 56 lịch ORBIT đã nộp cho thấy một trường hợp khác biệt ở MA ngày 3 seed 921, không đổi điểm đội. Phép kiểm này không bao phủ các lịch nội bộ bị loại. Giữ MA mặc định và dùng CE làm ứng viên đối chứng.
