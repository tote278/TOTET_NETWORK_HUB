# TOTET V0.3 · Kiểm thử thực tế ngày 10/12/2026 (UTC+7)

## MASTER COM20

**PASS_HARDWARE `0.3.0-dev.1`.** Xác minh ESP32-S3 rev v0.2, PSRAM 8 MiB, Flash 16 MiB, cầu CH343 và MAC STA. Backup Flash gốc 16 MiB giữ SHA đã lưu. Đọc bảng phân vùng đang chạy, kiểm MD5 bảng và xác nhận app factory `0x10000`, sức chứa `0x300000`. RC.4 trên Flash khớp digest gói rollback. Ghi app 960.480 B, các sector ghi nằm từ `0x10000` tới `0xFAFFF`. Gói esptool trả hash đúng. Lệnh kiểm nối tiếp trong cùng serial session báo lỗi framing, nên mở phiên ROM mới chỉ đọc và xác minh lại app, bootloader, partition table và vùng NVS DNS khớp trước nạp. Wi-Fi, mật khẩu quản trị và policy xuất hiện lại qua REST ở `.108`. Bằng chứng `.local/v030-implementation/flash-proof.json`.

**PASS_HARDWARE DNS.** Disable cho A dương và cache hit, enable xóa cache và chặn lại. Pause/resume và hết hạn 3 giây qua. Đã kiểm A/AAAA, UDP/TCP, suffix `example.com`, ngoại lệ `www.example.com` và root AAAA vẫn bị chặn. Thử đổi enable khi có UDP đang gửi chưa bắt được trường hợp cần recheck. Thử quyết định lúc pause tự hết hạn với wildcard DNS đối chứng dương bắt được ba trả lời NXDOMAIN có độ trễ upstream 51/45/38 ms. Log `blocked` và upstream latency khác null chứng minh worker đã forward rồi chặn tại lúc xuất phản hồi. Rule thử và AdBlock được khôi phục. [Thiết kế DNS](../docs/ADBLOCK_ENGINE.md).

**PASS_HARDWARE Balanced.** 7.119 domain, 65.491 B. `amcdn.vn` có A dương ở upstream, chuyển NXDOMAIN khi nhập. Runtime đo import 1.122.210 µs, PSRAM thấp nhất trong scope 8.077.088 B và heap nội thấp nhất 194.479 B. Reboot có kiểm soát xác nhận STA DHCP online, custom allow/deny và TCI1 còn nguyên. `i.hinhhinh.com` vẫn trả A dương. Khôi phục chính byte TCI1 6.005 rule đã trích từ 17 chunk NVS hợp lệ và đối chiếu policy REST. Đây là thử reboot qua reset, kiểm mất nguồn vật lý còn UNKNOWN. [Preset và workflow](../docs/BLOCKLIST_MANAGEMENT.md).

## Windows DNS

**PASS_HARDWARE đường DNS mặc định.** Ban đầu Wi-Fi dùng DNS IPv4 DHCP cũ `.109`, `nslookup` chọn resolver gateway IPv6 `fe80::1`. Sửa IPv4 cần tiến trình Windows nâng quyền. Sau khi đặt DNS IPv4 `.108`, cấu hình `address=none` chưa gỡ được resolver động. Đã tắt riêng DNS học qua Router Advertisement và DHCPv6 trên adapter Wi-Fi 23 sau khi xác minh các địa chỉ IPv6 toàn cục của adapter đều đến từ SLAAC. Đã xóa cache DNS. IPv6 binding, route `::/0` qua `fe80::1` và kết nối HTTPS IPv6 200 được xác minh. `nslookup` không chỉ định server chọn `.108`, `a8.net` nhận NXDOMAIN, `example.com` trả A/AAAA. Query Log đối chiếu từ `192.0.2.102` có `blocked` và `cached` tương ứng. Lưu cấu hình DHCP ban đầu cục bộ trong `.local/v030-implementation/windows-dns-original-settings.json`. [Cách kiểm và rollback](../docs/DNS_SETUP.md).

**DoH.** Đọc profile dùng gần đây của Edge, Chrome và Cốc Cốc, không thấy mode/template host cấu hình rõ hoặc policy `DnsOverHttpsMode`. Trên Cốc Cốc với profile cô lập, WebUI báo `automatic` và không có template tùy chỉnh. Tuyến DoH của mọi request trong profile chính còn UNKNOWN. Profile chính không bị chỉnh. Cấu hình DNS của Windows và bằng chứng Query Log nêu trên áp dụng cho truy vấn DNS mặc định của OS.

## Độ trễ

| Nhóm A, mỗi nhóm 16 query đã hoàn tất | p95 ms |
| --- | ---: |
| Router trực tiếp UDP / TCP | 156,46 / 164,94 |
| Hub warm UDP / TCP | 708,03 / 652,48 |
| Hub blocked UDP / TCP | 609,63 / 301,52 |

Query bị chặn cũng có đuôi cao, nên upstream không giải thích toàn bộ độ trễ. ICMP tới Hub có 9/10 phản hồi và trung bình 70 ms, trong khi router 10/10 và 6 ms. Độ trễ cũng xuất hiện ngoài xử lý DNS. Source không đổi Wi-Fi power-save, ESP-IDF mặc định dùng `WIFI_PS_MIN_MODEM`. Việc phân rã định lượng tác động của power save, radio, socket scheduler và mutex cần fixture đo riêng. DNS task tiếp tục trả lời và watermark thấp nhất ghi nhận 1.332 B. Chi phí PBKDF2 được giữ nguyên. [Wi-Fi ESP-IDF 5.5](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-guides/wifi.html).

## Phần mềm bổ sung

- **PASS_BUILD `0.3.0-dev.2`** thêm MASTER UART, endpoint có xác thực, thiết lập DNS theo IP sống và Smart Display Studio. App base 981.216 B, N16R8 988.704 B, SLAVE 306.192 B. `0.3.0-dev.1` là phiên bản đang chạy trên COM20. UART hai board, LED thật và keypad thật còn BLOCKED do chưa nhận diện SLAVE. [N16R8](../artifacts/release/totet-0.3.0-dev.2-n16r8.zip) · [SLAVE ESP32](../artifacts/release/totet-smart-display-0.3.0-dev.2-esp32.zip).
- **PASS_HOST Browser Shield** Edge profile riêng nạp extension unpacked, chặn request DNR, giữ ảnh, lazy loading và chuyển chương qua hai fixture. Ở `truyenqqko.com` thật, mở chương 342 và 341 rồi cuộn, ghi nhận ảnh lớn tải thêm trên cả hai. Ở `goctruyentranhvui41.com`, URL chương 35/34 mở nhưng không thấy ảnh nội dung trong cả phép thử có và không có extension. [Hướng dẫn và phạm vi](../docs/BROWSER_SHIELD.md).
