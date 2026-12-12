# V0.5 · Ngân sách và số đo · 12/12/2026

## Số đo trên MASTER cũ

LIVE V0.4 time.1 tại 192.0.2.109, uptime 354 s. GET system/status sau đăng nhập trả heap nội rảnh 184.175 B, PSRAM 8.140.264 / 8.388.608 B. GET display/status online, master_ntp. Chưa chạy V0.5 trên board.

## Kết quả build và ngân sách

| Chỉ số | MASTER qr1 | SLAVE AP |
|---|---:|---:|
| Binary thực, B | 2.409.536 | 856.768 |
| Slot app, B | 3.145.728 | 1.310.720 |
| Còn trống, B | 736.192 | 453.952 |
| RAM tĩnh theo PlatformIO, B | 62.356 | 45.964 |

Giới hạn MASTER là 3 buffer capture + latest, work và matched, mỗi buffer 65.536 B trong PSRAM. Một bản JPEG đang gửi tối đa 65.536 B. Vùng RGB 230.400 B. Tổng các vùng trên tối đa 689.152 B. Chưa tính model, tensor, JPEG decoder, QR, allocator, stack, socket và 3 URB 4.096 B do USB Host cấp. Kiểm tra phần còn lại 96 KiB nội và 2 MiB PSRAM theo thời điểm. Kiểm thêm 3 MiB trống và khối lớn nhất 1.800.000 B trước khi khởi tạo AI. Đây là ngưỡng dừng theo mẫu, chưa đảm bảo chặn mọi đỉnh cấp phát. Khi thiếu RAM có thể ngắt camera hoặc AI. Chưa kiểm tải kéo dài.

Bộ đo trên Studio có tần số frame, thời gian pre/run/post và từ callback đến khi có kết quả, số khung bỏ/USB error, UART sample RTT, độ trễ DNS từ dashboard và tỷ lệ thời gian task AI bận. Tỷ lệ task bận không đo tải CPU toàn chip. AI dùng một core, nghỉ sau mỗi lượt. Không có số liệu FPS hay RAM LIVE V0.5. Các số đo tham khảo ở [danh mục](../models/catalog/MODEL_CATALOG.json) dùng cấu hình khác. Profile đang build dùng PSRAM 40 MHz, trong khi nhiều README đo ở 80 MHz.

## Nghiệm thu còn mở

1. Đo nền sau boot khi camera OFF. Kiểm heap, largest block, PSRAM, thời gian CPU nếu có công cụ, reset reason, số frame và lỗi bằng console. Kiểm trực tiếp DNS UDP/TCP với domain hợp lệ và domain bị chặn, không đổi resolver hệ thống.
2. Chạy MJPEG thấp nhất, thử Color Lab, Face, từng model RAM và theo dõi đỉnh bộ nhớ, watchdog, rớt khung, NTP và UART trước, trong, sau. Đổi ROI, thử vật thật màu đỏ/lục/lam, nhiều vật cùng màu, chuyển nền và tái bắt sau khi mất. Qua từng lần load/unload kiểm rò rỉ và dữ liệu cũ.
3. Đóng trình duyệt và tắt laptop khi board có nguồn riêng. Dùng điện thoại quay lại, kiểm seq, result_seq và phản hồi LED khi di chuyển mẫu. Kiểm game, joystick, keypad, đồng hồ, DHT11, AP offline. Rút và gắn lại camera, kiểm kết nối quản trị và DNS. Dừng nếu reset, watchdog, mất mạng, lỗi tăng liên tục hoặc chạm ngưỡng bộ nhớ.
