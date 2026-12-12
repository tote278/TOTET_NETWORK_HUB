# V0.5 · Ngân sách và số đo · 12/12/2026

## PASS_HARDWARE · MASTER qr1, camera và AI tắt

Mẫu `system/status` lúc uptime 145 s sau boot báo heap nội trống 158.531 B, mức thấp nhất 145.051 B, PSRAM trống 8.140.336 / 8.388.608 B. Lúc 479 s, heap trống 157.611 B, mức thấp nhất 138.263 B. Mẫu riêng từ `vision/usb` cuối lượt có 156.363 B nội trống, khối lớn nhất 77.824 B, host 0, running 0, selected 0, loaded 0 và seq 0.

**Lưu ý khi thử USB.** `components/vision/vision.c` kiểm tại thời điểm probe. Heap nội cần ít nhất 96 × 1.024 + 55.000 = 153.304 B, PSRAM trống cần trên 6.097.152 B. Mẫu cuối cao hơn ngưỡng nội 3.059 B. Khi có xác nhận về điện và tháo CH343, kiểm lại bộ nhớ trước khi probe. Nếu nhận HTTP 409, đối chiếu trạng thái host, điều kiện xác nhận và bộ nhớ trước khi kết luận về webcam. Mức thấp nhất từ boot không cho biết heap tại thời điểm probe.

### Nạp tệp và đổi model trên PSRAM

Mỗi lượt bắt đầu với 8.140.336 B PSRAM trống. Dùng tệp cục bộ đã đối chiếu SHA-256, gửi qua API theo khối tối đa 8 KiB. Đọc lại `ram_model` từ S3 sau mỗi lần nhận trọn tệp. Thay trực tiếp model trước bằng model tiếp theo trong cùng lượt.

| Lượt | Model | ID xác nhận | Tệp (B) | PSRAM trống (B) | Heap nội trống (B) |
|---|---|---:|---:|---:|---:|
| 1 | Person | 4 | 435.328 | 7.705.004 | 156.155 |
| 1 | Hand | 7 | 497.184 | 7.643.148 | 156.171 |
| 2 | Gesture | 8 | 787.296 | 7.353.036 | 156.579 |
| 2 | Cat | 5 | 498.576 | 7.641.756 | 156.567 |
| 2 | Dog | 6 | 500.064 | 7.640.268 | 156.579 |

Sau mỗi lệnh unload cuối lượt, `ram_model=0` và PSRAM trở về 8.140.336 B. Chênh lệch ở từng mẫu bằng kích thước tệp cộng 4 B. Sau các lần nạp ở lượt 2, ba mẫu UDP trực tiếp cho example.com có rcode 0, UART online với RTT 29–31 ms. Dữ liệu gốc trong `.local/v050-live/` gồm `after.json`, `ram.json`, `ram-more.json` và `automation.json`.

**UNKNOWN** Đỉnh bộ nhớ trong lúc nạp, khởi tạo đồ thị ESP-DL, cấp tensor, FPS, thời gian suy luận, DNS/UART dưới tải AI và độ chính xác còn chờ camera thật. Các mẫu trên đo lưu trọng số. Face 224 (480.384 B) có sẵn trong app cùng thuật toán Color Lab, Motion, QR và blob. Các tệp trong bảng chỉ lưu trong RAM và phải nạp lại sau mất nguồn. Không chủ động ngắt nguồn để thử.

## Số đo trên MASTER cũ

LIVE V0.4 time.1 tại 192.0.2.109, uptime 354 s. GET system/status sau đăng nhập trả heap nội rảnh 184.175 B, PSRAM 8.140.264 / 8.388.608 B. GET display/status online, master_ntp.

## Kết quả build và ngân sách

| Chỉ số | MASTER qr1 | SLAVE AP |
|---|---:|---:|
| Binary thực, B | 2.409.536 | 856.768 |
| Slot app, B | 3.145.728 | 1.310.720 |
| Còn trống, B | 736.192 | 453.952 |
| RAM tĩnh theo PlatformIO, B | 62.356 | 45.964 |

Giới hạn MASTER là 3 buffer capture + latest, work và matched, mỗi buffer 65.536 B trong PSRAM. Một bản JPEG đang gửi tối đa 65.536 B. Vùng RGB 230.400 B. Tổng các vùng trên tối đa 689.152 B. Chưa tính model, tensor, JPEG decoder, QR, allocator, stack, socket và 3 URB 4.096 B do USB Host cấp. Kiểm tra phần còn lại 96 KiB nội và 2 MiB PSRAM theo thời điểm. Kiểm thêm 3 MiB trống và khối lớn nhất 1.800.000 B trước khi khởi tạo AI. Đây là ngưỡng dừng theo mẫu, chưa đảm bảo chặn mọi đỉnh cấp phát. Khi thiếu RAM có thể ngắt camera hoặc AI. Chưa kiểm tải kéo dài.

Bộ đo trên Studio có tần số frame, thời gian pre/run/post và từ callback đến khi có kết quả, số khung bỏ/USB error, UART sample RTT, độ trễ DNS từ dashboard và tỷ lệ thời gian task AI bận. Tỷ lệ task bận không đo tải CPU toàn chip. AI dùng một core, nghỉ sau mỗi lượt. Chưa có FPS khi chạy AI trên board. Các số đo tham khảo ở [danh mục](../models/catalog/MODEL_CATALOG.json) dùng cấu hình khác. Profile đang build dùng PSRAM 40 MHz, trong khi nhiều README đo ở 80 MHz.

## Nghiệm thu còn mở

1. Chọn MJPEG theo descriptor, thử lần lượt Color Lab, Motion, Face, Person, Hand, Gesture, Cat và Dog và theo dõi đỉnh bộ nhớ, watchdog, rớt khung, NTP và UART trước, trong, sau. Đổi ROI, thử vật thật màu đỏ/lục/lam, nhiều vật cùng màu, chuyển nền và tái bắt sau khi mất. Qua từng lần load/unload kiểm rò rỉ và dữ liệu cũ.
2. Đóng trình duyệt và tắt laptop khi board có nguồn riêng. Dùng điện thoại quay lại, kiểm seq, result_seq và phản hồi LED khi di chuyển mẫu. Kiểm game, joystick, keypad, đồng hồ, DHT11, AP offline. Rút và gắn lại camera, kiểm kết nối quản trị và DNS. Dừng nếu reset, watchdog, mất mạng, lỗi tăng liên tục hoặc chạm ngưỡng bộ nhớ.
