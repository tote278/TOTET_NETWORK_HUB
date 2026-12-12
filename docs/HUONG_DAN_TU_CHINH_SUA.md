# Hướng dẫn tự chỉnh sửa TOTET Network Hub

Làm việc từ `D:\esplocal\TOTET_NETWORK_HUB`. MASTER ESP32-S3 dùng chung dashboard với simulator. SLAVE là project Arduino ESP32 riêng trong `slave/`. Firmware hai phía đã build, còn cần thử chung trên phần cứng.

| Muốn sửa gì | File thực tế | Hàm hoặc cấu hình | Lệnh hoặc cách kiểm |
| --- | --- | --- | --- |
| 1. Chữ chạy và font | [Font 8 hàng](../slave/src/display_font.cpp), [SLAVE main.cpp](../slave/src/main.cpp) | `letters`, `digits`, `scrollText()` và `Stored.settings.text`. Chữ 5×8, số 6×8. | Native model test, sau đó phím `3` và nội dung `TOTET` trên LED. |
| 2. Thêm hiệu ứng LED | [screen.cpp](../slave/src/screen.cpp), [display_link.h](../shared/uart/display_link.h), [Studio JS](../web/js/dashboard.js) | Thêm ID vào cuối enum trước `DISPLAY_MODE_COUNT`, thêm nhánh `renderEffect()` và tên cuối `displayModes`. | Test cột 32×8, rồi build hai profile và SLAVE. |
| 3. Đổi S1–S16 | [display_link.c](../shared/uart/display_link.c), [SLAVE main.cpp](../slave/src/main.cpp) | `display_key()` chứa layout mặc định, `action()` xử lý mapping/long press. Studio lưu 16 slot qua `CONFIG_UPDATE`. | Native key test, rồi kiểm ma trận và đúng một event mỗi nhấn. |
| 4. Tốc độ và timeline | [SLAVE main.cpp](../slave/src/main.cpp), [font](../slave/src/display_font.cpp), [model](../slave/src/display_model.cpp) | `render()` giới hạn FPS 10–60. `scrollText()` dùng 4–22 pixel/giây. `timelineFrame()` dùng thời lượng từng frame 100–10.000 ms, tối đa 3 frame. | Native model test. Chỉnh FPS trong LED Diagnostic và thời lượng trong Timeline. |
| 5. Độ sáng mặc định | [SLAVE main.cpp](../slave/src/main.cpp), [screen.cpp](../slave/src/screen.cpp) | `Stored.settings.brightness`, `screenShow()` đặt thanh ghi MAX7219 0x0A khi thay đổi. | Kiểm min/max và khởi động lại trên MAX7219. |
| 6. Đổi Wi-Fi MASTER | [Dashboard](../web/js/dashboard.js), [Wi-Fi manager](../components/wifi_manager/wifi_manager.c) | Thẻ Wi-Fi trong dashboard, cập nhật qua `config`. Trial và last-known-good xử lý rollback. | Edge recovery, rồi kiểm AP/STA có phê duyệt. |
| 7. Thêm domain | [comic-staged.txt](../filters/custom/comic-staged.txt), [protected.txt](../filters/custom/protected.txt) | TXT host là exact, `*.host` là suffix. Whitelist LIVE đứng trước deny/import. | `python -m unittest discover -s tests -p test_blocklist_workflow.py` và query chỉ định Hub. |
| 8. Tải nguồn mới | [blocklist_workflow.py](../scripts/blocklist_workflow.py), [manifest](blocklist-sources.json) | `fetch()`, `compile_rules()`, profile `base` hoặc `psram`, `--snapshot-dir` kiểm lại SHA. | Case test bộ biên dịch và giải mã file TCI1 trước khi duyệt nhập. |
| 9. Sửa HTML/CSS | [index.html](../web/index.html), [dashboard.css](../web/css/dashboard.css) | Giữ ID mà `dashboard.js` dùng. Cả simulator và firmware dùng cùng asset. | `node tests/browser_smoke.mjs`, rồi chạy lại build để nhúng gzip. |
| 10. Màu, font, bố cục | [dashboard.css](../web/css/dashboard.css), [dashboard.js](../web/js/dashboard.js) | Sửa token CSS ở `:root`, theme và breakpoint; label VI/EN ở `labels`. | Edge test desktop/mobile/theme. |
| 11. Build MASTER | [platformio.ini](../platformio.ini), [BUILD_FIRMWARE.ps1](../BUILD_FIRMWARE.ps1) | `totet-s3-base`, `totet-s3-n16r8`, `VERSION`. | `powershell -NoProfile -ExecutionPolicy Bypass -File BUILD_FIRMWARE.ps1 -Profile n16r8`. |
| 12. Build SLAVE | [slave/platformio.ini](../slave/platformio.ini), [Smart Display](SMART_DISPLAY.md) | Env `totet-display-esp32`, Arduino. | `pio run -d slave -e totet-display-esp32` trong terminal PlatformIO. |
| 13. Mở Serial từng board | [Build và Flash](BUILD_AND_FLASH.md), [probe](../scripts/hardware_boot_probe.py) | PlatformIO Devices → Monitor, 115200 cho MASTER. Tìm COM riêng khi SLAVE xuất hiện. | Xem COM20 bằng probe thụ động, giữ DTR/RTS thấp. |
| 14. Trở về firmware cũ | [Rollback](ROLLBACK.md), [ZIP RC.4](../artifacts/release/totet-0.2.2-rc.4-n16r8.zip) | Kiểm manifest/SHA và profile; chỉ chọn luồng ghi đã duyệt. | Sau lần ghi được duyệt, kiểm IP, version, NVS và DNS. |
| 15. Backup cấu hình | [Rollback](ROLLBACK.md), [API](API_REFERENCE.md) | Giữ policy snapshot, TXT/TCI1 gốc và SHA. Không dùng bản preview thay cho toàn bộ list. | Kiểm số rule và query đối chứng sau khi khôi phục. |
| 16. Đọc log UART | [Giao thức](MASTER_SLAVE_PROTOCOL.md), [MASTER](../components/display_master/display_master.c), [SLAVE](../slave/src/main.cpp) | `transport()` và `receive()` xử lý frame, `display/status` cho ACK/offline. UART ứng dụng tách serial console. | Native test CRC, resync, replay và bàn test hai board. |
| 17. Chẩn đoán DNS | [Troubleshooting](TROUBLESHOOTING.md), [DNS service](../components/dns_service/dns_service.c) | `worker()`, `filtering_locked()`, listener/upstream, `dns_service_stats()`. | A/AAAA và TCP với `-Server <IP-Hub>`, so với resolver mặc định. |
| 18. Windows về DHCP DNS | [DNS_CLIENT.ps1](../DNS_CLIENT.ps1), [DNS Setup](DNS_SETUP.md) | `Reset -InterfaceIndex 23 -RestoreIpv6Dns -Confirm` khôi phục baseline Wi-Fi hiện tại. | `Get-DnsClientServerAddress -InterfaceAlias 'Wi-Fi'`; xác minh AAAA và kết nối IPv6. |
| 19. Bàn giao cho AI khác | [AGENTS](../AGENTS.md), [Checkpoint](../CHECKPOINT.md), [Backlog](../BACKLOG.md), [Nhật ký 10/12](sessions/2026-12-10.md) | Kiểm quyền phần cứng mới nhất và báo cáo `PASS` theo môi trường. | Chạy lệnh ở checkpoint và đối chiếu artifact theo phiên bản. |
| 20. Thêm cú pháp filter Chromium | [filters.mjs](../browser_extension/filters.mjs), [worker.mjs](../browser_extension/worker.mjs), [reader.js](../browser_extension/reader.js) | `compileShield()`, `urlRule()`, `activeSites()` và `reconcile()`. Kiểm phạm vi initiator và giữ ngoại lệ. | `node --test tests/browser_shield.test.mjs` và `node tests/browser_shield_smoke.mjs` trên profile cô lập. |
| 21. Đo DNS và Wi‑Fi | [dns_service.c](../components/dns_service/dns_service.c), [wifi_manager.c](../components/wifi_manager/wifi_manager.c) | `record_performance()`, GET `dns/performance`, build `TOTET_WIFI_PERF=min/none`. | `python -m scripts.dns_latency_bench --help`; native histogram trong `scripts/test_dns_native.sh`. |
| 22. LED orientation | [model](../slave/src/display_model.cpp), [SPI](../slave/src/screen.cpp) | `Orientation`, `mapDigits()` và `sendDigit()`. `order` liệt kê module từ trái sang phải, module 0 sát DIN. | Chạy bốn góc, quét hàng/cột và `1 2 3 4` trước khi đọc chữ. |
| 23. Đồng hồ/ngày | [SLAVE model](../slave/src/display_model.cpp), [font](../slave/src/display_font.cpp), [SLAVE render](../slave/src/main.cpp) | `ClockState` đổi epoch sang UTC+7. `clockText()` bố trí đồng hồ trên 32 cột. `scrollText()` cuộn ngày đầy đủ. | Phím `1` xem HH:MM và dấu hai chấm, phím `2` xem ngày cuộn. COM10 `display` hiển thị epoch, tuổi đồng bộ và framebuffer. |

## Tự chỉnh font LED 8 hàng

Mở [display_font.cpp](../slave/src/display_font.cpp). Mỗi mục trong `letters` hoặc `digits` có chiều rộng và tám số nhị phân theo thứ tự từ hàng trên cùng đến hàng dưới cùng. Trong mỗi hàng, bit `1` bật LED, bit `0` tắt LED. Bit lớn nhất trong chiều rộng glyph là cột trái. Ví dụ chữ `T` rộng 5 cột, hàng đầu `0b11111` dựng nét ngang, bảy hàng `0b00100` dựng thân chữ ở giữa. Giữ đủ tám giá trị hàng. `slash`, `colon`, `dash` và `dot` là các dấu `/`, `:`, `-` và `.`.

Đồng hồ đặt bốn số 6×8 ở cột 0, 7, 19 và 26. Dấu hai chấm dùng hai cột 15 và 16. Khi dấu tắt, bốn số giữ nguyên vị trí. `Tracking` đặt một cột cách giữa ký tự, `RepeatGap` đặt sáu cột cách giữa các vòng cuộn. Chữ thường dùng glyph chữ hoa tương ứng. Glyph 3×5 đã lưu qua Studio được phóng tương ứng thành 5×8 khi cuộn, với định dạng lưu cũ.

Chạy `wsl -d Ubuntu-24.04 -- bash scripts/test_dns_native.sh` và `pio run -d slave -e totet-display-esp32`. Mở bản xem trước để so hình 32×8. Khi nghiệm thu bản `display.3`, bấm `1` kiểm chiều cao và dấu hai chấm, `2` xem đủ `DD/MM/YYYY`, `3` xem chữ qua cả hai mép. Gói app-only dành cho COM10 tại `0x10000`. [Xem trước font 8 hàng](../artifacts/release/totet-smart-display-0.3.0-dev.3-display.3-preview.html) · [Hướng dẫn nạp app-only](BUILD_AND_FLASH.md)

### Kiểm LED với MASTER dev.2

SLAVE COM10 đang chạy bản app-only `display.3`. Dùng Serial Monitor **COM10 115200** và lệnh kết thúc bằng LF. `keys` đọc cột keypad, khi thả hết phím trạng thái chuẩn là `idle=0xf`. `display` đọc epoch, tuổi đồng bộ và framebuffer. `diag 1` đến `diag 6` lần lượt chạy bốn góc, quét hàng, quét cột, số module, `ABCD`, `TOTET`. `diag 0` dừng. `orient 0 0 3210` lưu cấu hình mặc định. Tham số là số lần xoay 90°, cờ lật ngang và chuỗi bốn số module theo thứ tự trái sang phải. Ví dụ `0123` dùng khi module nhận DIN nằm bên trái và phép thử số xác nhận thứ tự đó. Phím nhấn bất kỳ cũng thoát mẫu test. Chi tiết artifact và bằng chứng ở [báo cáo hiển thị](../reports/V030_DISPLAY_RELIABILITY.md).

Dashboard cần MASTER bản hỗ trợ Studio mới để gửi orientation, glyph và timeline có thời lượng qua UART. Preview mô phỏng chạy ở trình duyệt. Mẫu SLAVE phản ánh framebuffer mà firmware đã dựng và gửi cho driver SPI. Việc LED lên đúng pixel phải quan sát trên màn hình thật.

## V0.4 alpha.1

| Muốn sửa gì | File/hàm | Cách kiểm |
| --- | --- | --- |
| Hiệu chuẩn joystick và màu | [peripheral_model.cpp](../slave/src/peripheral_model.cpp) `AxisCalibration::value()`, `ColorCalibration::normalize()`. [peripherals.cpp](../slave/src/peripherals.cpp) `peripheralConsole()` | Native test và [lệnh COM10](PERIPHERAL_TEST_GUIDE.md) |
| Cảm biến DHT11 | [peripherals.cpp](../slave/src/peripherals.cpp) `readEnvironment()` và `dhtCapture()` | Test payload chuẩn/lỗi rồi kiểm RMT bằng module thật |
| Thêm game hoặc sửa phím game | [game_engine.cpp](../slave/src/game_engine.cpp) `step()`, `key()`, `render()` | [Hướng dẫn game](GAME_DEVELOPMENT.md) và native test |
| Chỉnh RGB | [rgb_model.c](../components/rgb_light/rgb_model.c) `rgb_render()`, [rgb_light.c](../components/rgb_light/rgb_light.c) `rgb_task()` | Model test, MAC/COM MASTER và phép đo duty khi có fixture |
| Sửa web IoT hoặc game | [dashboard.js](../web/js/dashboard.js) `showPeripherals()`, `refreshGame()` | Edge smoke và build MASTER để nhúng web |
| Melody, Bluetooth và automation | [Thiết kế Bluetooth](BLUETOOTH_PROTOCOL.md) · [Thiết kế automation](AUTOMATION_GUIDE.md) | Phase 3 chưa có runtime cho các phần này |
| Build và rollback | `BUILD_FIRMWARE.ps1 -Profile n16r8`, `pio run -d slave -e totet-display-esp32` | [Hướng dẫn nạp](BUILD_AND_FLASH.md) · [Rollback](ROLLBACK.md) |

## Ví dụ thêm animation và keypad action

Thêm `DISPLAY_DOT` ở cuối enum mode trong `shared/uart/display_link.h`, thêm tên `Dot` tương ứng ở cuối `displayModes`, rồi thêm nhánh sau vào `renderEffect()` trong `slave/src/screen.cpp`. Có thể chạy như dữ liệu bằng editor nếu hiệu ứng chỉ cần tối đa ba frame 32×8.

```cpp
case DISPLAY_DOT:
    s.dot(tick % 32, 3);
    break;
```

Với phím A, đổi `case 'A': value = DISPLAY_AUTO; break;` trong `display_key()` thành `case 'A': value = DISPLAY_DOT; break;`. Có thể gán trực tiếp A trong Studio sau khi mode mới xuất hiện. Test `renderEffect` ở tick 33 cho một điểm tại cột 1, dòng 3. Test `display_key(&settings,'A')` chọn mode một lần và lặp lại giữ revision. Handler `action()` phát `KEY_EVENT` cho lần nhấn đã debounce. Thêm kiểm tra vào [display_runtime_test.c](../tests/display_runtime_test.c) nếu thay đổi logic phím. [Giao thức UART](MASTER_SLAVE_PROTOCOL.md) · [API và cấu hình](API_REFERENCE.md).

## V0.4 alpha.2

- Chỉnh glyph 8 hàng trong `slave/src/display_font.cpp`. Bố cục giờ 32 cột, vị trí pixel và cuộn nằm trong `slave/src/display_model.cpp` ở `ScreenFrame::clockText`, `text` và `scrollText`. Chạy kiểm tra native để giữ đúng chiều hàng/cột.
- Game nằm trong `slave/src/game_engine.cpp` và `slave/src/arcade_games.cpp`. `GameEngine::key` điều khiển menu và thao tác bằng keypad. `GameEngine::direction` nhận trục joystick. Hiệu chuẩn ADC, DHT11, PCNT và NVS ngoại vi ở `slave/src/peripherals.cpp` và `peripheral_model.cpp`.
- Trong VS Code terminal chạy `pio run -d slave -e totet-display-esp32` cho AP hoặc `pio run -d slave -e totet-display-esp32-ble` cho GATT. Kiểm cục bộ bằng `powershell -ExecutionPolicy Bypass -File RUN_TESTS.ps1 -Native -Browser`.
- Sửa lệnh offline trong `slave/src/local_command.cpp`, trang AP trong `local_control.cpp` và BLE trong `local_ble.cpp`. Sửa điều kiện Automation trong `components/rgb_light/automation_model.c`. UI dùng `web/index.html` và `web/js/dashboard.js`.
- Nghiệm thu radio dùng điện thoại và giữ Wi-Fi Windows trên mạng gia đình. [Lệnh, profile và đo ngoại vi](PERIPHERAL_TEST_GUIDE.md) · [Báo cáo trên board](../reports/V040_ALPHA2.md)

## V0.5 · camera và AI

- Đọc [chân hiện tại](PINOUT.md) trước các ghi chú V0.4. TCS3200 và HW-479 đã tháo. Trong slave/src/peripherals.cpp, HasTcs3200, apply, peripheralsTick và setEnabled khóa driver kể cả khi NVS cũ đã bật. Không đặt TOTET_HAS_HW479 trong build. Automation nhiệt độ và độ ẩm vẫn dùng worker cũ.
- components/vision/vision.c có supported, camera_task, capture, transfer, infer_task, vision_status và vision_chunk. Kiểm đồng thời camera modes ở renderUsb trong web/js/dashboard.js khi chỉnh kích thước. Xem giới hạn FRAME, RAM_RESERVE, EXT_RESERVE và cấp phát RGB trong engine.cpp. qr_safe.c xử lý lần resize đầu của quirc.
- components/vision/engine.cpp, engine_run, init và engine_unload quản lý model. cv.c có hsv, similar, cv_detect và pixel_art. Đổi ngưỡng HSV tại similar và ngưỡng chuyển động trong vòng lặp lưới 40×30. Đọc [quy tắc thêm model](AI_MODEL_DEPLOYMENT.md).
- Thay hành động LED và mapping cử chỉ ở automate và gestures trong vision.c. Thay gói ở shared/uart/iot_link.c hàm iot_config_valid cùng case TOTET_UART_IOT_CONFIG và render trong slave/src/main.cpp. Các lệnh chơi game đi theo TOTET_UART_GAME_COMMAND. Không dùng lệnh tùy ý qua UART.
- Giao diện ở web/index.html vùng vision-panel, web/css/dashboard.css nhóm vision-grid và web/js/dashboard.js hàm setupVision, watchVision, drawPreview. Simulator 501 khi cần board. Xem [chụp mẫu](VISION_STUDIO_GUIDE.md) và [train](CUSTOM_MODEL_TRAINING.md).

Chạy từ thư mục dự án trên máy đã có dependency. Các lệnh này không mở cổng COM.

```powershell
python scripts/model_zoo.py
powershell -NoProfile -ExecutionPolicy Bypass -File BUILD_FIRMWARE.ps1 -Profile n16r8-perf-none
python scripts/package_vision.py
& "$HOME/.platformio/penv/Scripts/pio.exe" run -d slave -e totet-display-esp32
python scripts/package_slave.py ap --partition-reference .local/v030-hw-perf/slave-com10-before.bin
$env:TOTET_CAPTURE_DIR = "$PWD/.local/vision-captures"
powershell -NoProfile -ExecutionPolicy Bypass -File RUN_TESTS.ps1 -Native -Browser
python tests/vision_fixtures.py
wsl -d Ubuntu-24.04 -- bash scripts/test_vision_fixtures.sh
```

Khi thay code, dùng phiên bản mới để tránh ghi đè gói cũ. Cập nhật cả banner SLAVE nếu thay SLAVE. Không dùng upload mặc định vì gói nghiệm thu chỉ được ghi app sau khi duyệt.
