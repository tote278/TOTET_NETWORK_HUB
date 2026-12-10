# TOTET V0.3 · Hardware integration và DNS performance

Ngày 10/12/2026, múi giờ UTC+7. [Checkpoint trước tích hợp](../CHECKPOINT.md) · [Pinout](../docs/PINOUT.md).

## Board và ảnh đã duyệt

| Board | Nhận diện | Ảnh app-only tại 0x10000 |
| --- | --- | --- |
| MASTER COM20 | CH343 `1A86:55D3`, serial `REPLACE_USB_SERIAL`, MAC `02:00:00:00:00:00`, ESP32-S3 N16R8 | dev.2 N16R8, 988.704 B, ZIP SHA-256 `c80e293ac84014a58ba1610435bbb2785573ab51f576893e86493d94e47d8cf9` |
| SLAVE COM10 | CP210x `10C4:EA60`, serial `0001`, MAC `02:00:00:00:00:00`, ESP32-D0WD-V3 rev 3.1, image chip ID 0, Flash JEDEC `20:40:16` 4 MiB | dev.2 ESP32, 306.192 B, ZIP SHA-256 `1daa22bc02334e9bde8129a8b8e79740bfef2bd27bacb4d8301eef1d8916170c` |

**PASS_HARDWARE SLAVE backup.** Lượt đọc thông thường ở 460800 và 230400 baud bị ngắt trong frame. Hạ cửa sổ stub xuống một packet 1 KiB, giữ 230400 baud, lưu từng khối 64 KiB. Đủ 4.194.304 B và MD5 toàn ảnh khớp phép đọc trên chip, SHA-256 sau đọc lại `c2a2cc341537898671c48eb215c578d3e52e0505ecb8b853342596991e2fd48b`. Backup ở `.local/v030-hw-perf/slave-com10-before.bin`, Git bỏ qua. Ảnh trước thay có metadata Arduino `arduino-lib-builder` phiên bản `6671d0b`, `app0` chứa image, `app1` đầu vùng còn trắng, một mục OTA sequence 1 hợp lệ. Chức năng ở firmware cũ chưa xác định. Partition ở `0x8000` khớp dev.2, MD5 bảng hợp lệ.

**PASS_HARDWARE SLAVE app-only.** Sau phê duyệt, COM10 ghi đúng app đã ghim, verify độc lập trong phiên ROM mới. Bytes trước app và sau toàn slot app0 giữ digest, gồm bootloader, bảng phân vùng, NVS, otadata, app1 và vùng dữ liệu. Bản backup MASTER 16 MiB đời đầu còn đúng SHA gốc. Chứng cứ cục bộ trong `.local/v030-hw-perf/`.

**PASS_HARDWARE MASTER app-only.** COM20 nhận dạng lại ESP32-S3 rev v0.2, PSRAM octal 8 MiB, Flash 16 MiB. Trước khi vào ROM, DNS Wi-Fi 23 tạm sang router `192.0.2.1`. Ghi app factory `0x10000` rồi kiểm app MD5, giữ digest vùng ngoài slot app. LIVE dev.2 trên `192.0.2.108`, RSSI `-59 dBm` lúc kiểm, 6.005 rule và UDP/TCP allowed/blocked đúng. Sau khi LIVE qua, Windows trở lại DNS `192.0.2.108`, truy vấn mặc định `a8.net` trả NXDOMAIN.

**PASS_HARDWARE UART và API.** MASTER thấy SLAVE online, nhận capability 31 và `time_source: master_ntp`. Điều khiển từ cùng đường REST của Studio nhận ACK và state đúng cho mode, brightness, speed, power, text và pixel. Revision tăng theo thay đổi. Gửi revision cũ nhận NACK. Đã phục hồi thông số thử. Trạng thái này chứng minh UART và NTP đến SLAVE. Hướng LED, hình ảnh thật, dây mất kết nối và mất nguồn cần quan sát riêng.

## Baseline MASTER dev.1

Mỗi nhóm yêu cầu 500 query A, warm-up 25, giãn tối thiểu 40 ms, một request đang chờ. TCP mở socket mỗi lần. Dừng nhóm sau tám lỗi liên tiếp. Percentile nearest-rank tính trên phản hồi hợp lệ, số lỗi và số mẫu tách riêng.

| Nhóm | Hợp lệ / đã thử | Timeout | P50 / P95 / P99 (ms) |
| --- | ---: | ---: | ---: |
| Hub UDP allowed | 497 / 500 | 3 | 9,084 / 22,470 / 97,111 |
| Hub UDP blocked | 499 / 500 | 1 | 8,536 / 21,359 / 56,340 |
| Router UDP allowed | 500 / 500 | 0 | 5,293 / 21,973 / 44,672 |
| Hub TCP allowed | 500 / 500 | 0 | 29,676 / 59,607 / 118,963 |
| Hub TCP blocked | 450 / 458 | 8 | 28,605 / 55,891 / 91,439 |
| Router TCP allowed | 0 / 8 | 8 | — |

**FAIL mục tiêu DNS**. UDP đạt ngưỡng p50 và p95 trong mẫu này, vẫn có timeout. TCP không đạt ngưỡng. Điều kiện dừng khiến hai nhóm TCP thiếu mẫu. Kết quả router TCP trong lượt này cũng không ổn định. ICMP kiểm riêng Hub 19/20, trung bình 102 ms, router 20/20, trung bình 8 ms. RSSI STA ở ảnh chụp `-61 dBm`. Hai bài đo ICMP và DNS không đo đồng thời. Chênh lệch nằm cả ngoài đường xử lý DNS, chưa định lượng Wi-Fi modem, socket scheduling hay mutex. Dữ liệu từng query trong `.local/v030-hw-perf/dev1-baseline.json`.

### Dev.2, SLAVE online và có lệnh Studio

| Nhóm | Hợp lệ / đã thử | Timeout | P50 / P95 / P99 (ms) |
| --- | ---: | ---: | ---: |
| Hub UDP allowed | 499 / 500 | 1 | 10,668 / 111,513 / 349,327 |
| Hub UDP blocked | 499 / 500 | 1 | 9,589 / 83,319 / 315,534 |
| Router UDP allowed | 500 / 500 | 0 | 6,040 / 29,047 / 118,897 |
| Hub TCP allowed | 500 / 500 | 0 | 36,675 / 67,032 / 128,512 |
| Hub TCP blocked | 500 / 500 | 0 | 35,125 / 94,049 / 306,381 |
| Router TCP allowed | 4 / 12 | 8 | 69,025 / 79,040 / 79,040 |

**FAIL mục tiêu DNS** trên dev.2. Cả bốn nhóm Hub đã thử đủ 500, hai timeout UDP. Dữ liệu cục bộ `.local/v030-hw-perf/dev2-uart-active.json`. Một đoạn đầu đo cùng lệnh REST/UART thử. Mẫu này không tách được tác động UART khỏi radio, thời gian và tải LAN. Cặp dev.3 cần chạy cùng lịch tải, bao gồm điều kiện UART thật bật và tắt.

**PASS_BUILD / PASS_HOST** hai gói dev.3 perf dùng cùng source, đặt tường minh `WIFI_PS_MIN_MODEM` hoặc `WIFI_PS_NONE`. GET `dns/performance` (authenticated) trả histogram theo UDP/TCP và cached/blocked/other, gồm thời gian từ recvfrom/accept đến socket write return, hàng đợi, TCP read, data mutex wait, policy lookup (gồm cả chờ mutex policy), cache, upstream và socket write. Percentile là chặn trên theo bucket. Config và REST báo task priority, RSSI và modem power-save. Mốc bắt đầu ở socket, kết thúc khi giao cho stack, không đo radio. Các app chẩn đoán chưa nạp để đối chứng A/B, PBKDF2 và phân vùng giữ nguyên. [Min modem](../artifacts/release/totet-0.3.0-dev.3-n16r8-perf-min.zip) · [Modem always-on](../artifacts/release/totet-0.3.0-dev.3-n16r8-perf-none.zip).

```powershell
python -m scripts.dns_latency_bench --hub 192.0.2.108 --control 192.0.2.1 --samples 500 --output .local/run-new.json
```

Với phép A/B, giữ cùng vị trí, AP, nhịp truy vấn và policy, kiểm mode từ REST, chụp bộ đếm trước/sau, đánh dấu lượt có batch UART hoặc HTTP. Chạy điều kiện idle riêng rồi mới lặp khi REST và UART hoạt động. Cần RSSI trong mỗi lượt, cache-hit delta, timeout, bền vững sau reconnect và kiểm auth. [Wi-Fi ESP-IDF 5.5](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-guides/wifi.html).

## Scope độc lập

- **PASS_HOST** review Balanced 7.119 domain, 65.491 B. Cả bảy hostname thiết yếu và suffix tổ tiên đều qua ngoại lệ. Ảnh giữ SHA đã kiểm phần cứng trong phiên trước. Kết quả chỉ đánh giá bộ đối chứng, danh sách active 6.005 giữ nguyên. Hai OTA slot 2,5 MiB theo đề xuất còn 1.632.736 B mỗi slot sau app MASTER dev.2. TAB1 200k còn 447.509 B mỗi slot 3 MiB theo mẫu. [Storage](../docs/BLOCKLIST_STORAGE.md).
- **PASS_HOST** Browser Shield 0.3.1 cho phép bật thêm site với quyền riêng, giữ built-in cụ thể dành cho hai trang đọc, có custom URL/cosmetic, ngoại lệ và pause. Edge và Cốc Cốc chạy fixture trên hai profile riêng. Chrome branded hiện bỏ switch `--load-extension`, harness chưa nạp được extension bằng switch. [Hướng dẫn](../docs/BROWSER_SHIELD.md) · [Thông báo Chrome](https://groups.google.com/a/chromium.org/g/chromium-extensions/c/1-g8EFx2BBY/m/S0ET5wPjCAAJ).
