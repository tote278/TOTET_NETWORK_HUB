# Pinout đề xuất cho Dual ESP32

| Tín hiệu | MASTER ESP32-S3 N16R8 | SLAVE ESP32-WROOM-32 dự kiến |
| --- | --- | --- |
| Dữ liệu MASTER → SLAVE | GPIO17 TX | GPIO33 RX |
| Dữ liệu SLAVE → MASTER | GPIO18 RX | GPIO32 TX |
| Tham chiếu | GND | GND |
| MAX7219 | | DIN 23, CLK 18, CS 27, cấp module theo đặc tả 5 V |
| Keypad ma trận 4×4 | | Hàng 13/14/16/17, cột 19/21/22/25 |

UART ứng dụng 3,3 V TTL, 115200 8N1. Mỗi board dùng USB riêng và chia sẻ GND. Kiểm mức logic MAX7219 theo module và cân nhắc chuyển mức 3,3 V → 5 V. MASTER COM20 qua CH343 và SLAVE COM10 qua CP210x đã được xác minh bằng chip/MAC. GPIO của bảng trên giữ nguyên. Kiểm đường dây thực và hướng FC16 trong bước tích hợp. [Bằng chứng phần cứng](../reports/V030_HARDWARE_PERFORMANCE.md) · [UART](MASTER_SLAVE_PROTOCOL.md).
