# TOTET Network Hub · Kiểm thử ESP32-S3 · 09/12/2026

Board hiện chạy **0.2.2-rc.4**. Bằng chứng nạp app-only, đăng nhập, mDNS, Wi-Fi last-good, DHCP, TCI1 đối chứng và peak heap nằm trong [Live Validation](LIVE_VALIDATION_2026-12-09.md).

Lượt Reliability Update sau đây đã đo thời gian đăng nhập và heap thật, nhập TCI1 6.005 domain, đối chiếu upstream và xác minh NVS sau reboot trên V0.2.1. Policy ban đầu đã được khôi phục. Candidate V0.2.2-rc.3 chờ phê duyệt. [Bằng chứng mới nhất](V022_RELIABILITY.md).

## Khôi phục truy cập sau provisioning · 13:11–13:17

Board đang chạy V0.2.1 N16R8. Dashboard hoạt động tại [http://192.0.2.109/](http://192.0.2.109/) trên Wi-Fi đã cấu hình. Địa chỉ này thuộc MAC STA `02:00:00:00:00:00` tại thời điểm kiểm tra. Các số đo theo UTC+07:00.

| Kiểm tra | Mong đợi | Thực tế | Thời điểm | Kết quả |
| --- | --- | --- | --- | --- |
| COM20 ở 115200 | Mở cổng USB-CH343 hiện tại | Lượt đầu `Access is denied` do tiến trình Arduino Serial Monitor giữ cổng. Đóng helper rồi mở được; giữ Arduino IDE mở | 13:11:45 | PASS sau FAIL |
| Khởi động lại có kiểm soát | ROM, bootloader và ứng dụng khởi động, AP có thể phục vụ trong lúc kết nối STA | Một reset RTS, ROM `0x1`, bootloader 5.5.0, Flash 16 MB, app offset `0x10000`, serial báo `TOTET-SETUP-E491` tại `192.168.4.1`. Không thấy panic hoặc reset lặp trong cửa sổ 34 giây | 13:12:17–13:12:51 | PASS |
| Xác thực Wi-Fi, địa chỉ STA và NVS qua reboot | Board tự vào Wi-Fi đã lưu, có địa chỉ thuộc router và trạng thái quản trị đã thiết lập | STA MAC trả ARP tại `192.0.2.109`, trả HTTP/DNS từ laptop. API public báo `setup_required=false`. V0.2.1 chỉ gọi kết nối STA nếu đọc cấu hình có SSID từ NVS và không đặt IPv4 tĩnh | 13:13:31–13:14:08 | PASS |
| Trạng thái giao diện | Xác minh AP khi boot và STA sau đó | Serial xác nhận AP khi boot. STA hoạt động sau đó. Firmware chuyển AP+STA sang STA bốn giây sau sự kiện có IP nếu STA còn online; không đọc được Wi-Fi driver mode trực tiếp trên ảnh release | 13:12–13:14 | PASS STA / UNKNOWN driver mode |
| Mã sự kiện Wi-Fi và DHCP trên UART | Có association event, disconnect reason và GOT_IP | Firmware mặc định WARN, callback bỏ qua `data` của disconnect và chỉ ghi event tổng quát. Không thấy reason code hoặc gói DHCP trên UART. HTTP/DNS qua STA và cấu hình ESP-IDF dùng DHCP xác nhận kết nối đã thành công trong lần đo | 13:12–13:14 | UNKNOWN đối với lỗi trước đó |
| HTTP dashboard và REST public | GET `/` và `/api/v1/auth/session` trả 200, mode firmware | HTTP 200, HTML TOTET 15.034 B sau ungzip; session `mode=firmware`. `/api/v1/system/status` và `/api/v1/system/health` trả 401 khi chưa login | 13:14:08 | PASS |
| Authority có cổng mặc định | `Host: 192.0.2.109` và `Host: 192.0.2.109:80` đều hợp lệ cho cùng địa chỉ | Cùng endpoint trả 200 khi bỏ cổng và 403 `host_rejected` khi ghi `:80`. Probe cũ tự thêm `:80`. Đã sửa nguồn web server và client, build candidate riêng | 13:14:08 | FAIL trên V0.2.1 / PASS regression host |
| DNS listener | A và AAAA có bản ghi qua UDP và TCP | Bốn truy vấn `example.com` trả RCODE 0, mỗi truy vấn hai bản ghi, không truncated | 13:13:51 | PASS |
| DNS lặp trên LAN | Các truy vấn lặp trả lời; đo TTL và độ trễ | 20/20 UDP A trả lời. TTL tối thiểu 7 → 5 sau 2,2 giây. p50/p95/p99 6,489/12,931/20,596 ms; 128,17 trả lời/s tuần tự cho mẫu nhỏ, chưa đo throughput bão hòa | 13:16:57 | PASS |
| REST cần phiên quản trị | Xem version, usable PSRAM, heap/stack, cache hit và cấu hình upstream | Lượt smoke cần login ghi `TimeoutError` mà log chưa phân tách giai đoạn. Public REST tiếp tục trả 200 sau đó. Chưa có số đo qua API bảo vệ | 13:16:36–13:16:57 | FAIL lượt đo / UNKNOWN số liệu |
| Chính sách DNS và P0 còn lại | Cache counter, upstream đối chứng, whitelist, blacklist, pause, import 6.005 rule, peak heap | Phiên này ưu tiên khôi phục truy cập. Chưa chạy các kiểm thử thay rule/cấu hình; chưa nạp candidate | Sau 13:16 | BLOCKED phiên quản trị / UNKNOWN phần cứng |

**Nguyên nhân xác nhận được.** Khi lưu Wi-Fi, firmware commit NVS rồi reboot sau 1,5 giây. Khi có IP STA, Wi-Fi Manager tắt AP thiết lập sau bốn giây. Vì vậy địa chỉ thiết lập `192.168.4.1` không còn là điểm vào khi Hub chuyển sang LAN. Bằng chứng lần thử hiện tại xác nhận NVS, association và kết nối IP đã hoạt động; thiếu log để xác định trạng thái kết nối trước lúc đo. Lỗi HTTP độc lập là so sánh chuỗi Host với IP thuần nên từ chối cổng mặc định `:80`, kể cả do công cụ tự tạo.

**Bản sửa trên máy.** V0.2.2-rc.1 chuẩn hóa `:80` ở Host và Origin trước khi kiểm tra IP/CSRF; giữ kiểm tra cổng khác, địa chỉ khác và origin khác. Công cụ laptop bỏ cổng mặc định trong URL để dùng được với V0.2.1 đang chạy. Tái hiện `403` trên board và unittest thất bại trước sửa. Sau sửa PASS 25 Python test, native gồm 20.000 mutation và ca HTTP authority, build và verify N16R8. Candidate app 909.216 B, SHA-256 `c837f16f266b12196b284ad3eea3104b50664091214e1f7f70db364ec9c0a324`. Bootloader và `partitions.bin` khớp SHA-256 V0.2.1. [Gói V0.2.2-rc.1 N16R8](../artifacts/release/totet-0.2.2-rc.1-n16r8.zip).

## Thiết kế khôi phục AP sau lỗi STA

Giữ `pending` và `last-known-good` trong một bản ghi NVS có schema, tránh thay cấu hình đang dùng trước khi thử thành công. Khi người dùng lưu, giữ AP quản trị WPA2 trong lúc thử STA. Dashboard qua AP hiện riêng trạng thái tìm mạng, association, xác thực, đợi DHCP và IP mới. Sau khi có IP, giữ AP trong cửa sổ bàn giao có giới hạn để người dùng thử đường dẫn STA. Sau số lần thử hoặc deadline định trước, hoàn nguyên cấu hình tốt đã biết và giữ AP cho quản trị. Mất lease cần được xử lý độc lập với mất liên kết Wi-Fi. AP fallback giữ khóa trong cùng lần boot; sau reboot, recovery key phải lấy từ serial cục bộ hoặc cơ chế recovery đã đăng ký, với giới hạn phiên và không phát mạng mở. Log chỉ gồm mốc thời gian, trạng thái, reason code và IP, loại bỏ SSID cấu hình, mật khẩu và khóa AP.

Nghiệm thu trong fixture gồm sai mật khẩu, SSID biến mất, AP đổi kênh, DHCP im lặng, mất lease khi link vẫn up, reboot giữa commit và khôi phục cấu hình tốt. Xác minh DNS bind vào STA từ lúc có lease và dừng khi lease hết. Đối chiếu vòng đời association và sự kiện IP độc lập theo [hướng dẫn Wi-Fi ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32s3/api-guides/wifi.html). Thiết kế khôi phục này chưa đưa vào candidate sửa HTTP.

## Bằng chứng lần nạp và first-run trước đó

Board COM20, USB CH343 `1A86:55D3`, serial bridge `REPLACE_USB_SERIAL`, ESP32-S3 QFN56 rev v0.2, MAC `02:00:00:00:00:00`. Firmware đã nạp V0.2.1 profile N16R8. Thời gian dưới đây theo UTC+07:00.

| Kiểm tra | Mong đợi | Thực tế | Thời điểm | Kết quả |
| --- | --- | --- | --- | --- |
| Định danh | Đúng board đã phê duyệt | COM20 và MAC khớp. JEDEC báo 16 MB. Định danh chip báo tích hợp 8 MB PSRAM AP_3v3 | Trước ghi, đối chiếu lại 00:45:41 | PASS |
| Bố cục trước ghi | So sánh offset và loại phân vùng | Board dùng app OTA, SPIFFS, coredump. Bảng TOTET dùng factory, PHY và DNS NVS. Người dùng phê duyệt thay bố cục sau sao lưu | Trước ghi | PASS |
| Sao lưu toàn bộ Flash | 16.777.216 byte, sector bảng khớp lần đọc riêng, digest trên board khớp bản local | Đủ 16 MiB. Header boot/app có magic đúng. Esptool `verify_flash` trả `verify OK (digest matched)` | 00:45:03 | PASS |
| Secure Boot và Flash Encryption | Trạng thái tương thích gói gốc | ROM security info báo cả hai disabled; thao tác kiểm tra chỉ đọc | 00:45:04 | PASS |
| Artifact N16R8 | ZIP, manifest và ba ảnh gốc khớp SHA-256 | ZIP `56829c49ba7efed56944b7cbd2fafd62bdd32a9a5d6846f35d17c9d3075a1679`, CRC hợp lệ, ba file giống ZIP | Trước ghi | PASS |
| Nạp ảnh | Bootloader 21.088 B ở 0x0000, bảng 3.072 B ở 0x8000, app 909.216 B ở 0x10000 | Ba lần esptool báo `Hash of data verified`, dùng header Flash từ artifact | 00:45:41–00:45:57 | PASS |
| Bootloader | ROM nạp được bootloader V5.5.0 | Serial ghi `ESP-ROM:esp32s3-20210327`, `rst:0x1` và bootloader ESP-IDF 5.5.0, SPI Flash 16 MB | 00:45:57.911–00:45:57.966 | PASS |
| App và cấu hình boot | Ảnh ứng dụng chạy đến Wi-Fi Manager | Dòng setup `TOTET-SETUP-E491` xuất hiện. `config_init()` phải thành công trước khi main gọi `wifi_start()`. Phiên bản từ digest của ảnh vừa nạp; REST version cần kiểm tra sau provisioning | 00:45:59.149 | PASS |
| Quan sát watchdog | Không có panic, watchdog hoặc boot lặp trong cửa sổ mẫu | Một reset chủ động, không có event lỗi trong 18 giây thu serial. Hoạt động dài hạn vẫn cần đo riêng | 00:45:57.789–00:46:16.019 | PASS |
| AP quản trị | SSID setup và WPA2 hoạt động, UI có thể mở từ client | Serial báo SSID. Console cục bộ được mở để hiện khóa theo boot. Địa chỉ mặc định `192.168.4.1`; chờ xác nhận kết nối và HTTP từ client | 00:46 | BLOCKED |
| STA, DHCP, API, Auth và LIVE dashboard | Hub lấy IP trên Wi-Fi 2,4 GHz, API ở firmware mode và login thành công | Người dùng xác nhận chưa thể thiết lập Wi-Fi. Máy đang ở subnet khác với mạng setup | Sau boot | BLOCKED |
| Tài nguyên runtime | PSRAM usable/free, internal heap/current/min/largest block, DNS stack | ROM xác nhận cấu hình phần cứng 8 MiB, chưa đọc được số đo runtime qua REST | Sau boot | UNKNOWN |
| DNS trực tiếp | UDP/TCP, A/AAAA, forward, cache hit/miss/TTL và Query Log, upstream trực tiếp đối chứng | Cần IP Hub và upstream đã biết. Chưa có số đo hardware | Sau boot | BLOCKED |
| Chính sách DNS | Rule exact/suffix, non-existent control, whitelist, TCI1, pause/resume | Cần Hub đã provision và domain upstream hiện trả positive. Chưa kích hoạt danh sách | Sau boot | BLOCKED |
| Độ bền trên board | Manual/DHCP/failover, loop, timeout, nhiều client, NVS sau reboot, Wi-Fi reconnect | Kiểm thử native loopback đã chạy. Trên board cần fixture lỗi được kiểm soát | Sau boot | UNKNOWN |
| Hiệu năng | Heap, cache và upstream latency, packet loss/QPS, scan cost, import peak | Báo cáo chưa có giá trị đo trên ESP32. Có dữ liệu benchmark host cho thiết kế lưu trữ | Sau boot | UNKNOWN |

## Phân vùng và rollback

| Trước migration | TOTET V0.2.1 |
| --- | --- |
| `nvs` 0x9000–0xE000 | `nvs` 0x9000–0xF000 |
| `otadata` 0xE000–0x10000 | `phy_init` 0xF000–0x10000 |
| `app0` loại OTA, 0x10000–0x310000 | `factory` 0x10000–0x310000 |
| `spiffs` 0x310000–0x3F0000 | `dns_rules` 0x310000–0x350000 |
| `coredump` 0x3F0000–0x400000 | Không có phân vùng coredump trong bảng TOTET |

Backup gốc lưu trong `.local/hardware-validation-2026-12-09/before-flash-16m.bin`, SHA-256 `7349b5a313f6a7568a0cb76455a4d408136be7e53d74d4031130d668b8e7704d`. Bản sao có thể chứa bí mật của ứng dụng cũ. Giữ cục bộ, ngoài Git. Muốn rollback, xác nhận đúng MAC/COM, xác minh lại hash rồi phục hồi ảnh đầy đủ từ 0x000000 bằng esptool với `--flash_mode keep --flash_freq keep --flash_size keep`. Phục hồi thay toàn bộ dữ liệu phát sinh sau migration và cần quyết định của người dùng. Phiên này chỉ ghi ba vùng ảnh đã phê duyệt, mỗi vùng dùng erase sector cần thiết. Chưa chạy rollback.

Bằng chứng cục bộ gồm `before-partition-sector.bin`, `backup-verification.log`, `security-info.log`, `upload.log` và `boot.json` trong `.local/hardware-validation-2026-12-09/`. Log boot chỉ giữ trường được chọn, loại bỏ khóa WPA2 và dòng ngoài phạm vi.

## Kiểm tra trên LAN sau khi thiết lập

1. Dùng điện thoại kết nối `TOTET-SETUP-E491` bằng khóa một lần trong cửa sổ console cục bộ. Mở `http://192.168.4.1/`, đặt mật khẩu quản trị và cấu hình Wi-Fi 2,4 GHz trực tiếp. Nếu cần đọc lại khóa trên laptop, chạy Serial Monitor ở 115200 và reset board trước bước thiết lập.
2. Kết nối điện thoại lại vào Wi-Fi quản trị. Mở `http://IP_HUB/` từ địa chỉ DHCP hiển thị trong quá trình thiết lập hoặc trong danh sách thiết bị DHCP. Dashboard phải hiển thị LIVE MODE. Có thể đặt DHCP reservation cho MAC STA từ giao diện router khi người quản trị muốn cố định địa chỉ. Firmware này chưa cung cấp tên mDNS hoặc cấu hình IPv4 tĩnh.
3. Chạy `python -m scripts.hardware_smoke --ip IP_HUB --profile n16r8 --name TEN_MIEN_HOP_LE --upstream IP_UPSTREAM --samples 20 --output .local/hardware-validation-2026-12-09/live.json` trên máy cùng mạng. Nhập mật khẩu ẩn trong terminal. Thêm `--blocked-name` khi đã có rule thử và direct upstream có câu trả lời dương. Các phép thử dùng truy vấn trực tiếp.
4. Dùng fixture riêng để đo failover, timeout và reconnect. Đo các trường `system/status` và `system/resources` cùng DNS counters trước và trong import/scan. So sánh từng phase uncached, cache, upstream và rule lookup. Giữ DNS hệ thống, router và firewall theo cấu hình hiện tại. V0.3 chờ bằng chứng LIVE và gate P0.

[Hướng dẫn lưu trữ](../docs/BLOCKLIST_STORAGE.md) · [Kiểm thử phần mềm](TEST_REPORT.md) · [Security review](V021_REVIEW.md)

