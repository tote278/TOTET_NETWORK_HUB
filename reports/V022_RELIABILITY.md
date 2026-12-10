# V0.2.2 Reliability Update · 09/12/2026

Board ESP32-S3 N16R8 COM20, MAC STA `02:00:00:00:00:00`, hoạt động tại [192.0.2.109](http://192.0.2.109/). Phiên bản đo trên board là **0.2.1**. Mã sửa và artifact cuối là **0.2.2-rc.3**, chưa nạp. Các kiểm thử dùng trực tiếp Hub và upstream đã cấu hình, giữ DNS Windows và router.

## Chẩn đoán đăng nhập trên V0.2.1

Hai lượt có mật khẩu do người dùng nhập ẩn tại laptop đều nhận HTTP 200 khi cho phép đo đủ khoảng 10 giây. Lần thứ nhất TCP connect 35,673 ms, gửi request 0,199 ms, chờ HTTP headers 10.089,694 ms và đọc body 0,031 ms. Lần thứ hai chờ headers 10.058,438 ms. Lần đầu 4/6 request HTTP song song hết hạn sau khoảng 2 giây, trong khi DNS trả lời 12/12, mỗi phản hồi khoảng 38,8–215,0 ms. Các lần đo chưa dùng tải DNS giống nhau để quy phần tăng độ trễ DNS cho hashing.

Mốc 3 giây của công cụ cũ hết trước khi V0.2.1 gửi header. Source V0.2.1 gọi PBKDF2-HMAC-SHA256 120.000 vòng đồng bộ trong tác vụ HTTP. Không thể tách tỷ phần PBKDF2, so sánh digest và tạo cookie chỉ từ thời gian chờ header của bản cũ. Candidate dời hashing sang một worker ưu tiên thấp có tối đa một lượt đang xử lý, trả lỗi busy cho lượt cạnh tranh và hoàn tất session/response trong tác vụ HTTP. `Server-Timing` của login thành công đo `pbkdf2`, `auth_check`, `session` và `application` theo ms. Công cụ đo riêng thời gian TCP, gửi, đợi header và tải body. Giữ nguyên số vòng PBKDF2. Tool cục bộ giữ deadline 3 giây cho REST thường và dùng ngân sách riêng 15 giây cho auth đã đo.

| Hạng mục board | Kết quả |
| --- | --- |
| Auth và HTTP đồng thời | **FAIL V0.2.1** với deadline 3 giây; **PASS** xác thực khi thu đủ thời gian chờ. Mức cải thiện của candidate trên board **UNKNOWN** |
| Cookie | **PASS** `HttpOnly`, `SameSite=Strict`, `Path=/api/v1`, Max-Age 1.800 giây. Báo cáo giữ cờ cookie, không giữ giá trị |
| CSRF và Origin | **PASS** POST thiếu CSRF và POST Origin không khớp trả 403. Candidate tiếp tục kiểm tra cả hai |
| HTTP Host | **FAIL V0.2.1** cho `Host: IP:80`; sửa chuẩn hóa trên candidate, native regression PASS |
| PSRAM | **PASS** usable 8.388.608 B, free 8.208.196 B trong lượt auth đầu |
| Heap và DNS stack | **PASS** internal free 219.451 B, boot minimum 201.915 B, largest block 139.264 B, DNS stack watermark 1.404 B |
| DNS listener | **PASS** listening, DHCP upstream `192.0.2.1`, cache hit đã ghi nhận qua REST. Một lượt tải riêng tự dừng khi có lỗi UDP; cặp đo tiếp theo Hub/upstream đều 12/12 |

## Phục hồi upstream DHCP trên V0.2.1

Một lượt kiểm thử dừng theo ngưỡng khi truy vấn UDP warm không đạt. Trình dọn dẹp cũ gửi lại cấu hình DHCP mặc dù chưa chuyển sang manual. Lần đăng nhập tiếp theo lúc 13:46:47 đọc được `source=dhcp`, cả hai effective upstream `null` và DNS listener vẫn mở. Source giải thích hiện tượng này. Handler xóa danh sách resolver đang công bố trong RAM, còn listener chỉ đồng bộ nếu snapshot cục bộ khác dữ liệu mới từ Wi-Fi. Snapshot có thể vẫn trùng DHCP từ trước yêu cầu nên danh sách trống giữ nguyên. Reboot có kiểm soát trên đúng COM20 đã đưa Hub trở về DHCP. Lúc 13:50:02, `iana.org`, `a8.net` và `www.example.com` trả bản ghi A qua Hub, đối chiếu trực tiếp qua router cũng dương. Chưa kết luận nguyên nhân riêng của gói UDP warm thất bại.

RC.3 so sánh cả trạng thái resolver đã công bố và snapshot listener, đồng bộ dưới cùng mutex, xóa cache/generation tại thời điểm chuyển và giữ socket khi chỉ đổi upstream. Native regression thử dữ liệu DHCP mới trùng snapshot nhưng danh sách đã công bố rỗng. Chưa nạp bản sửa lên board. Lượt kiểm thử V0.2.1 sau phục hồi bỏ qua POST upstream để giữ kết nối. Ghi riêng chênh lệch quan sát được giữa cold p50 15,844 ms / p95 22,460 ms và direct p50 4,148 ms / p95 71,872 ms. Mỗi mẫu dùng ít truy vấn, điều kiện đo khác nhau, chưa đủ để quy chênh lệch đuôi phân bố cho Hub.

## Wi-Fi và bảo vệ truy cập trong candidate

- Trạng thái association/xác thực, chờ DHCP, handoff, online, mất lease và retry tách riêng. UART lọc được mã disconnect và địa chỉ IPv4 STA. AP bật trong giai đoạn recovery và giữ 90 giây sau khi có IP. Backoff 1–32 giây. Mất DHCP lease vô hiệu hóa quyền truy cập theo STA cho đến khi có lease mới. [Sự kiện Wi-Fi ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32s3/api-guides/wifi.html).
- Wi-Fi mới lưu vào record thử riêng. Record `settings` schema 1 vẫn là last-known-good; candidate chỉ promote sau 5 giây giữ IP ổn định. Hết 50 giây thì bỏ bản thử và khởi động lại với cấu hình tốt trước đó. Nếu thiết bị chưa từng lên STA, recovery AP vẫn là điểm vào. Recovery key WPA2 ngẫu nhiên được lưu NVS và chỉ hiển thị trên serial cục bộ; API và báo cáo không chứa khóa.
- mDNS `totet-hub.local` và `_http._tcp` chỉ quảng bá trên STA. Project đã khóa `espressif/mdns` 1.15.1 qua ESP-IDF component manager, không đổi toolchain. Console CLI của mDNS được tắt vì project dùng danh sách component tối thiểu. Windows/Android chưa thể xác minh tên mDNS trên candidate cho đến khi nạp. Dùng IP DHCP làm đường truy cập song song. [mDNS Component Registry](https://components.espressif.com/components/espressif/mdns/versions/1.15.1/dependencies).
- `dns/import_metrics` trên candidate trả free/min/after theo vùng internal và PSRAM trong cửa sổ import. Chỉ số là watermark theo vùng heap của ESP-IDF, bao gồm tác vụ chạy đồng thời. V0.2.1 chỉ có số chụp và min từ boot.

## DNS AdBlock trên ESP32-S3 V0.2.1

Lượt xác thực lúc 13:50:26, sau phục hồi DHCP, lưu policy trong file `.local/hardware-validation-2026-12-09/dns-policy-restored-lease.policy-before.json`. Policy bắt đầu trống và chưa pause. Firmware báo DNS listener hoạt động.

| Kiểm tra | Kết quả board | Bằng chứng |
| --- | --- | --- |
| Cache, TTL | **PASS** | Cache hit tăng 2 và TTL 111 → 109 sau khoảng 2,1 giây |
| Exact, suffix, whitelist | **PASS** | `example.com` blocked và `www.example.com` vẫn có A khi exact. Suffix chặn `www.example.com`, whitelist exact khôi phục A. Upstream có bản ghi A dương trong mỗi phép đối chiếu |
| Pause/resume | **PASS** | Mẫu `example.com` chuyển chặn → dương → chặn, upstream vẫn dương |
| TCI1 | **PASS** | 6.005 domain, 65.503 B. `a8.net` có 2 bản ghi A qua upstream và Hub trước import; sau import Hub trả NXDOMAIN còn upstream trả 2 A |
| Import và scan song song DNS | **PASS mẫu giới hạn** | Import cỡ một giây, DNS 8/8 ở p95 225,190 ms. Trong lúc kiểm thử scan có 12/12 ở p95 336,317 ms với hai socket từ cùng máy. Chưa đo đa thiết bị hoặc tải tối đa |
| Heap import | **PASS chụp trước/sau / UNKNOWN peak** | PSRAM free 8.208.196 → 8.142.656 B, giảm 65.540 B. Heap nội 219.703 → 217.591 B. HTTP gửi trong cửa sổ import chờ 856,620 ms và trả 215.011 B khi phản hồi. V0.2.1 không có scoped watermark, nên các số chụp không xác định peak |
| Query Log | **PASS** | `a8.net` có dấu vết `allowed`, `cached` và `blocked`; bộ đếm `blocked` tăng trong fixture |
| NVS persistence | **PASS** | Sau reset COM20, uptime 15 giây, `compact_active=true`, 6.005 domain. `a8.net` vẫn NXDOMAIN qua Hub và có 2 A trực tiếp upstream |
| Khôi phục policy | **PASS** | GET xác minh blocklist, cấu hình upstream và pause khớp snapshot. Sau rollback, Hub lại trả 2 A cho `a8.net`. DNS kiểm thử dùng truy vấn trực tiếp |
| Manual → DHCP | **FAIL V0.2.1 / PASS native candidate** | Tái hiện mất effective resolver khi ghi lại DHCP. RC.3 chờ nạp để xác minh trên board |

Log JSON cục bộ gồm `auth-reliability.json`, `dns-policy-live.json`, `dns-paired-retry.json`, `dns-policy-targeted.json`, `dhcp-restored-after-reboot.json` và `dns-policy-restored-lease.json`. Báo cáo p95 mẫu nhỏ chỉ phản ánh từng cửa sổ đo. Lượt cold/warm ban đầu dừng trước khi tăng tải. 12 mẫu đo cặp tiếp theo đều trả lời, p50/p95 Hub 52,431/249,639 ms, direct 4,552/18,734 ms. Giữ bài thử bão hòa và đa thiết bị đến khi RC.3 chạy ổn định trên board.

## Artifact và rollback

PlatformIO và `verify_firmware.py` xác nhận bản app N16R8 **957.712 B**, base **950.048 B**. Manifest, ZIP CRC, SHA-256, partition table và ba asset gzip đều khớp. `bootloader.bin` và `partitions.bin` giống V0.2.1 ở từng profile. Lần package RC.3 đầu phát hiện app descriptor còn dùng RC.2 vì `VERSION` chưa nằm trong các dependency cấu hình CMake. Đã thêm theo dõi `VERSION` và build lại cả hai profile trước khi package. Sáu ZIP release cũ và backup Flash 16 MiB vẫn khớp SHA-256.

- [Candidate N16R8](../artifacts/release/totet-0.2.2-rc.3-n16r8.zip) · [Manifest N16R8](../artifacts/firmware/0.2.2-rc.3/n16r8/manifest.json) · [SHA-256 N16R8](../artifacts/firmware/0.2.2-rc.3/n16r8/SHA256SUMS.txt).
- [Candidate base](../artifacts/release/totet-0.2.2-rc.3-base.zip) · [Manifest base](../artifacts/firmware/0.2.2-rc.3/base/manifest.json) · [SHA-256 base](../artifacts/firmware/0.2.2-rc.3/base/SHA256SUMS.txt).
- Sau phê duyệt, xác minh lại COM/MAC và phân vùng 0x8000, sao lưu trạng thái hiện tại riêng nếu cần, rồi ghi đúng `firmware.bin` N16R8 tại `0x10000` khi bootloader và partition khớp release. Kiểm tra live/PSRAM, login với HTTP đồng thời, mDNS, và fixture Wi-Fi đúng/sai thông tin, mất DHCP, reboot giữa trial và rollback. Để quay về V0.2.1 dùng app gốc đã xác minh ở cùng offset. Cả hai đọc schema `settings` 1. Tránh bắt đầu OTA/TAB1 hoặc rollback trong khi có pending Wi-Fi; bản V0.2.1 không xử lý record trial. Bản sao Flash cục bộ chứa cấu hình riêng và nằm ngoài Git. [Bằng chứng board và rollback](HARDWARE_VALIDATION.md).
- [Ngân sách Flash TAB1 A/B cùng OTA](../docs/BLOCKLIST_STORAGE.md). V0.2.2 tiếp tục dùng partition hiện có. V0.3 chờ candidate trên board và gate DNS.
