# Nghiên cứu tham khảo · 08/12/2026

Đã kiểm tra trang repository, metadata GitHub, README hoặc cấu hình build và endpoint advisory công khai. MAX RAM/Flash bên dưới là cấu hình hoặc số liệu tác giả ghi, chưa đo lại. Endpoint public trả danh sách rỗng cho cả 5 repo, nên tình trạng lỗ hổng và phụ thuộc vẫn UNKNOWN. Dự án hiện dùng mã triển khai riêng.

| Repository | License và push gần nhất UTC | Kiến trúc, framework, ESP32-S3 và tài nguyên |
| --- | --- | --- |
| [denzilrdz/esp32-s3-adblock](https://github.com/denzilrdz/esp32-s3-adblock) | MIT, 08/12/2026 | PlatformIO/pioarduino, Arduino-ESP32 3.3.12 trên IDF 5.5.5. DNS-over-TLS, cache PSRAM, blocklist, web và OTA. Pin N16R8 16 MB Flash, 8 MB octal PSRAM; số đo độc lập UNKNOWN |
| [s60sc/ESP32_AdBlocker](https://github.com/s60sc/ESP32_AdBlocker) | AGPL-3.0, 04/12/2026 | Arduino sketch, lwIP UDP, hàng đợi và cache PSRAM, LittleFS. README có cấu hình S3 N16R8, báo cache 1024 mục dùng 516 KiB PSRAM, 6,2 MB PSRAM có thể dùng cho blocklist khi điều chỉnh; bản 16 MB có LittleFS 9,5 MB |
| [fencercensor/esp32-s3-ad-block](https://github.com/fencercensor/esp32-s3-ad-block) | MIT, 20/09/2026 | Arduino CLI + core 3.3.11. DNS UDP bất đồng bộ 64 truy vấn chờ, hàng đợi PSRAM, index microSD. Target S3 8 MB OPI PSRAM, khuyến nghị Flash 16 MB; yêu cầu thêm microSD |
| [martin-ger/esp32_nat_router](https://github.com/martin-ger/esp32_nat_router) | Metadata GitHub không có license SPDX và root không có file LICENSE; push 21/11/2026 | ESP-IDF qua CMake/PlatformIO, thành phần NAT/firewall và nhiều môi trường target, có binary ESP32-S3. Phiên bản SDK chính xác/phép tái sử dụng và RAM runtime UNKNOWN |
| [maggogerka/esp32-wifi-observatory](https://github.com/maggogerka/esp32-wifi-observatory) | MIT, 19/07/2026 | ESP-IDF/CMake, APSTA, web cục bộ, phân tích kênh RSSI. Target S3; chưa xác minh version pin hoặc số đo RAM/Flash |

## Blocklist

- [HaGeZi](https://github.com/hagezi/dns-blocklists) có nhiều cấp và định dạng. GitHub báo GPL-3.0. So sánh bản nhỏ khi có benchmark trên target và điều kiện phân phối phù hợp.
- [StevenBlack/hosts](https://github.com/StevenBlack/hosts) có metadata MIT và các upstream khác nhau. Cần rà nguồn hợp nhất và tách format hosts khi kiểm thử.
- [OISD](https://oisd.nl/) công bố các biến thể theo kích thước. License tái phân phối chưa xác minh. V0.1 chỉ đóng gói ba tên miền dành cho kiểm thử .test.

## Quy trình và tài liệu nền

Đọc phương pháp của Matt Pocock để dùng test theo hành vi, thu nhỏ bài tái hiện, làm rõ domain và ghi handoff. Tra tài liệu ESP32-S3 và tài liệu PlatformIO về CMake, build profile và target ESP-IDF. [mattpocock/skills](https://github.com/mattpocock/skills) · [ESP-IDF](https://github.com/espressif/esp-idf) · [ESP32-S3 Programming Guide](https://docs.espressif.com/projects/esp-idf/en/v5.5.4/esp32s3/) · [PlatformIO ESP-IDF](https://docs.platformio.org/en/stable/frameworks/espidf.html).

