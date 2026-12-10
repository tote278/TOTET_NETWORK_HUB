# Smart Display Reliability · 10/12/2026

## Hiện tượng trên dev.2

- **FAIL** Người dùng đã thử đủ 16 phím và quan sát chữ loạn, chuyển động khó đọc, giờ và ngày chưa hiển thị đúng. Đây là kết quả quan sát LED thật.
- **PASS_HARDWARE** Kiểm chỉ đọc xác nhận MASTER `0.3.0-dev.2` tại `192.0.2.108`, SLAVE online trên UART, `power=true`, độ sáng `3`, `mode=2` và `last_key=3` ở revision `85`. `time_source=master_ntp` xác nhận SLAVE đã nhận bản tin giờ. Firmware đang chạy không xuất epoch, tuổi đồng bộ hoặc framebuffer.
- **PASS_HARDWARE phạm vi keypad đã ghi tự động** Watcher đã bắt short press S1, S2, S3, S5, S6, S7, S9, S10, S11 và có long press. Kết quả người dùng đã thử 16 phím được ghi riêng với dữ liệu watcher.

## Nguyên nhân và thay đổi

| Bằng chứng trong dev.2 | Sửa trong `0.3.0-dev.3-display.1` |
| --- | --- |
| Ngày chỉ dùng `%d-%m`. Dấu `:` của đồng hồ được vẽ cố định. | Phím `1` dựng HH:MM với dấu `:` đổi mỗi giây. Phím `2` cuộn DD/MM/YYYY. Font có nét `/`, số `1` rõ hơn và một cột cách. |
| Mỗi TIME_SYNC đặt lại mốc Arduino millis theo epoch nguyên giây. Mẫu đến sớm hoặc trễ có thể làm lệch pha giây. | Kiểm epoch 2024–2099, giữ pha với mẫu lệch tối đa một giây, nhận hiệu chỉnh lớn và đo tuổi mẫu. Đồng hồ UTC+7 tự chạy khi UART mất trong lúc SLAVE vẫn có nguồn. Hiện `NO SYNC` khi chưa có mẫu hợp lệ. |
| Vị trí chữ tăng theo lượt render, dùng một biến `step` cho mọi mode. Bỏ mất một lượt render làm trễ chuyển động. Mã heartbeat và DNS stats không trực tiếp đặt lại `step`. | Vị trí cuộn và timeline tính từ thời gian monotonic. Đổi mode lập mốc mới. Keypad, UART và renderer chạy trong các lượt ngắn. FPS, tốc độ và sáng có điều khiển riêng. |
| Dev.2 cố định module sát DIN là tile trái và dùng `shiftOut` cho tất cả 8 hàng mỗi tick. Cách bố trí vật lý chính xác trên cụm hiện tại chưa có đo. | Dùng framebuffer 32×8, SPI mode 0 ở 1 MHz, cập nhật hàng thay đổi. Mặc định FC‑16 nhận DIN bên phải `3210`, cho chỉnh thứ tự, xoay 0/90/180/270° từng module và lật ngang. `1 2 3 4`, góc, quét hàng/cột, `ABCD`, `TOTET` dùng để xác nhận. |

**UNKNOWN** Chưa xác minh layout/quy cách module đúng với FC‑16 mặc định hay chất lượng nguồn và logic. Chưa tìm thấy sketch V1 đã xác thực trong workspace. Nếu mẫu góc hoặc hàng vẫn sai không nhất quán sau hiệu chỉnh, đo VCC–GND tại module xa DIN khi quét và đo mức cao DIN/CLK/CS so với GND module bằng oscilloscope/logic analyzer. MAX7219 thông số `VIH` tối thiểu 3,5 V ở V+ 5 V. Giữ nguyên chân và dây trong lần thử đầu. [Ánh xạ FC‑16 tham chiếu](https://github.com/MajicDesigns/MD_MAX72XX/blob/main/src/MD_MAX72xx.cpp) · [Datasheet MAX7219](https://www.analog.com/media/en/technical-documentation/data-sheets/MAX7219-MAX7221.pdf)

## Xác minh và artifact

- **PASS_HOST** 36 Python test, bộ native C/C++ và Edge smoke. Ca mới kiểm glyph và cắt mép, 4 góc xoay/đảo chain, cuộn mất frame, đổi mode, leap day, UTC+7 qua nửa đêm, mốc sau 2038, cú pháp lệnh và giới hạn timeline. Edge kiểm preview `TOTET`, module order trùng, glyph grid và chặn lệnh LIVE trong simulator. Đã sửa simulator trả `wifi.power_save=null` cho đúng API contract của code đo Wi-Fi có sẵn.
- **PASS_BUILD SLAVE** 297.264 B, ESP32 chip ID 0, DIO 4 MiB, checksum và validation hash hợp lệ qua esptool `image_info`. Bảng phân vùng từ backup đã xác minh MD5 cho app0 1.310.720 B tại `0x10000`. ZIP app-only gồm app, manifest và SHA-256. App SHA `f0e06db612f0ddd0fa541688b18e1652929c362e267cf2e7fc9ada8e14d3221a`. ZIP SHA `e0dca45fd2d5510b8a3997b8db5db5462e2c9dcb6aed2ab7230cbe80f9cae4b9`. [Gói SLAVE](../artifacts/release/totet-smart-display-0.3.0-dev.3-display.1-esp32-app-only.zip)
- **PASS_BUILD MASTER** N16R8 997.504 B, base 989.712 B. Image và gzip ba tài nguyên web đã đối chiếu, partition N16R8 có SHA-256 khớp dev.2. ZIP N16R8 SHA `27b0f14df23040f94f5d2497a06f5cc065ebf1aa8b146508a787f00fe413c05c`. Candidate cung cấp diagnostic, orientation, glyph và timeline có thời lượng. Mẫu framebuffer do SLAVE gửi kèm tuổi mẫu. Giao diện giữ bản nháp glyph/playlist trong phiên trình duyệt. [Gói MASTER](../artifacts/release/totet-0.3.0-dev.3-display.1-n16r8.zip)

## Kết quả thực tế sau hai lần nạp SLAVE

- **PASS_HARDWARE `display.1` qua UART và console** App-only COM10 được duyệt, đọc lại digest và đối chiếu các vùng bảo vệ. COM10 trả UTC `1796898705`, khớp laptop tại thời điểm mẫu, sync age `367 ms`, quy đổi `10/12/2026 17:31` UTC+7. Sáu mẫu logic đúng và frame chữ thay đổi trong lúc MASTER dev.2 vẫn online. Trong lúc SLAVE ở ROM, MASTER vẫn trả đối chứng UDP `example.com` có đáp án và `a8.net` NXDOMAIN.
- **FAIL `display.1` keypad** Người dùng bấm phím và báo không phản hồi. 153 mẫu console chỉ thấy mode `2`. Arduino Core 2.0.17 đang dùng mặc định VSPI khi gọi `SPI.begin(18,-1,23,-1)`. `spiAttachMISO()` trong `framework-arduinoespressif32/cores/esp32/esp32-hal-spi.c` chọn GPIO19 cho MISO `-1` rồi đặt `INPUT`, làm mất pull-up của cột đầu keypad đã được cài trước đó.
- **PASS_HOST / PASS_BUILD `display.2`** Dùng ESP-IDF SPI chỉ ghi trong SDK Arduino có sẵn, gắn DIN23, CLK18, LOAD27. Test driver kiểm các line MISO và auxiliary là `-1`, từ 16 bit x 4 gửi đúng thứ tự trong cùng giao dịch và không ghi lại frame đứng yên. App 310.656 B đã xác minh image checksum và hash. App SHA `9f81fa56987874a99df37e548a4cd96d354c3bc329115773905654ff2a5edf2e`. ZIP SHA `c9e1e8edb3f49e5316df45de778bd599f4196e6658c94c194da69016e06e196e`. [Gói `display.2` app-only](../artifacts/release/totet-smart-display-0.3.0-dev.3-display.2-esp32-app-only.zip)
- **PASS_HARDWARE `display.2` COM10** Người dùng duyệt riêng gói trên. ROM đọc lại khớp app. Boot, partition, NVS và các sector ngoài `0x10000–0x5BFFF` khớp digest trước ghi. Năm mẫu `keys` đều `idle=0xf`, `raw=255`, `stable=255` khi thả phím. `diag 2` phủ cả tám hàng, `diag 3` lần lượt dựng đủ cột 0–31. Người dùng xác nhận keypad đáp ứng và đọc được giờ, ngày, chữ trên LED thật. Các phép quét xác nhận phạm vi framebuffer 32×8. [Lệnh COM10](../docs/HUONG_DAN_TU_CHINH_SUA.md)
- **PASS_HARDWARE** Watcher sau sửa ghi S1, S10, S11, S12, S14, S15, S16 ở mức quét. 125 mẫu mode đồng hồ có dấu `:` ở hai trạng thái bitmask `0x00` và `0x14`. Lượt theo dõi riêng ghi đổi framebuffer từ `17:42` sang `17:43` tại `17:43:00` UTC+7. MASTER vẫn dev.2, SLAVE online và `master_ntp`. DNS đối chứng `example.com` và `a8.net` đạt cả UDP lẫn TCP sau khi SLAVE chạy bản mới.
- **UNKNOWN** Cần fixture thực để đo giữ giờ qua mất UART. Cần lần duyệt riêng nếu muốn kiểm dashboard Studio mới trên MASTER, vì COM20 hiện vẫn chạy dev.2. Thu log mọi phím S1–S16 sau bản sửa và phép đo điện từng module còn mở.

SLAVE ghi cấu hình mở rộng vào khóa `studio` riêng. Cấu trúc `state` dev.2 được giữ để bản app trước có thể đọc lại giá trị nền. Gói rollback cho COM10 là app dev.2 tại cùng địa chỉ `0x10000`, sau phê duyệt đúng gói. [SLAVE dev.2](../artifacts/release/totet-smart-display-0.3.0-dev.2-esp32.zip)
