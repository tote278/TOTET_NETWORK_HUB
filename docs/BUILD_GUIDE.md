# Build bằng PlatformIO

Mở `D:\esplocal\TOTET_NETWORK_HUB` trong VS Code. Môi trường mặc định là `totet-s3-base`; `totet-s3-n16r8` dành cho board có 16 MB Flash và PSRAM octal. `platformio.ini` dùng platform `espressif32@6.12.0` đã có, giữ `framework = espidf` và tái tạo tài nguyên web trong thư mục build.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\BUILD_FIRMWARE.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\BUILD_FIRMWARE.ps1 -Profile n16r8
```

Script kiểm tra package trước khi gọi `pio run`. Dùng terminal có sẵn của PlatformIO để chạy `pio project config`, `pio pkg list --global` và `pio system info`. Khi PowerShell có lỗi CP1252 ở output cây package, đặt `$env:PYTHONIOENCODING = 'utf-8'` cho phiên hiện tại.

## Kiểm kê máy ngày 08/12/2026

| Công cụ | Bằng chứng |
| --- | --- |
| VS Code | 1.107.1 trong danh sách ứng dụng Windows. Extension `platformio.platformio-ide-3.3.4-win32-x64` |
| PlatformIO | Core 6.1.18, Python riêng 3.11.7, `C:\Users\developer\.platformio`; platform Espressif32 6.12.0 có board ESP32-S3 DevKitC-1 |
| Package hiện có | Arduino-ESP32 2.0.17, Xtensa GCC 8.4 cho ESP32 gốc, esptool package 2.40900.250804, SCons, mklittlefs, mkspiffs, mkfatfs và PIO Home |
| Arduino IDE | Windows liệt kê 2.3.11. Arduino15 có ESP32 Arduino Core 3.3.12 và SDK ESP32-S3 dựa trên IDF 5.5.5, GCC tool package `esp-x32/2601`, esptool 5.3.1 |
| Thư viện | PlatformIO có 0 thư viện global. Arduino Core có WiFi, AsyncUDP, DNSServer, WebServer, ESPmDNS, Preferences, FS/LittleFS, ArduinoOTA và Update. Sketchbook có các thư viện Modbus/RS485, DHT, LCD, Keypad, Servo và PID |
| Kiểm tra tương thích Arduino SDK | Các translation unit C vượt qua `xtensa-esp32s3-elf-gcc -fsyntax-only` với bộ header ESP32-S3 có sẵn. Link, startup Arduino, partition, boot và tính năng Kconfig cần một kiểm tra riêng nếu sau này chuyển hỗ trợ Arduino |

Lựa chọn hiện tại giữ ESP-IDF. Arduino Core cung cấp FreeRTOS, lwIP và nhiều API ESP-IDF dưới dạng SDK dựng sẵn. Việc chuyển sang Arduino sẽ thay entry point, cách liên kết, cấu hình build và hành vi khởi động. Hai bộ Arduino cài trên máy cũng khác major version. Arduino IDE là phương án dự phòng cho một firmware được kiểm chứng riêng với core tương ứng.

## Ước tính phụ thuộc được phê duyệt trước khi cài

Metadata Windows lấy từ PlatformIO Registry. Dung lượng giải nén là số ước lượng của registry và còn phụ thuộc gói, kiến trúc và file tạm.

| Package | Lý do | Tải MB | Giải nén MB |
| --- | --- | ---: | ---: |
| `framework-espidf@3.50500.0` | ESP-IDF 5.5.0, CMake và component | 73.6 | 403.2 |
| `toolchain-xtensa-esp-elf@14.2.0+20241119` | Compiler chính ESP32-S3 | 380.8 | 1262.0 |
| `toolchain-riscv32-esp@14.2.0+20241119` | Platform 6.12.0 yêu cầu tự động cho S3 ULP | 668.7 | 2475.9 |
| `tool-cmake@3.30.2` và `tool-ninja` | Cấu hình và sinh build graph | 30–31 | 185–187 |
| `toolchain-esp32ulp`, `tool-esp-rom-elfs` | ULP và ROM ELF theo dependency của platform | 19.6 | 46.6 |
| `tool-mconf`, `tool-idf` | Công cụ Windows theo dependency của platform | 0.9 | 1.3 |
| `tool-xtensa-esp-elf-gdb`, `tool-riscv32-esp-elf-gdb` | Platform 6.12.0 kéo cả hai debugger cho ESP-IDF | 49.3 | 143.4 |

Tổng khoảng **1,22 GB tải** và **4,52 GB giải nén**, chưa tính cache tạm và môi trường Python ESP-IDF riêng. Có thể cần khoảng 5,8 GB trống tại thời điểm cài. Các gói đã được cài qua PlatformIO theo phê duyệt. [PlatformIO ESP-IDF](https://docs.platformio.org/en/stable/frameworks/espidf.html) · [Platform Espressif32](https://docs.platformio.org/en/stable/platforms/espressif32.html) · [Registry của framework](https://registry.platformio.org/tools/platformio/framework-espidf).

Sau khi build thành công, chạy `PACKAGE_RELEASE.ps1 -Profile base` hoặc `-Profile n16r8` để xuất các binary, manifest, SHA-256, kết quả xác minh image/asset và ZIP. Artifact hiện ở `artifacts/firmware/<version>/<profile>/` và `artifacts/release/`.


## Kết quả cài và build

PlatformIO đo được **1.224.934.066 byte archive** và **4.428.492.338 byte file package**, thêm môi trường Python ESP-IDF riêng **57.917.096 byte**. Nhóm tự động bao gồm OpenOCD. PlatformIO tái sử dụng esptool, SCons, Arduino và compiler đã có cho ESP32 gốc. [Kiểm kê sau cài](../reports/PLATFORMIO_DEPENDENCIES.json).

Giữ pin 6.12.0/ESP-IDF 5.5.0. Pre-script chặn Git discovery đi ra khỏi package registry để tránh đọc repo cha, còn CMake include component môi trường PlatformIO. `scripts/verify_firmware.py` đọc image thật, kiểm tra flash header, checksum, app descriptor, partition MD5/range và ba blob gzip nằm trong segment. Dòng HARDWARE chung của PlatformIO có thể in tên board mặc định N8; xác minh 4/16 MB dựa trên image header và SDK config theo profile.