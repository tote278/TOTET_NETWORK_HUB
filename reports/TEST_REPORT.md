# Báo cáo Reliability Update · 09/12/2026

## Smart Display · 10/12/2026

**FAIL dev.2** LED chữ loạn, giờ/ngày chưa đúng. **FAIL `display.1`** SPI chiếm GPIO19 keypad. **PASS_HOST** 36 Python, native C/C++ và Edge. **PASS_BUILD** SLAVE app-only `display.2` và MASTER base/N16R8 `display.1`. **PASS_HARDWARE `display.2`** Người dùng xác nhận keypad, giờ, ngày, chữ. Console kiểm phạm vi quét 32×8, ROM khớp digest và bảo toàn vùng ngoài app write. [Bằng chứng và artifact](V030_DISPLAY_RELIABILITY.md)

## Triển khai thực tế V0.3 · 10/12/2026

**PASS_HARDWARE** app-only dev.1, DNS toggle, pause/resume, in-flight trước expiry, Balanced import/reboot/rollback, Windows resolver mặc định và IPv6 Internet. **PASS_HOST / PASS_SIMULATOR** 34 Python, native DNS và UART/display, Edge dashboard, ABPVN subset và Browser Shield với fixture chương/lazy image. **PASS_BUILD** dev.2 base/N16R8 và SLAVE ESP32. **BLOCKED** phần cứng SLAVE và thử ảnh Goctruyen trên profile khách. **UNKNOWN** độ trễ đuôi theo từng thành phần, cold power-cycle và DoH cho mọi request của profile chính. [Chi tiết và chứng cứ](V030_LIVE_IMPLEMENTATION.md).

## Live Validation RC.4

**PASS** 30 unittest Python, native DNS với mutation ASan/UBSan 20.000 input, vector PBKDF2, adapter NOR fault injection, Edge và xác minh hai gói RC.4. Board RC.4 PASS đăng nhập, concurrent HTTP/DNS, manual → DHCP, fixture SSID thiếu, TCI1 và NVS sau khi import lại. **FAIL lượt đầu** TCI1 HTTP 400, policy khôi phục thành công. **UNKNOWN** nguyên nhân HTTP 400 chưa lặp, thử AP sai mật khẩu và DHCP timeout vẫn thiếu fixture. [Bằng chứng board](LIVE_VALIDATION_2026-12-09.md).

- **PASS host** 25 Python test, native C gồm mutation ASan/UBSan 20.000 input và các ca mới Wi-Fi recovery, thời hạn DHCP và khôi phục upstream đã công bố, cùng Edge browser smoke desktop/mobile.
- **PASS board V0.2.1** auth/cookie/CSRF, PSRAM và heap/stack, DNS exact/suffix/whitelist, cache/TTL, pause/resume, TCI1 6.005 rule với đối chứng upstream, lưu NVS sau reboot và khôi phục policy. **FAIL board V0.2.1** synchronous auth chặn HTTP và lỗi DHCP effective endpoints. [Bằng chứng phần cứng](V022_RELIABILITY.md).
- **PASS build và package** V0.2.2-rc.3 base/N16R8, verify manifest, checksum, partition và web gzip. **UNKNOWN board RC.3** Wi-Fi recovery, login không chặn HTTP, mDNS và scoped import peak khi chưa có phê duyệt nạp.

## Báo cáo V0.2.1 trước Reliability Update

## Lượt xử lý mất truy cập · 13:11–13:17

- PASS board sau reboot. HTTP `/` và REST auth public tại `192.0.2.109` trả 200, DNS có phản hồi dương cho UDP/TCP A/AAAA. Hai mươi phản hồi UDP A liên tiếp, TTL giảm trong cửa sổ kiểm tra. [Evidence](HARDWARE_VALIDATION.md).
- FAIL V0.2.1 tái hiện HTTP 403 với `Host: IP:80`. TDD RED trên URL client sinh ra cổng mặc định. GREEN 25 unittest và native gồm 20.000 ca mutation ASan/UBSan, loopback và kiểm tra Host/Origin có cổng mặc định hoặc cổng khác.
- PASS build, link, kiểm tra web gzip, checksum và partition cho V0.2.2-rc.1 N16R8. App 909.216 B, partition binary giống V0.2.1. [Candidate](../artifacts/release/totet-0.2.2-rc.1-n16r8.zip).
- FAIL lượt smoke cần phiên quản trị ghi TimeoutError. Protected API và candidate trên board còn UNKNOWN, thao tác nạp cần phê duyệt riêng.

Lượt regression sau nạp board dùng Python, WSL và Edge sẵn có. PASS 24 unittest Python, native DNS/ASan/UBSan với 20.000 input và Edge smoke. Thêm ca TLS URL/size/hash, phân tích domain và exception, upload API có authentication/CSRF với fixture, parser kết quả A/AAAA và percentile. Hai file TCI1 dùng nguồn thật tải HTTPS, SHA ghim khớp. [Bằng chứng board](HARDWARE_VALIDATION.md) · [Benchmark A/B](../docs/BLOCKLIST_STORAGE.md).

| Kiểm tra | Kết quả | Bằng chứng |
| --- | --- | --- |
| Build và link PlatformIO | PASS | Base app 901.632 B, N16R8 app 909.216 B; bootloader 21.088 B mỗi profile. Bảng phân vùng 3.072 B, layout V0.2.0 giữ nguyên |
| Verify package | PASS | Chip/Flash header, image checksum/digest, partition MD5, offset, app version và asset gzip. [Base](../artifacts/firmware/0.2.1/base/verification.json) · [N16R8](../artifacts/firmware/0.2.1/n16r8/verification.json) |
| Python | PASS | 15 tests gồm V0.2.0, schema, compact lỗi CRC bị từ chối giữ danh sách, rollback, từ chối vượt cap, manual/DHCP và từ chối tự trỏ |
| Native C | PASS | Lõi wire/cache/rules, mutation 20.000 input ASan/UBSan, loopback 3 client, TTL/LRU, TCP fallback, ID sai và timeout. Test thêm compact exact/suffix, cắt cụt, lật bit và route trực tiếp/gián tiếp |
| Edge | PASS | Desktop/mobile, regression auth/API/DNS/filter, nhập text rồi TCI1, rollback về text, lưu upstream thủ công và quay về DHCP. [Desktop](../artifacts/screenshots/dashboard-desktop.png) · [Mobile](../artifacts/screenshots/dashboard-mobile.png) |
| Hardware readiness | PASS | COM20, CHIP ESP32-S3 rev v0.2, Flash 16 MB, PSRAM nhúng 8 MB, serial mở được. [Bằng chứng](HARDWARE_READINESS.md) |
| Lần sync ROM không reset | FAIL đã xử lý | Lần không reset không nhận dữ liệu. Chế độ bootloader do esptool điều khiển RTS/DTR đọc ID thành công |
| Boot board | PASS | Đã nạp gói gốc V0.2.1 N16R8 tại COM20. Ba vùng verify, serial xác nhận bootloader 5.5.0, Flash 16 MB và AP thiết lập |
| Runtime board và soak | BLOCKED / UNKNOWN | Chờ STA/DHCP để kiểm tra LIVE, DNS, NVS và recovery. Soak 24–72 giờ cần phê duyệt riêng |

Log build và test tại '.local/pio-v0.2.1-final.log' và '.local/regression-v0.2.1.log'. Test schema so sánh simulator với nguồn firmware; chưa thay thế kiểm thử API từ board. Đây là candidate.

# Báo cáo kiểm thử · 08/12/2026

## Build và artifact

PASS build/compile/link bằng PlatformIO 6.1.18, platform `espressif32@6.12.0`, `framework = espidf`, ESP-IDF 5.5.0. Log lần cuối ở `.local/pio-v0.2-release.log`.

| Phiên bản | Profile | Firmware | Bootloader | Partition binary |
| --- | --- | ---: | ---: | ---: |
| V0.1.0 | base | 873.600 B | 21.088 B | 3.072 B |
| V0.1.0 | N16R8 | 881.216 B | 21.088 B | 3.072 B |
| V0.2.0 | base | 895.376 B | 21.088 B | 3.072 B |
| V0.2.0 | N16R8 | 902.656 B | 21.088 B | 3.072 B |

PASS `scripts/verify_firmware.py` kiểm tra chip ESP32-S3, flash header 4/16 MiB, checksum và digest ảnh, version app, MD5 bảng phân vùng, offset/alignment, NVS DNS và kích thước app trong factory 3 MiB. Ba blob web V0.2 giải gzip đúng nguồn hiện tại và có mặt trong segment app. Tổng 19.619 byte gzip. [Xác minh base](../artifacts/firmware/0.2.0/base/verification.json) · [Xác minh N16R8](../artifacts/firmware/0.2.0/n16r8/verification.json).

## Regression và chứng cứ

| Kết quả | Phạm vi | Bằng chứng |
| --- | --- | --- |
| PASS | Python | 13 test qua `RUN_TESTS.ps1`. Giữ hồi quy V0.1 và thêm pause, atomic reject giữ danh sách cũ, giới hạn request, client IP, xóa lịch sử khi tắt logging |
| PASS | REST contract trên host | 2 test đối chiếu Flask response với trường cJSON của firmware cho status/auth/config và DNS stats/query/blocklist. Chạy HTTP trên board là UNKNOWN |
| PASS | Native C | 3 phân nhóm qua `RUN_TESTS.ps1 -Native`. DNS parser cơ bản; wire/EDNS/cache TTL/LRU và exact/suffix, mutation 20.000 input với ASan/UBSan; actual socket UDP/TCP loopback, 3 client cùng lúc, timeout, failover, TC→TCP và bỏ transaction ID sai |
| PASS | UI browser | Edge desktop/mobile. V0.1 auth, Wi‑Fi scan và chọn, locale/theme, menu, offline assets, save/retry/logout. V0.2 hai trace, pause/resume, nút nhanh, search/IP/time, import dạng file, lỗi Wi‑Fi/upstream và phục hồi. [Desktop](../artifacts/screenshots/dashboard-desktop.png) · [Mobile](../artifacts/screenshots/dashboard-mobile.png) |
| PASS | Benchmark hostname thật trên host | 5 lượt mỗi profile, 50.000 lookup/lượt bằng engine C. [Báo cáo](PERFORMANCE_REPORT.md) |
| FAIL, đã sửa | Build ban đầu | CMake Git lookup đọc nhầm repo cha rồi thiếu `__pio_env`. Sau hai sửa đổi cấu hình, cả hai profile V0.1 và V0.2 build thành công |
| UNKNOWN | Board ESP32-S3 | Chỉ thấy COM Bluetooth. Chưa xác minh boot, PSRAM, STA/AP, lwIP DNS trên module, đo throughput, NVS qua mất nguồn, DHCP failover/router và soak test |

Red → Green ghi nhận thiếu engine DNS, import trước đó trả 415 và phản hồi EDNS cục bộ thiếu OPT. Các test tương ứng đã chạy lại thành công. Host và simulator không chứng minh kết quả trên board.

[Manifest base](../artifacts/firmware/0.2.0/base/manifest.json) · [Manifest N16R8](../artifacts/firmware/0.2.0/n16r8/manifest.json) · [Hướng dẫn kiểm thử board](../docs/FLASH_GUIDE.md).

# Bổ sung 10/12/2026 · V0.3 dev và V0.2.2-rc.4 LIVE

- **PASS_HOST** 33 unittest, DNS native C gồm 20.000 parser mutation, loopback UDP/TCP, cache/filter, HTTP authority, Wi-Fi recovery, PBKDF2 và UART codec ASan/UBSan. **PASS_SIMULATOR** Edge desktop/mobile, import TXT/TCI1 và rollback, pause, quick toggle và API. [Chẩn đoán và regression](ADBLOCK_RELIABILITY_DIAGNOSIS.md).
- **PASS_BUILD** `0.3.0-dev.1` base 953.296 B, N16R8 960.480 B. Đã kiểm manifest/SHA, gzip assets, bootloader/partition giống RC.4 và link nội bộ của tài liệu mới. [ZIP base](../artifacts/release/totet-0.3.0-dev.1-base.zip) · [ZIP N16R8](../artifacts/release/totet-0.3.0-dev.1-n16r8.zip).
- **PASS_HARDWARE RC.4** IP mới `.108` xác minh bằng mDNS, ARP và MAC STA, dashboard HTTP 200, auth, REST tài nguyên, TCI1 6.005, đối chứng A/AAAA UDP/TCP và cache hit. Lặp 96 query A có kiểm soát, 24/24 lượt chặn qua Hub cho domain đối chứng. [Kết quả LIVE](ADBLOCK_RELIABILITY_DIAGNOSIS.md).
- **BLOCKED** regression toggle/pause/reboot/import trên board với dev build cần phạm vi được duyệt. UART codec mới chạy trên host. **UNKNOWN** nguyên nhân lịch sử của lần bật lại, DoH trình duyệt và latency dưới tải dài. **NOT_IMPLEMENTED** SLAVE, Browser Shield và Network Tools mở rộng.
