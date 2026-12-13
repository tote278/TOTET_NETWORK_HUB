# TOTET NETWORK HUB

![V0.5 alpha](https://img.shields.io/badge/version-V0.5_alpha-157a6e) ![ESP32-S3 N16R8](https://img.shields.io/badge/MASTER-ESP32--S3_N16R8-263954) ![ESP-IDF 5.5](https://img.shields.io/badge/ESP--IDF-5.5-264b63)

**Tác giả · Trần Công Bách**

TOTET kết hợp DNS nội bộ, IoT, hiển thị tương tác và Embedded AI trên hai vi điều khiển ESP32. MASTER chạy Dashboard và suy luận tại biên. SLAVE điều khiển LED Matrix, nhận keypad và joystick, đọc DHT11. Camera Bridge trên Windows chuyển MJPEG và cung cấp model để MASTER nạp vào PSRAM.

## Kiến trúc

~~~mermaid
flowchart LR
    Browser["Dashboard trên trình duyệt"] <-->|"HTTP REST qua LAN"| Master["MASTER · ESP32-S3 N16R8"]
    Client["Máy khách trong LAN"] <-->|"DNS UDP và TCP"| Master
    Master <-->|"UART 115200 · TTL 3,3 V"| Slave["SLAVE · ESP32"]
    Slave --> Matrix["4 × MAX7219 · 32×8"]
    Inputs["Keypad · joystick · DHT11"] --> Slave
    Jieli["Webcam USB Jieli"] --> Bridge["Camera Bridge · Windows"]
    Bridge -->|"MJPEG xác thực · file model"| Master
    Master --> AI["ESP-DL · giải mã, ROI, suy luận"]
    UVC["USB UVC trực tiếp"] -.-> Master
~~~

![Dashboard MASTER ở chế độ LIVE, mục ngoại vi](artifacts/screenshots/dashboard-live-peripherals.png)

*Ảnh nghiệm thu ngoại vi V0.4 LIVE đã che địa chỉ LAN. Hai ảnh bên dưới dùng dữ liệu thử của simulator.*

[Simulator desktop](artifacts/screenshots/dashboard-desktop.png) · [Simulator mobile](artifacts/screenshots/dashboard-mobile.png)

## Tính năng và trạng thái V0.5 alpha

| Phân hệ | Trạng thái và phạm vi |
|---|---|
| DNS AdBlock và công cụ mạng | **PASS board** DNS UDP/TCP, cache TTL, policy, import TCI1 6.005 domain, NVS và các ca phục hồi đã ghi. Có trình quản lý blocklist, lịch sử truy vấn và chẩn đoán upstream. |
| Network Tools | Wi-Fi scan và chẩn đoán DNS có runtime. LAN discovery, Wake-on-LAN, network monitoring, MQTT, Robotics và OTA có giao diện hoặc fixture, phần runtime vẫn theo backlog. |
| MASTER và SLAVE | **PASS board** UART, đồng bộ giờ, LED Matrix 32×8, keypad, joystick và DHT11. Smart Display Studio và Game Center dùng tài nguyên trên board. |
| Camera Bridge | **PASS board** Jieli MJPEG 352×288, 10/10 lượt bật/tắt trên Cốc Cốc, kết nối lại và giữ phiên Dashboard khi Bridge xác thực riêng. |
| Vision Studio | **PASS chạy trên S3** Face, Person, Cat, Dog, Hand và Gesture. Kiểm Color Lab, Motion, QR và hình khối. Có ROI, Model Manager, Dataset Studio và cấu hình AI Automation. |
| Model và TinyML | Danh mục 25 model ghim checksum. Sáu adapter ESP-DL đã chạy trên board. Các mẫu TinyML ở giai đoạn tham chiếu và kiểm catalog. |
| Browser Shield | Tiện ích Chromium với bộ lọc URL/cosmetic, whitelist, Reading Shield và chọn phần tử. Quyền được cấp theo từng website. |
| USB UVC trực tiếp | **FAIL trong lượt thử webcam** Root port chưa báo attach. Khả năng chạy MJPEG Full-Speed trên board này còn **UNKNOWN**. |
| Kiểm thử dài hạn | **UNKNOWN** Độ chính xác theo tập dữ liệu có nhãn, soak dài hạn, đổi Wi-Fi và các mode webcam ngoài mẫu đã thử. |

[Kiểm thử V0.5](reports/V050_TEST_REPORT.md) · [Checkpoint](CHECKPOINT.md) · [Changelog](CHANGELOG.md) · [Backlog](BACKLOG.md)

## Phần cứng

| Thiết bị | Cấu hình đã dùng |
|---|---|
| MASTER | ESP32-S3 N16R8, Flash 16 MiB, PSRAM 8 MiB, profile *n16r8-perf-none* |
| SLAVE | ESP32-D0WD-V3, Flash 4 MiB. Hai board nối chung tham chiếu GND |
| UART | MASTER TX GPIO17 → SLAVE RX GPIO33. MASTER RX GPIO18 ← SLAVE TX GPIO32. 115200 8N1, TTL 3,3 V |
| LED Matrix | SLAVE DIN GPIO23, CLK GPIO18, CS GPIO27. Kiểm mức logic và nguồn theo module |
| Keypad | SLAVE hàng 13/14/16/17, cột 19/21/22/25 |
| Joystick và DHT11 | SLAVE ADC X/Y GPIO34/35, SW GPIO39 cần pull-up ngoài. DHT11 GPIO4 |
| Webcam đã nghiệm thu | USB Jieli 4C4A:4A55 qua Windows DirectShow. Native USB của MASTER dùng GPIO19/20 |

Đối chiếu cổng, board, điện áp và sơ đồ trước khi nạp hoặc nối dây. Windows có thể cấp số COM khác trên mỗi máy. [Pinout](docs/PINOUT.md) · [Phần cứng](docs/HARDWARE.md)

## Cài đặt và build

Dùng PlatformIO với Espressif32 **6.12.0**, ESP-IDF **5.5.0** cho MASTER và Arduino-ESP32 **2.0.17** cho SLAVE. Trên Windows đã thử Python 3.12 và Cốc Cốc/Edge. Các phiên bản ESP-DL, UVC, JPEG và mDNS nằm trong cấu hình component và lockfile.

**Simulator**

~~~powershell
python -m pip install -r simulator/requirements.txt
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\START_SIMULATOR.ps1
~~~

Mở Dashboard trên cổng 8765 của localhost và tạo mật khẩu cho hồ sơ thử. Đổi cổng simulator bằng tham số `-Port` nếu Camera Bridge đang dùng cổng mặc định.

**Firmware**

~~~powershell
python scripts/fetch_vision_weights.py
pio run -e totet-s3-n16r8-perf-none
pio run -d slave -e totet-display-esp32
~~~

Script lấy sáu trọng số từ Espressif theo revision và SHA-256 đã ghim. Quy trình dựng lại danh mục đầy đủ có trong [AI Model Catalog](docs/AI_MODEL_CATALOG.md).

Tải gói và checksum tại [GitHub Releases](https://github.com/tote278/TOTET_NETWORK_HUB/releases). Chỉ dùng gói app-only trên flash layout khớp manifest. MASTER V0.5 dùng app offset `0x10000`. [Build](docs/BUILD_GUIDE.md) · [Flash](docs/FLASH_GUIDE.md) · [Rollback](docs/ROLLBACK.md)

**Camera Bridge và AI**

1. Cắm webcam Jieli và chạy `TOTET_CAMERA_BRIDGE.exe`. Gói dùng Python 3.12, pywin32 và FFmpeg DirectShow.
2. Cấu hình MAC Wi-Fi STA của MASTER theo [hướng dẫn One-Click](docs/ONE_CLICK_CAMERA.md). Bridge tìm IP qua mDNS, kiểm MAC và xác thực qua hồ sơ DPAPI khi đã ghép nối.
3. Mở Camera Studio của MASTER, chọn **Bật Camera**, rồi chọn model. ESP32-S3 chạy giải mã, xử lý ảnh và inference.

~~~powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\build_camera_bridge.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\RUN_TESTS.ps1 -Native -Browser
~~~

Kiểm thử mở rộng dùng GCC trong WSL và Node.js cho browser. [Camera Bridge](docs/CAMERA_BRIDGE.md) · [Vision Studio](docs/VISION_STUDIO_GUIDE.md) · [Dataset Studio](docs/CUSTOM_MODEL_TRAINING.md)

## Đo trên board

| Phép đo | Kết quả mẫu | Phiên |
|---|---:|---|
| Camera Studio trên Cốc Cốc | 10/10 lượt bật/tắt | bridge3 |
| Cat INT8 | 308,7 ms inference | bridge3 |
| Face INT8 | 392,4 ms inference | bridge2 |
| Person, Dog, Hand, Gesture | 280,4 / 299,8 / 346,1 / 158,4 ms inference | bridge2 |
| PSRAM còn trống khi chạy Face | 7.125.096 B | bridge2 |
| DNS UDP/TCP sau cập nhật | 23,8 / 19,4 ms | bridge3 |

Thời gian inference là từng mẫu trên ESP32-S3. [Báo cáo V0.5](reports/V050_TEST_REPORT.md) · [Benchmark và bộ nhớ](reports/V050_AI_BENCHMARK.md)

## Cấu trúc repository

| Đường dẫn | Nội dung |
|---|---|
| `main/`, `components/` | Firmware MASTER và tài nguyên nhúng |
| `slave/`, `shared/uart/` | Firmware SLAVE và giao thức nhị phân |
| `web/`, `simulator/` | Dashboard và simulator |
| `tools/` | Camera Bridge, launcher EXE và mẫu cấu hình |
| `models/catalog/`, `scripts/` | Manifest model, build, kiểm thử và công cụ chẩn đoán |
| `browser_extension/`, `filters/` | Browser Shield và dữ liệu lọc |
| `docs/`, `reports/`, `tests/` | Hướng dẫn, số liệu nghiệm thu và test |

## Known issues, roadmap và đóng góp

Sau khi MASTER khởi động lại, bật camera từ Dashboard để mở phiên mới. Khi VBUS hoặc native USB chưa được xác minh, sử dụng Bridge qua LAN. HTTPS quản trị, soak dài hạn, thêm thiết bị và cải tiến storage được theo dõi trong [Backlog](BACKLOG.md).

Khi báo lỗi, gửi phiên bản, profile, bước tái hiện và số liệu đã làm sạch. Ghi rõ kết quả simulator hay board. Dùng fixture cho test và giữ thông tin đăng nhập, ảnh cá nhân, model riêng và backup cục bộ. [SECURITY](docs/SECURITY.md) · [Thông báo bên thứ ba](docs/THIRD_PARTY_NOTICES.md)
