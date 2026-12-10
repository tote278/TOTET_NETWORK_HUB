# Hardware readiness · 09/12/2026

| Hạng mục | Kết quả | Bằng chứng |
| --- | --- | --- |
| USB và driver | PASS | Windows PnP `Status=OK`, USB-Enhanced-SERIAL CH343, VID:PID 1A86:55D3 |
| COM | PASS | PlatformIO liệt kê COM20 cho CH343, COM6/COM9 Bluetooth và COM1/COM2 là cổng ảo. Phiên trước không thấy USB UART. Chưa quan sát một lần rút/cắm mới trong phiên này |
| ROM sync không reset | FAIL | esptool 4.9.0 với `--before no_reset --no-stub flash_id` báo không nhận dữ liệu. Bằng chứng phù hợp với board đang ngoài chế độ bootloader |
| Chip và Flash | PASS | Lần thứ hai cho esptool chọn chế độ bootloader qua RTS/DTR. `--no-stub flash_id` nhận ESP32-S3 QFN56 rev v0.2, crystal 40 MHz, Flash 16 MB, nhà sản xuất 0x20, device 0x4018, bus quad, 3,3 V |
| PSRAM khai báo | PASS | ROM identification báo embedded PSRAM 8 MB (AP_3v3). Phù hợp cấu hình ESP32-S3R8 và N16R8. Usable PSRAM lúc boot V0.2.1 còn UNKNOWN |
| Serial | PASS / UNKNOWN | Mở thụ động COM20 115200 thành công. Không thấy dòng boot phù hợp bộ lọc trong 5 giây. Không suy ra tình trạng watchdog hay firmware đang chạy |
| Upload candidate | PASS artifact | Dùng `totet-s3-n16r8`. Manifest/partition kiểm tra qua file. Board chưa được ghi |
| Live smoke và soak | BLOCKED / UNKNOWN | Chờ người dùng duyệt ghi đúng profile, sau đó cấu hình Hub và xác minh IP. Soak 24–72 giờ cần quyền riêng |

Lệnh đọc nhận diện đã dùng `esptool.py --chip auto --port COM20 --baud 115200 --before default_reset --after hard_reset --no-stub --connect-attempts 2 flash_id`. Chỉ điều khiển tín hiệu boot/reset để đọc thông tin. Không dùng lệnh ghi Flash hoặc eFuse. MAC và nội dung serial thô không có trong báo cáo.

[ESP32-S3 datasheet](https://documentation.espressif.com/esp32_s3_datasheet_en.pdf) · [Kết quả smoke thụ động](hardware-2026-12-09.json) · [Hướng dẫn nạp và rollback](../docs/FLASH_GUIDE.md).

