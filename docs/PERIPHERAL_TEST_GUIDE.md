# Kiểm thử ngoại vi V0.4

## Alpha.2 local offline

- Dùng profile AP RAM trên COM10. Tại USB serial 115200 gửi `local ap <khóa-cục-bộ>` với khóa đã lưu riêng, 12–40 ký tự ASCII liền nhau. COM10 trả `TOTET-LOCAL http://192.168.4.1/`. Mở bằng điện thoại trên SSID `TOTET-LOCAL`. Trang đọc framebuffer và số đo SLAVE, chọn đồng hồ, nhiệt độ, độ ẩm, màu và điều khiển game. Lệnh `local off` tắt AP. Khi reboot cần bật lại qua USB. AP chỉ phục vụ mạng cục bộ.
- Profile BLE dùng tên `TOTET-LOCAL`. Bật từ USB bằng `local ble <PIN-sáu-chữ-số>` và chọn PIN khác mặc định. Service UUID `3c1dcc00-7e7b-4605-a8b3-f26c1ba4ec00`, characteristic ghi `3c1dcc01-7e7b-4605-a8b3-f26c1ba4ec00`, đọc `3c1dcc02-7e7b-4605-a8b3-f26c1ba4ec00`. Client dùng BLE GATT ghép cặp theo mã, kết nối mã hóa có xác thực MITM và đọc mẫu nhị phân theo `iot_link.h`. Có thể gửi ASCII `view 1`, `game 2 2`, `key 4`, `menu` và `exit`. `view 1..4` chọn nhiệt độ, độ ẩm, màu hoặc xoay vòng, `view 5` vào đồng hồ. `key` chấp nhận `2/4/5/6/8/A/C/0/#`. `local off` ngừng quảng bá và ngắt client BLE.
- Automation có một rule runtime. Chọn nhiệt độ hoặc độ ẩm cao, thấy đỏ, hoặc STA MASTER mất Wi-Fi. Rule dùng trạng thái còn mới, giữ điều kiện trong 2 giây với cảm biến hoặc 5 giây khi mất STA. Khi chọn LED, SLAVE hiển thị tạm 5–60 giây trong lúc rảnh. Rule chạy cho tới lệnh tắt hoặc reboot MASTER.
- Để bật HW-479 trắng toàn phần trên MASTER, chọn **Ngoại vi → RGB Studio → Màu cố định**, màu `#ffffff`, độ sáng `100` và thời gian tự tắt. Dùng **Tắt RGB** để ngắt sớm. `100%` là PWM tối đa của cấu hình GPIO8/9/10. Giữ các điện trở hạn dòng hiện có.

Trên các candidate alpha.1, COM10 dùng Arduino ESP32; COM20 dùng profile N16R8 ESP-IDF. Xác minh cổng, bridge, MAC, ảnh SHA-256 và vị trí app trước khi nạp. Bản chạy ổn định để rollback là SLAVE `display.3` và MASTER `dev.2`. Dùng quy trình app-only đã duyệt và giữ backup Flash trong `.local`. [Pinout](PINOUT.md) · [Nạp firmware](BUILD_AND_FLASH.md) · [Rollback](ROLLBACK.md)

## SLAVE COM10 ở 115200 baud

1. Đọc `keys` và `display` để kiểm keypad, UTC và thứ tự module trước khi bật ngoại vi. `iot` ghi mask enabled, trạng thái, mã lỗi và mẫu chẩn đoán. Trạng thái `0` tắt, `1` chưa xác minh, `2` đo hợp lệ, `3` mẫu cũ, `4` lỗi. Mã lỗi `1` lỗi khởi tạo, `2` timeout hoặc thiếu tín hiệu, `3` checksum hoặc bão hòa, `4` cửa sổ PCNT bị trễ. Tuổi mẫu `65535` có nghĩa chưa có mẫu hoặc vượt thang đo.
2. Joystick dùng `iot joy on`. Ghi raw ở giữa, biên trái/phải và lên/xuống. Lệnh `iot axis x 150 2000 3900 120 100 0` là **ví dụ**, lần lượt là min, center, max, deadzone (‰), độ nhạy (%) và cờ đảo hướng. Thay giá trị bằng số thực rồi làm tương tự `y`. Sau khi kiểm hướng thật, dùng `iot joy check` để xác nhận input trong lần boot hiện tại. Sau khi đo pull-up ngoài và thấy SW hoạt động đúng, bật qua `iot switch on`. Đo short, long ≥650 ms và repeat 200 ms từ console. `iot joy off` tắt cả switch.
3. Xác minh đặc tả nguồn DHT11 và điện áp DATA trước `iot dht on`. So với nhiệt kế và ẩm kế, chờ chu kỳ tối thiểu 2,5 giây. Rút cảm biến trong fixture khi đã ngắt nguồn và kiểm timeout/lỗi, sau đó đấu lại và đo phục hồi. Dashboard ẩn số khi mẫu không hợp lệ. Lịch sử tối đa 120 mẫu nằm trong tab trình duyệt. Ngưỡng dashboard chỉ cảnh báo tại chỗ.
4. Xác minh OUT TCS3200 và cold boot trên GPIO5 trước `iot color on`. Tần số R/G/B/Clear thay đổi theo vật và ánh sáng. Giữ cùng khoảng cách và ánh sáng khi dùng `iot white` và `iot black`. Xem `calibrated` và màu hiển thị trên dashboard. Bước này chuẩn hóa theo mẫu trắng/đen trong môi trường đo. Kiểm ít nhất một mẫu vật độc lập và đo lặp trước khi dùng cho tự động hóa.
5. `iot dht off`, `iot color off`, `iot switch off` tắt từng driver. Sau khi ổn định, reboot có phê duyệt và kiểm persistence. Các lệnh cấu hình ghi NVS theo thao tác. Chu kỳ đọc giữ dữ liệu trong RAM.

## MASTER COM20

- Trang **Ngoại vi ESP32** dùng đường LAN quản trị. So số liệu với COM10, kiểm SLA thực tế khi để SLAVE mất kết nối trong fixture đã duyệt. So DNS UDP/TCP với baseline trước và sau khi bật ngoại vi.
- Dùng **RGB Studio** sau khi đã xác nhận HW-479 cathode chung và điện trở từng kênh. Bắt đầu độ sáng thấp, chọn màu đơn từng kênh rồi thử blink, breathing và rainbow. Kiểm auto-off. Dashboard báo PWM theo lệnh; quan sát module thật để xác nhận sáng đúng. Buzzer vẫn tắt.
