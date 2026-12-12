# Pinout TOTET Dual ESP32

| Tín hiệu | MASTER ESP32-S3 N16R8 | SLAVE ESP32-D0WD-V3 |
| --- | --- | --- |
| Dữ liệu MASTER → SLAVE | GPIO17 TX | GPIO33 RX |
| Dữ liệu SLAVE → MASTER | GPIO18 RX | GPIO32 TX |
| Tham chiếu | GND | GND |
| MAX7219 | | DIN 23, CLK 18, CS 27, cấp module theo đặc tả 5 V |
| Keypad ma trận 4×4 | | Hàng 13/14/16/17, cột 19/21/22/25 |

UART ứng dụng 3,3 V TTL, 115200 8N1. Mỗi board dùng USB riêng và chia sẻ GND. Kiểm mức logic MAX7219 theo module và cân nhắc chuyển mức 3,3 V → 5 V. MASTER COM20 qua CH343 và SLAVE COM10 qua CP210x đã được xác minh bằng chip/MAC. GPIO của bảng trên giữ nguyên. Kiểm đường dây thực và hướng FC16 trong bước tích hợp. [Bằng chứng phần cứng](../reports/V030_HARDWARE_PERFORMANCE.md) · [UART](MASTER_SLAVE_PROTOCOL.md).

## Phần cứng V0.5 · 12/12/2026

Nhận diện hai cổng MASTER bằng Hardware ID trên laptop. Cổng nạp UART dùng CH343 `1A86:55D3`, serial `REPLACE_USB_SERIAL`. Cổng native cho thấy `303A:1001` (USB Serial/JTAG, serial trùng MAC MASTER) khi board ở vai trò USB device. Dùng cổng native với đầu OTG để thử webcam trong chế độ host. Số COM do Windows cấp có thể thay đổi. Vị trí trái/phải phụ thuộc cách cầm board.

MASTER có hai cổng Type-C, CH343 COM20, anten rời, mạch mở rộng GPIO, Flash 16 MiB và PSRAM 8 MiB. Đã đo 5 V ở jack ngoài theo người dùng. **UNKNOWN** VBUS native, giới hạn dòng và đường cấp nguồn webcam. [Quy trình USB](USB_CAMERA_GUIDE.md). Không gán chức năng khác cho GPIO19/20 của MASTER. GPIO19 của keypad thuộc SLAVE riêng.

| Board | Chân | Quyền sử dụng trong candidate |
|---|---|---|
| MASTER | 19 D−, 20 D+ | Dành cho native USB OTG. Khởi tạo Host sau xác nhận điện. Camera OFF khi boot |
| MASTER | 8, 9, 10 | Đã tháo HW-479. Không bật LEDC. Giữ mã nguồn |
| MASTER | 11, 12 | Hai buzzer không sử dụng |
| SLAVE | 5, 26, 36 | Đã tháo TCS3200/GY-31. Trống, chưa tái gán. GPIO5 là strapping, GPIO36 chỉ input. Vô hiệu theo HasTcs3200 kể cả sau khi đọc NVS cũ |

## Ngoại vi còn dùng

| Board | Ngoại vi và chân | Resource dự kiến | Điều kiện kiểm tra |
| --- | --- | --- | --- |
| SLAVE COM10 | Joystick VRX GPIO34, VRY GPIO35 | ADC1 kênh 6 và 7, 12 bit | Tín hiệu trong miền 3,3 V, kiểm min/center/max bằng module thật |
| SLAVE COM10 | Joystick SW GPIO39 | Input polling | Pull-up ngoài về 3,3 V. Xác nhận trạng thái thả/nhấn trước khi bật driver SW |
| SLAVE COM10 | DHT11 DATA GPIO4 | Open-drain và RMT RX kênh 0 | Xác minh module, nguồn và điện áp pull-up DATA. Datasheet Aosong nêu VCC 3,5–5,5 V cho linh kiện trong tài liệu. Module 3,3 V cần đặc tả của module. Giữ DATA phía ESP32 trong mức logic 3,3 V |

Joystick, DHT11, UART, MAX7219 và keypad giữ nguyên chân. Bản đang chạy V0.4 có thể vẫn đọc cờ GY-31 từ NVS cho đến khi nạp candidate SLAVE đã duyệt. Cờ bị che trong RAM khi khởi động V0.5, không xóa NVS. [ESP32 GPIO](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32/api-reference/peripherals/gpio.html) · [DHT11](https://media.digikey.com/pdf/Data%20Sheets/Adafruit%20PDFs/DHT11_ProdManual.pdf)
