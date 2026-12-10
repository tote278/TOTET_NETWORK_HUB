# Pinout TOTET Dual ESP32

| Tín hiệu | MASTER ESP32-S3 N16R8 | SLAVE ESP32-WROOM-32 dự kiến |
| --- | --- | --- |
| Dữ liệu MASTER → SLAVE | GPIO17 TX | GPIO33 RX |
| Dữ liệu SLAVE → MASTER | GPIO18 RX | GPIO32 TX |
| Tham chiếu | GND | GND |
| MAX7219 | | DIN 23, CLK 18, CS 27, cấp module theo đặc tả 5 V |
| Keypad ma trận 4×4 | | Hàng 13/14/16/17, cột 19/21/22/25 |

UART ứng dụng 3,3 V TTL, 115200 8N1. Mỗi board dùng USB riêng và chia sẻ GND. Kiểm mức logic MAX7219 theo module và cân nhắc chuyển mức 3,3 V → 5 V. MASTER COM20 qua CH343 và SLAVE COM10 qua CP210x đã được xác minh bằng chip/MAC. GPIO của bảng trên giữ nguyên. Kiểm đường dây thực và hướng FC16 trong bước tích hợp. [Bằng chứng phần cứng](../reports/V030_HARDWARE_PERFORMANCE.md) · [UART](MASTER_SLAVE_PROTOCOL.md).

## Ngoại vi V0.4

| Board | Ngoại vi và chân | Resource dự kiến | Điều kiện kiểm tra |
| --- | --- | --- | --- |
| SLAVE COM10 | Joystick VRX GPIO34, VRY GPIO35 | ADC1 kênh 6 và 7, 12 bit | Tín hiệu trong miền 3,3 V, kiểm min/center/max bằng module thật |
| SLAVE COM10 | Joystick SW GPIO39 | Input polling | Pull-up ngoài về 3,3 V. Xác nhận trạng thái thả/nhấn trước khi bật driver SW |
| SLAVE COM10 | DHT11 DATA GPIO4 | Open-drain và RMT RX kênh 0 | Xác minh module, nguồn và điện áp pull-up DATA. Datasheet Aosong nêu VCC 3,5–5,5 V cho linh kiện trong tài liệu. Module 3,3 V cần đặc tả của module. Giữ DATA phía ESP32 trong mức logic 3,3 V |
| SLAVE COM10 | TCS3200 S2 GPIO26, S3 GPIO5, OUT GPIO36 | PCNT0, cửa sổ 25 ms | GPIO5 là strapping. Kiểm reset lạnh với module và đo mức OUT. S0=3V3, S1=GND cho 20%. LED=3V3 nếu active-high. Không có OE rời theo mô tả phần cứng |
| MASTER COM20 | HW-479 R GPIO8, G GPIO9, B GPIO10, cathode chung GND | LEDC low-speed timer 0, channel 0–2 | Xác nhận điện trở hạn dòng theo từng kênh và cathode chung trước khi bật PWM |
| MASTER COM20 | Active GPIO11, passive GPIO12 | Dự kiến driver riêng | Chưa xác minh điện áp, dòng và transistor/MOSFET. Candidate chưa cấu hình hai chân này |

Kiểm tĩnh không thấy pin mới trùng UART, keypad, LED Matrix hoặc remap GPIO đang dùng. GPIO34/35/36/39 là input-only và thiếu pull-up/pull-down phần mềm. SPI3 gửi MAX7219 bằng MOSI/CLK/CS, MISO bỏ trống nên GPIO19 vẫn thuộc keypad. GPIO5 cần đo/boot thử với module theo đúng dây đã nêu. Các driver SLAVE mặc định tắt và PWM MASTER chỉ được cấu hình sau lệnh có xác nhận của quản trị viên. [ESP32 GPIO](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32/api-reference/peripherals/gpio.html) · [TCS3200](https://look.ams-osram.com/m/664723bdb31f55db/original/TCS3200-DS000107.pdf) · [DHT11](https://media.digikey.com/pdf/Data%20Sheets/Adafruit%20PDFs/DHT11_ProdManual.pdf)
