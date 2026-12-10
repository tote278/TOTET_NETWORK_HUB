# TOTET V0.4 alpha.2 · 11/12/2026

## A/B MASTER và nghiệm thu alpha.1

**PASS_HARDWARE** COM20 bản `WIFI_PS_MIN_MODEM` và `WIFI_PS_NONE` đều qua xác minh app và vùng bảo vệ sau nạp. Hai lượt LAN dùng 32 truy vấn UDP warm và 20 TCP warm mỗi bản, 52/52 thành công trên mỗi bản. DNS Windows giữ `Automatic DHCP` và vẫn nhận `192.0.2.1`, `123.23.23.23`.

| Profile | UDP P50 / P95 (ms) | TCP P50 / P95 (ms) | RSSI (dBm) |
| --- | ---: | ---: | ---: |
| MIN_MODEM | 37,750 / 228,308 | 127,087 / 327,548 | −68 |
| NONE | 12,111 / 119,632 | 38,024 / 68,817 | −49 |

Đã chọn NONE. Cả hai lượt đo trong giai đoạn handoff có AP recovery; RSSI khác nhau 19 dB. Dữ liệu đủ để chọn candidate cho phiên này. **FAIL** P95 UDP vẫn trên 30 ms. Đã giữ nguyên giới hạn hai lượt. Bằng chứng ở `.local/v040-hardware/perf-ab-min.json` và `perf-ab-none.json`.

| Ngoại vi | Trạng thái | Bằng chứng vật lý và trên board |
| --- | --- | --- |
| Joystick ADC | **PASS_HARDWARE** | 339 mẫu COM10, hai trục 0–4095, giữa X 2783 / Y 3067. Người dùng xác nhận cả bốn hướng trong Trail, pause và về đồng hồ. |
| Joystick SW | **UNKNOWN** | Driver đang tắt, chưa có xác nhận pull-up ngoài GPIO39. |
| DHT11 | **PASS_HARDWARE** | Mẫu 25,8 °C / 56,0%, chu kỳ khoảng 2,5 s. Dữ liệu lặp tại COM10 và REST qua UART. Sai số tuyệt đối cần đối chiếu thiết bị chuẩn. |
| TCS3200 | **PASS_HARDWARE** | Mẫu trắng R/G/B/C 3960/4360/5760/14720 Hz; đen 2480/2760/3800/9280 Hz. Vật đỏ RGB chuẩn hóa 248/102/104. Độ đúng khi đổi ánh sáng hoặc khoảng cách chưa kiểm. |
| HW-479 | **PASS_HARDWARE** | PWM 12% đỏ, lục, lam, sau đó rainbow và breathing; người dùng xác nhận đúng màu và hiệu ứng. Lượt test đã tắt RGB khi xong. |
| Loop | **PASS_HARDWARE một phần** | Bắt đầu, framebuffer 32 cột thật, pause/resume và exit qua REST/UART. Lượt restart chưa có quan sát trạng thái xác nhận. |

## Candidate alpha.2

- **PASS_HOST** 36 bài Python, native ASan/UBSan gồm game, UART, đọc mẫu, RGB, parser lệnh offline và Automation. Edge smoke qua trên simulator. Hồi quy phân loại đỏ dùng mẫu `248/102/104` từ board.
- **PASS_BUILD** MASTER flash 16 MiB, factory `0x10000`, app 1.022.416 B, bootloader 21.088 B và partition DNS hiện có. Kiểm digest ảnh ESP, partition MD5, gzip HTML/CSS/JS khớp source và có trong firmware. SLAVE app0 1.310.720 B, bảng partition build khớp backup COM10 byte-for-byte.
- **FAIL_BUILD** Ảnh SLAVE gộp cả Wi-Fi và BLE dùng 1.626.105 B theo PlatformIO, vượt slot. Hai profile có cùng game, GPIO, UART và cấu hình cảm biến. Profile AP phục vụ trình duyệt offline. Profile BLE GATT yêu cầu kết nối mã hóa có MITM, lệnh giới hạn độ dài và danh sách lệnh cố định.
- **UNKNOWN** BLE pairing/reconnect thực tế, joystick SW, cold boot GPIO5, soak và game mới trên LED quan sát bằng mắt. Chưa có đủ bộ game mở rộng, mapping nâng cao, đồng bộ giờ Bluetooth hoặc nhiều rule Automation. Một rule Automation tạm có ngưỡng, hysteresis, thời gian giữ, RGB tự tắt và LED overlay tự hết hạn; trạng thái rule tắt khi MASTER reboot.

| Gói | Binary (B) | SHA-256 ZIP |
| --- | ---: | --- |
| [MASTER NONE](../artifacts/release/totet-0.4.0-alpha.2-n16r8-perf-none.zip) | 1.022.416 | `2ad114d2429894f72942ab9dd9d47f04f81cdbcc27a61f413e50b101254398f9` |
| [SLAVE AP](../artifacts/release/totet-smart-display-0.4.0-alpha.2-esp32-ap-app-only.zip) | 861.632 | `d73fbd0e833d2c11ea71e8c416175a8cc5bd135e93194fa22a669fdf3e09d3c9` |
| [SLAVE AP RAM](../artifacts/release/totet-smart-display-0.4.0-alpha.2-esp32-ap-ram-app-only.zip) | 861.648 | `213313a75dd2731cb46595f1d2786de98c9f8e798cde1c2fa7a5d5c2e4a6b2b8` |
| [SLAVE BLE](../artifacts/release/totet-smart-display-0.4.0-alpha.2-esp32-ble-app-only.zip) | 1.197.200 | `5f1b9aef9b503c6ce56f55ac4e9d9cbe437c1338bc53116957e9047eadcd29d6` |

## Rollback

Rollback SLAVE là app alpha.1 trên COM10. Rollback MASTER là alpha.1 NONE trên COM20. Xác minh USB, MAC, kích thước Flash, SHA-256 và app đang chạy trước ghi. Hai backup gốc nằm trong `.local`, giữ riêng. Khi được duyệt, áp dụng quy trình app-only `0x10000`; giữ phần ngoài sector app gồm NVS, partition và blocklist.

## Nghiệm thu alpha.2 trên board

- **PASS_HARDWARE** App MASTER COM20 NONE 1.022.416 B và SLAVE COM10 AP RAM 861.648 B tại `0x10000`. Đọc lại ROM khớp digest app và hai vùng ngoài sector ghi. Windows tiếp tục Automatic DHCP. [Dashboard MASTER](http://192.0.2.109/)
- **PASS_HARDWARE** Edge đăng nhập LIVE, mở Ngoại vi, Automation và Game Center trên viewport di động. REST ghi và UART ACK cho hiển thị nhiệt độ, độ ẩm, màu và chạy Loop cùng bảy game mới. Framebuffer thật khác nhau giữa các chế độ. Loop qua pause/resume và restart ACK. Cảm biến tại lượt này 25,3 °C / 51%. Người dùng đã xác nhận trên điện thoại rằng dashboard `TOTET-LOCAL` có số đo và lệnh nhiệt độ đổi LED thật.
- **PASS_HARDWARE** RGB theo màu gửi PWM ba kênh. Automation ngưỡng nhiệt kích hoạt một lần, đưa lệnh overlay vào UART và PWM đỏ `[30,0,0]`, sau đó về 0. Rule thử đã tắt. HW-479 trên GPIO8/9/10 chạy trắng 100%, REST xác nhận `[255,255,255]` và tự tắt `[0,0,0]` trong bài thử 90 giây. Mức này là duty PWM trên board.
- **PASS_HARDWARE** DNS trực tiếp UDP/TCP cho `example.com` và chặn `a8.net` sau nạp. Policy so với snapshot vẫn đủ 6.005 domain; PSRAM tổng 8.388.608 B, rảnh 8.140.264 B; heap nội rảnh 182.887 B và mức thấp nhất 174.535 B tại mẫu kết thúc. [Cấu hình DNS](../docs/DNS_SETUP.md)
- **FAIL_HARDWARE** Sau lần reboot mới nhất, UART online và NVS còn số hiệu chuẩn, nhưng COM10 trả `utc=0` / `NO SYNC`, REST `time_source=unknown` ở uptime 330 giây. Đối chứng từ Windows cùng LAN truy vấn UDP 123 tới địa chỉ `pool.ntp.org` nhận timeout; `time.windows.com` trả gói NTP 48 B, stratum 4. Firmware hiện hành cấu hình một hostname NTP duy nhất. Đây là bằng chứng về đường dự phòng khả dụng từ Windows. Nguyên nhân cụ thể từ phía mạng ESP32 vẫn chưa được xác nhận trực tiếp.

## Bản sửa đồng hồ time.1

- **PASS_HOST** hồi quy chuyển dự phòng sau 20 giây, dừng chuyển khi giờ hợp lệ và đợi khi mất mạng. 36 bài Python, native và Edge smoke qua.
- **PASS_BUILD** app MASTER `0.4.0-alpha.2-time.1-perf-none` 1.022.752 B. Kiểm ảnh ESP, partition MD5, gzip nhúng và SHA-256 ZIP `b3e53ba0cb7a2e22f1dd8364038b4abfcfc9387efb60a7d8b39dd66bc117333f`. Người dùng đã duyệt app-only MASTER COM20. [Candidate time.1](../artifacts/release/totet-0.4.0-alpha.2-time.1-n16r8-perf-none.zip)
- **PASS_HARDWARE** COM20 đọc digest độc lập khớp app và vùng bảo vệ. Sau reboot, sự kiện `clock_sntp_pool` tại giây 3, `clock_sntp_fallback` giây 23 và `clock_synchronized` giây 24. UART báo `master_ntp`, COM10 ghi `00:22:05` UTC+7 ngày 11/12/2026 với sync age 368 ms và framebuffer đồng hồ. AP RAM trên SLAVE vẫn hoạt động. DNS UDP/TCP trực tiếp qua smoke, PSRAM rảnh 8.140.264 B, heap nội rảnh 178.127 B và watermark 172.011 B. [Dashboard LIVE](http://192.0.2.109/)
- **PASS_HARDWARE quan sát trực tiếp** Người dùng xác nhận HW-479 trên ESP32-S3 đủ sáng và phím `1` hiển thị giờ đúng trên LED Matrix. Lượt trắng 100% trên time.1 trả PWM `[255,255,255]`; cấu hình tự tắt sau 5 phút.
