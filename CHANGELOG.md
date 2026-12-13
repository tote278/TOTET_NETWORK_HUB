# Changelog

## 0.5.0-alpha.1-bridge3 · 2026-12-13

- Camera Studio trên Dashboard MASTER điều khiển webcam và chọn model inference. Bridge Windows chạy trong System Tray và dùng phiên xác thực riêng.
- Nghiệm thu Jieli MJPEG 352×288. Cốc Cốc qua 10 lượt bật/tắt, kết nối lại và mở lại trình duyệt. Cat chạy trên ESP32-S3 khoảng 309 ms ở một mẫu.
- Bản xuất bản cấu hình MAC MASTER cục bộ. Firmware đã nghiệm thu phát hành trên GitHub Releases kèm checksum.


## 0.5.0-alpha.1-qr1 · 2026-12-12

Candidate tích hợp USB Host UVC, ESP-DL, Color Lab và tracking trên MASTER. Kho 25 model, năm trang Vision, rule LED/gesture, fixture và công cụ dataset. Đã chặn lỗi quirc resize đầu và giới hạn kích thước đầu ra JPEG. SLAVE alpha.1 tắt GY-31, nhận overlay tạm. HW-479 và buzzer không khởi tạo. Chưa nạp. [Bằng chứng](reports/V050_TEST_REPORT.md).

## 0.4.0-alpha.2-time.1 · 2026-12-11

- MASTER thử NTP dự phòng sau 20 giây chưa nhận thời gian, giữ thử lại có giới hạn cho đến khi đồng bộ và ghi sự kiện thời gian đã hợp lệ. SLAVE tiếp tục nhận UTC epoch qua UART và hiển thị UTC+7. [Kiểm thử](reports/V040_ALPHA2.md)

## 0.4.0-alpha.2 · 2026-12-11

- SLAVE có thêm Paddle, Bricks, Runner, Orbit, Road, Glide và Stack, menu joystick/keypad, điểm cao lưu NVS và chế độ LED đọc nhiệt độ, độ ẩm, tên màu.
- MASTER thêm điều khiển và hiệu chuẩn ngoại vi, đồng bộ màu RGB, điều khiển game và Automation với ngưỡng, thời gian giữ, tự tắt RGB và thông báo LED tạm thời.
- SLAVE có hai profile radio theo ngân sách Flash đang dùng. Profile AP phục vụ dashboard offline. Profile BLE dùng GATT bảo vệ bằng mã ghép cặp. Gói app-only giữ layout hiện có. [Kết quả](reports/V040_ALPHA2.md)

## 0.4.0-alpha.1 · 2026-12-10

- SLAVE bổ sung driver joystick ADC1, DHT11 qua RMT và TCS3200 qua PCNT, cấu hình từng ngoại vi và hiệu chuẩn local. MASTER hiển thị telemetry trên trang Ngoại vi và điều khiển RGB PWM từ phiên quản trị.
- SLAVE có Trail và Loop trên LED 32×8, chạy bằng keypad hoặc joystick đã xác nhận. Game Center đọc trạng thái và framebuffer từ thiết bị. Candidate đã build và chưa nạp. [Kiểm thử V0.4](reports/V0.4_TEST_REPORT.md)

## 0.3.0-dev.3-display.3 · 2026-12-10

- SLAVE có glyph 5×8 cho chữ và 6×8 cho số. HH:MM dùng bố cục 32 cột cố định, DD/MM/YYYY và chữ chạy cuộn nối vòng qua toàn bộ khung. Gói app-only và preview được chuẩn bị để nghiệm thu trên COM10.

## 0.3.0-dev.3-display.2 · 2026-12-10

- SLAVE dùng SPI chỉ ghi để giữ cột GPIO19 của keypad ở chế độ pull-up. Thử app-only COM10, ROM khớp digest, người dùng xác nhận keypad và đọc được giờ, ngày, chữ. [Báo cáo](reports/V030_DISPLAY_RELIABILITY.md)

## 0.3.0-dev.3-display.1 · 2026-12-10

- SLAVE dựng đồng hồ HH:MM có dấu hai chấm chớp, ngày DD/MM/YYYY cuộn và chữ chạy theo thời gian monotonic. SPI FC‑16 dùng GPIO hiện tại với chỉnh orientation và các mẫu tự kiểm.
- Studio có preview 32×8, mẫu framebuffer do SLAVE gửi, editor glyph 3×5 và timeline tối đa ba frame có thời lượng. Candidate MASTER hỗ trợ các lệnh UART này. Gói SLAVE app-only và gói MASTER xác minh riêng. [Báo cáo](reports/V030_DISPLAY_RELIABILITY.md)

## 0.3.0-dev.3 · 2026-12-10 · các bản thử performance

- Đo DNS bằng histogram theo UDP/TCP và kết quả cached/blocked, cung cấp REST cho phân rã thời gian. Hai build N16R8 MIN_MODEM/NONE chưa nạp.
- MASTER và SLAVE đã nạp dev.2 app-only, xác minh UART, ACK/NACK, NTP và lệnh Studio qua REST. Browser Shield 0.3.1 cho phép chọn thêm website qua quyền từng site. [Bằng chứng](reports/V030_HARDWARE_PERFORMANCE.md).

## 0.3.0-dev.2 · 2026-12-10

- MASTER UART, SLAVE Arduino ESP32, keypad, MAX7219, clock UTC+7 và Smart Display Studio với preset và playlist giới hạn. Hai phía build offline, test phần cứng SLAVE còn mở.
- DNS Setup Assistant dẫn dùng IP hiện hành, nhận báo cáo resolver Windows, phát hiện đổi IP. Windows `DNS_CLIENT.ps1` cung cấp Status, Apply, Router và Reset.
- Bốn preset blocklist. Balanced 7.119 rule qua import/reboot trên MASTER dev.1, policy gốc đã khôi phục. Browser Shield unpacked cho Chromium với URL/cosmetic, whitelist, Reading Shield và element picker.
- MASTER đang chạy dev.1, xác minh in-flight khi hết pause. Windows Wi-Fi mặc định hỏi `.108` với IPv6 Internet kiểm được. [Bằng chứng](reports/V030_LIVE_IMPLEMENTATION.md).

## 0.3.0-dev.1 · 2026-12-10

- DNS xóa cache khi hiệu lực AdBlock đổi và xét lại quyết định ở lúc trả lời. Chặn phản hồi dương của query đang chờ nếu chính sách mới chặn.
- Workflow dữ liệu tách rule DNS khỏi URL/cosmetic/scoped, loại anchor bị `badfilter` hủy, bảo vệ hostname thiết yếu và ghi pin nguồn. UI compact hiển thị số domain riêng với cap byte.
- Codec UART v1 native và tài liệu Dual ESP32. Chưa có SLAVE firmware, UART runtime hay Device Manager trong build MASTER.
- Base và N16R8 được đóng gói dev. RC.4 vẫn chạy ở `192.0.2.108`; đọc LIVE xác nhận AdBlock hoạt động với TCI1 6.005 domain. [Bằng chứng](reports/ADBLOCK_RELIABILITY_DIAGNOSIS.md).

## 0.2.2-rc.4 · Live Validation · 2026-12-09

- Sửa đăng nhập RC.3 vượt deadline bằng worker cooperatively yielding, giữ nguyên định dạng mật khẩu và 120.000 vòng PBKDF2. Kiểm thử trên board cho thấy login trả 200, HTTP và DNS tiếp tục xử lý trong lúc hashing.
- Thêm DNS Setup Assistant và trạng thái sẵn sàng theo Wi-Fi, DNS listener, upstream và blocklist. Trang có kiểm tra trực tiếp và hướng dẫn hoàn nguyên.
- Nạp đúng app trên N16R8, xác minh DHCP restore và Wi-Fi last-known-good bằng SSID fixture không tồn tại. Gate import dưới tải, Wi-Fi fixture còn lại và stable release tiếp tục theo báo cáo LIVE.

## 0.2.2-rc.3 · Reliability Update · 2026-12-09

- Tách PBKDF2 khỏi HTTP task, xử lý tuần tự một lượt login và thêm `Server-Timing`. Giữ Host/Origin, CSRF, số vòng PBKDF2 và cookie hiện có.
- Bổ sung Wi-Fi trial và last-known-good, tự rollback, WPA2 recovery AP, handoff 90 giây, trạng thái association/DHCP/lease và reason code. Thêm mDNS STA `totet-hub.local`.
- Sửa resolver DHCP bị bỏ trống sau khi ghi lại chế độ, đồng bộ cả trạng thái runtime và listener. Thêm telemetry import TCI1 theo cửa sổ heap.
- V0.2.1 đã PASS kiểm thử TCI1 6.005 rule, đối chứng, NVS reboot và hồi phục policy. RC.3 đã build cả hai profile với phân vùng hiện tại, chờ phê duyệt nạp.

## 0.2.2-rc.1 · 2026-12-09

- Chuẩn hóa cổng mặc định `:80` khi kiểm tra Host và Origin. Công cụ laptop dùng authority không kèm cổng mặc định để kết nối V0.2.1.
- Xác minh Wi-Fi STA, HTTP và DNS trên V0.2.1 tại COM20 sau reboot. Candidate N16R8 đã build và xác minh, chờ phê duyệt trước khi nạp. Giữ nguyên partition và NVS schema.

## Kiểm thử board và công cụ host · 2026-12-09

- Nạp gói gốc V0.2.1 N16R8 và xác minh boot đến Wi-Fi setup trên COM20. Backup toàn bộ 16 MiB được đối chiếu với board trước migration đã phê duyệt. Giữ SHA-256 của sáu gói release.
- Thêm thu serial có lọc, smoke A/AAAA với direct upstream và số đo TTL/latency. Thêm workflow host tạo TCI1 từ HTTPS có SHA ghim, preview và upload xác thực.
- Thử A/B flash storage trên host với 20.000–200.000 domain, đối chiếu exact/suffix và phục hồi slot lỗi. Layout A/B ở giai đoạn đề xuất. LIVE, baseline DNS thực và V0.3 chờ hoàn tất provisioning và gate P0.

## 0.2.1 candidate · 2026-12-09

- Thêm TCI1 front-coded exact/suffix, tool tạo compact theo cap 32/64 KiB và metadata SHA-256. NVS chuyển chỉ mục sau khi xác minh, có rollback về blocklist text cũ.
- Loại upstream trùng nguồn hoặc Hub, phát hiện truy vấn DNS quay đầu bên trong LAN và hỗ trợ cấu hình manual primary/secondary với đường DHCP độc lập.
- Xóa cache khi đổi rule/upstream. Thêm API heap/stack, nhãn dự phòng/vòng lặp/cache, hướng dẫn khi chưa nhập danh sách và tạm dừng polling khi tab ẩn.
- Xác minh USB/ROM cho COM20 N16R8 bằng lệnh đọc. Bổ sung script smoke/soak có gate cho board và regression native/browser cho chức năng mới.
- Giữ partition và release V0.1.0/V0.2.0. PASS host/build, còn chờ kiểm thử runtime board trước khi coi là stable.

## 0.2.0 · 2026-12-08

- Thêm resolver DNS Wi‑Fi STA với UDP và TCP, forward qua upstream DHCP theo thứ tự, TCP fallback, kiểm tra ID/câu hỏi, TTL/LRU và timeout giới hạn.
- Thêm blocklist nhập atomic bằng NVS, whitelist/blacklist và pause theo thời gian. Tách partition `dns_rules` 256 KiB sau factory.
- Thêm thống kê cho phép/chặn, IP, domain, upstream, độ trễ, cache và Query Log có bộ lọc. Giữ frontend offline và bố cục desktop/mobile.
- Bổ sung kiểm thử mutation ASan/UBSan, loopback TCP/UDP, đối chiếu REST schema, smoke browser và benchmark danh sách hostname thật.
- Build và đóng gói base/N16R8 bằng PlatformIO kèm kiểm tra Flash layout, checksum và web gzip. Phần cứng chờ kiểm thử.

## 0.1.0 · 2026-12-08

- Khởi tạo hub ESP32-S3 với AP thiết lập, STA, NVS, auth và dashboard vi/en sáng/tối.
- Tạo simulator Flask và lõi parse DNS C cơ bản.
- Hoàn thành build PlatformIO cả base và N16R8. Giữ hai gói release V0.1.0 làm mốc.

