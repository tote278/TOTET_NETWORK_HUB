# Kiến trúc

- `main` khởi tạo NVS, ESP-NETIF, event loop, Wi‑Fi, DNS và HTTP. `config_manager` giữ cấu hình quản trị và Wi‑Fi trong một NVS blob có schema.
- `system_manager` cung cấp uptime, reset reason, heap nội, PSRAM, Flash vật lý, độ dài ảnh, watchdog và nhật ký hệ thống vòng 32 mục.
- `wifi_manager` quản lý AP WPA2, STA DHCP, SNTP và scan. ESP-NETIF lưu DNS theo interface. DNS nhận địa chỉ và subnet của STA cùng tối đa hai upstream DHCP IPv4.
- `security` xử lý PBKDF2, session và CSRF. HTTP phục vụ ba asset gzip trong flash.
- `dns_core` chứa parser bounded, engine rule/cache, trao đổi BSD socket tái sử dụng cho fixture host và DNS TCP length framing. `dns_service` dùng một listener, ba worker và hàng đợi bốn công việc. Traffic chỉ đến từ IPv4 on-link của STA thuộc mạng riêng. Timeout 450 ms mỗi lần trao đổi upstream, đóng TCP client sau một truy vấn.
- `dns_service` xử lý whitelist trước deny/import, rồi đọc cache TTL/LRU hoặc forward. Cache chỉ giữ trả lời dương chuẩn; TTL được giảm theo thời gian đã lưu. Service hủy cache và bỏ kết quả cũ khi địa chỉ, subnet hoặc upstream thay đổi. Bộ đếm domain/IP và log lưu trong RAM, xóa khi tắt ghi log.
- `dns_policy` chuẩn hóa và tạo sorted index ngoài critical section. Chỉ thay bản đang dùng sau khi kiểm tra toàn bộ, lưu một NVS blob và commit. V0.2 bổ sung phân vùng riêng. Firmware bắt đầu với imported list rỗng. Kết quả benchmark host cho phép chọn giới hạn 256/2048 dòng dữ liệu theo profile và PSRAM thực.
- `simulator` dùng Flask trên loopback và dữ liệu xác định riêng. `web` dùng chung schema và chuyển nhãn theo runtime. Polling 5 giây. Dữ liệu firmware đến từ xử lý runtime, số đo thiếu hiển thị N/A.

## Phạm vi V0.2

DNS IPv4 UDP/TCP 53 trên STA, truy vấn kiểu chuẩn có một question. Request tối đa 1232 byte, response upstream TCP tối đa 4096 byte, ba worker. Cache 20 slot base hoặc 96 khi có PSRAM. Thống kê lưu 24 bucket giờ kể từ boot, theo dõi tối đa 16 domain bị chặn và 24 IP, Query Log 32 mục. Failover yêu cầu DHCP cấp upstream thứ hai khác địa chỉ thứ nhất.

V0.3 dành cho discovery LAN, Wi‑Fi overlap, Wake-on-LAN và endpoint monitor. Yêu cầu tổng hợp V0.4 ưu tiên ngoại vi, game, Bluetooth/offline và automation theo thứ tự trong checkpoint.


## Bổ sung V0.2.1

TCI1 dùng hostname đảo byte, front-coding theo block 16 và thư mục offset. Tra theo exact/suffix không dùng Bloom để quyết định block. HTTP chuyển quyền sở hữu buffer đã xác minh vào policy. Flash giữ nguyên phân vùng. V0.2.1 ghi compact vào key khác text; rollback xóa key compact rồi dùng text. Upstream chọn địa chỉ thủ công đã lưu hoặc DHCP. DNS giới hạn phản hồi qua dấu vết outbound in-flight, kèm SERVFAIL khi truy vấn quay lại tạo vòng lặp.

## V0.3 đang phát triển

MASTER tiếp tục sở hữu Wi-Fi, REST, quản trị và DNS. Lớp runtime kiểm tra lại lọc tại thời điểm publish và tách generation của mạng khỏi revision cache khi policy chuyển trạng thái. Host compiler xử lý feed đã ghim và loại rule có điều kiện trình duyệt trước khi đưa vào DNS. [AdBlock Engine](ADBLOCK_ENGINE.md) · [Blocklist](BLOCKLIST_MANAGEMENT.md).

`shared/uart` cung cấp wire codec và kiểm protocol, key mapping, preset. MASTER dev.2 chạy UART ở task riêng và qua REST trả status/revision từ SLAVE. SLAVE Arduino tự nhận phím, render và lưu cấu hình. Cả hai đã qua build, còn phiên thử thật hai board. Browser Shield nằm ở `browser_extension/` và không yêu cầu thay DNS/flash. [Giao thức](MASTER_SLAVE_PROTOCOL.md) · [Smart Display](SMART_DISPLAY.md) · [Browser Shield](BROWSER_SHIELD.md).

## V0.4 alpha.1

SLAVE giữ vòng lặp ưu tiên UART và keypad, chỉ một renderer ghi MAX7219. `peripherals.cpp` lập lịch ADC mỗi 20 ms, RMT DHT11 mỗi ≥2,5 giây và bốn cửa sổ PCNT cho TCS3200. RMT/PCNT thu tín hiệu phần cứng và vòng lặp kiểm kết quả theo deadline. Cấu hình/slave calibration ghi một blob theo thao tác người vận hành vào `totet-iot`. Joy state mặc định `unverified` đến khi kiểm đầu vào. Game có bước logic 105/160/230 ms, dùng mảng thân 256 ô, tối đa ba bước bắt kịp/vòng và render dùng framebuffer chung. Game mode giữ nguyên preset nền khi chơi.

MASTER nhận `IOT_SAMPLE` đã kiểm schema sau khi thấy capability `0x40`. `IOT_REQUEST` tối đa mỗi giây và game command dùng hàng đợi/ACK/NACK hiện có. Mẫu cũ không xuất số đo lên UI. Preview game chỉ poll khi xem trang, đọc framebuffer xác nhận từ kênh display đang có. RGB dùng task riêng sở hữu LEDC, queue một công việc, thời hạn auto-off và duty 0 khi tắt. REST mới nằm sau xác thực quản trị và kiểm CSRF cho lệnh ghi. [UART](MASTER_SLAVE_PROTOCOL.md) · [Kiểm ngoại vi](PERIPHERAL_TEST_GUIDE.md) · [Phát triển game](GAME_DEVELOPMENT.md)

## V0.5 · xử lý độc lập trên S3

- Probe có xác thực và xác nhận điện mới tạo camera_task, usb_task và driver UVC. Capture chỉ kiểm khung và sao chép vào vị trí mới nhất trong PSRAM. Bỏ khung khi khóa bận. Bộ đệm URB do USB Host quản lý. Hàng đợi AI không tăng theo số ảnh.
- infer_task chạy core 1, ưu tiên 1, engine_run giải mã JPEG, xử lý ROI và chạy ESP-DL single core hoặc CV. Sau mỗi lần chạy nghỉ tối thiểu 200 ms và ít nhất hai lần thời gian làm việc khi xử lý lâu. Một model active, kiểm hạn mức trước khi chạy. USB và AI dùng bộ đệm riêng. seq và revision tránh ghép kết quả cũ sau đổi cấu hình.
- preview dùng một HTTP request bất đồng bộ tại một thời điểm. JPEG đã phân tích và box có cùng ID. Console gọi các endpoint có xác thực. Browser không thực hiện nhận diện. Dữ liệu mặt không được đăng ký, không gửi dịch vụ bên ngoài.
- UART IOT_CONFIG_VISION mã phụ 7 mang kiểu, số giây và tối đa 32 byte ASCII hoặc 32 cột. SLAVE từ chối lúc game hoặc chẩn đoán chiếm màn hình. Các sự kiện cử chỉ đi qua allowlist game và display hiện hữu. Không có kênh điều khiển mạng từ Vision.
- [Studio](VISION_STUDIO_GUIDE.md) · [Model](AI_MODEL_DEPLOYMENT.md) · [Kiểm thử](../reports/V050_TEST_REPORT.md)
