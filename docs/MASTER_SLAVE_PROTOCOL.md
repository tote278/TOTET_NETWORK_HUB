# Giao thức UART MASTER–SLAVE v1

`shared/uart` đã có codec byte-stream C chạy native. Dùng `0x7e` ở đầu/cuối. Escape `0x7e` và `0x7d` bằng `0x7d` rồi byte XOR `0x20`. Payload tối đa 128 byte, frame thô 139 byte, wire buffer tối đa 280 byte. Đa byte gửi big endian.

| Trường | Kích thước byte |
| --- | ---: |
| Version (`1`), message type | 1, 1 |
| Session boot ID khác 0 | 4 |
| Sequence | 2 |
| Payload length, payload | 1, 0–128 |
| CRC-16/CCITT-FALSE trên header và payload | 2 |

`totet_uart_read()` thu dần từng byte. Frame sai version/type/length/escape/CRC hoặc vượt giới hạn được bỏ tại delimiter, rồi parser nhận frame kế tiếp. CRC phát hiện lỗi truyền. Lệnh chạy shell, bootloader và thao tác Flash không nằm trong giao thức. [Codec](../shared/uart/totet_uart.c) · [Test](../tests/uart_wire_test.c).

Type `1..17` lần lượt là `HELLO`, `DEVICE_INFO`, `HEARTBEAT`, `GET_STATE`, `STATE_REPORT`, `SET_MODE`, `SET_TEXT`, `SET_BRIGHTNESS`, `SET_SPEED`, `SET_POWER`, `TIME_SYNC`, `DNS_STATS`, `KEY_EVENT`, `CONFIG_UPDATE`, `ACK`, `NACK`, `ERROR`. Runtime staged trên MASTER/SLAVE. `HELLO` mang vai trò, `DEVICE_INFO` trả vai trò và bit capability. `ACK/NACK` mang sequence 16 bit. Replay gate theo boot ID và số modulo 16 bit. Lệnh chờ ACK 450 ms, retry tối đa hai lần, heartbeat 2 giây và offline sau 6,5 giây. [MASTER transport](../components/display_master/display_master.c) · [SLAVE transport](../slave/src/main.cpp).

`STATE_REPORT` gồm revision 4 byte, mode, sáng, tốc độ, power, trạng thái giờ, 16 mapping, 32 cột pixel và chữ ASCII tối đa 48 byte. `CONFIG_UPDATE` có type con và revision mong đợi, sau đó 16 mapping, 32 cột, preset gộp hoặc 1–3 frame. `TIME_SYNC` UTC epoch 32 bit. `DNS_STATS` mang total 32 bit, blocked 32 bit và IPv4 MASTER. `KEY_EVENT` mang chỉ số phím zero-based và cờ long press. [Validation dùng chung](../shared/uart/display_link.c) · [Native test](../tests/display_runtime_test.c).

### Chính sách cho transport giai đoạn kế

- Chỉ chấp nhận boot ID mới từ `HELLO` hợp lệ đúng vai trò. Thỏa thuận capability từ `DEVICE_INFO`. `HEARTBEAT` báo revision cuối cùng và timeout làm mới trạng thái ở dashboard.
- Tách task UART khỏi worker DNS. Giữ một lệnh ghi chờ ACK mỗi chiều. ACK/NACK mang sequence cần xác nhận. Retry tối đa hai lần với cùng boot ID/sequence, giữ cửa sổ dedupe để không áp lệnh hai lần. Giới hạn queue, chọn timeout theo đo trên UART, bỏ telemetry cũ hơn khi dồn hàng.
- MASTER quản lý config tập trung. SLAVE có quyền đổi hiển thị tại keypad, tăng revision và gửi `KEY_EVENT`/`STATE_REPORT`. Khi nối lại, lấy state trước khi thay đổi. `CONFIG_UPDATE` cần expected revision, xung đột phải báo rõ thay vì tự ghi đè. Kiểm byte UTF-8, enum, độ sáng/tốc độ và epoch trước dispatch.
- Chương trình `esp-serial-flasher` cần đường ROM bootloader với cơ chế đưa chip vào boot mode. UART ứng dụng hiện có chỉ truyền lệnh hiển thị và cấu hình theo schema. [Espressif ESP Serial Flasher](https://github.com/espressif/esp-serial-flasher).

## Phần mở rộng V0.4 alpha.1

Wire vẫn phiên bản 1 và giữ nguyên ID cũ. Capability `0x40` của SLAVE mở `IOT_REQUEST` (19, payload `01`), `IOT_SAMPLE` (20, payload 57 byte phiên bản `01`) và `GAME_COMMAND` (21, 2 byte). Mẫu chứa bitmask enabled/valid, trạng thái/lỗi, joystick, DHT11, R/G/B/Clear, calibration, uptime mẫu và trạng thái game. Số nhiều byte big-endian. Layout, bounds và enum nằm ở [iot_link.h](../shared/uart/iot_link.h) và [iot_link.c](../shared/uart/iot_link.c). Mẫu cũ hơn 3,5 giây bị loại khỏi số đo hiển thị. MASTER cũ không poll loại mẫu mới. MASTER mới chỉ poll khi SLAVE báo hỗ trợ. Lệnh game dùng sequence, replay check và ACK/NACK của display. Ba lệnh đơn `exit`, `menu`, `pause/resume` dùng byte thứ hai 0. Lệnh bắt đầu Trail/Loop dùng mức 1–3 ở byte thứ hai.
