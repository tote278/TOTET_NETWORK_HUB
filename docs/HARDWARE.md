# Phần cứng ESP32-S3

Cấu hình tham chiếu N16R8 có 16 MB Flash và 8 MB PSRAM octal. Xác nhận nhãn module trước khi chọn profile. `totet-s3-base` dùng Flash 4 MB DIO và RAM nội. `totet-s3-n16r8` dùng Flash 16 MB DIO, PSRAM octal và tùy chọn boot khi không tìm thấy PSRAM. Khi không có PSRAM, giới hạn DNS trở về cấu hình base.

| Vùng | Offset | Dung lượng |
| --- | --- | --- |
| Bảng phân vùng | `0x8000` | 4 KiB vùng dành cho bảng |
| NVS cấu hình | `0x9000` | 24 KiB |
| PHY | `0xf000` | 4 KiB |
| App factory | `0x10000` | 3 MiB |
| NVS DNS V0.2 | `0x310000` | 256 KiB |

Bảng V0.2 kết thúc tại `0x350000`, vừa Flash 4 MB. Bootloader và firmware ảnh ESP32-S3 đã kiểm tra checksum, SHA-256 và flash header 4/16 MB. V0.1 giữ nguyên bố cục ngoại trừ chưa có NVS DNS. Chưa có OTA slot.

Flash thật, PSRAM, USB serial, boot AP/STA và hiệu năng DNS trên board còn UNKNOWN. GPIO cho OLED, SD, W5500, nút và cảm biến để trống khi chưa có schematic/board cụ thể.

