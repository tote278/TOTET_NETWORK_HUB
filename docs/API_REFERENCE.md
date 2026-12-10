# REST API v1

Gốc `/api/v1`. GET trả JSON. Mọi POST quản trị cần session và `X-CSRF-Token`, trừ setup/login. Content-Type là `application/json` tối đa 2 KiB, ngoại trừ nhập blocklist. Lỗi trả `{"error":"code"}`. 401 cần xác thực, 403 từ chối quyền/origin/CSRF, 409 vượt số quy tắc, 413 vượt kích thước, 429 quá tần suất và 501 khi runtime không triển khai route.

| Method và path | Contract |
| --- | --- |
| GET `auth/session` | `authenticated`, `setup_required`, `mode` và `csrf` có thể null |
| POST `auth/setup`, `auth/login` | `password` từ 12–64 byte. Trả session và cookie |
| POST `auth/logout` | `{}` đóng phiên |
| GET `system/status` | `mode`, `version`, `hostname`, `uptime_s`, `heap_free_bytes`, `heap_min_bytes`, `psram_total_bytes`, `psram_free_bytes`, `flash_total_bytes`, `flash_app_bytes`, `reset_reason`, `wifi`, `modules` |
| GET `system/health` | `state`, `mode` |
| GET `logs` | `items[]` với `event`, `uptime_s` |
| GET `storage/status` | `config`, `persistent` |
| GET/POST `config` | `hostname`, `wifi_ssid`, `dns_enabled`, `dns_logging`. `wifi_password` chỉ gửi trong request. SSID mới cần password, hoặc chuỗi rỗng cho mạng mở |
| POST `system/reset` | `{"confirm":true}` xóa cấu hình và rule của ứng dụng |
| GET/POST `wifi/scan` | POST `{}` bắt đầu scan. `in_progress`, `items[]` với `ssid`, `bssid`, `rssi_dbm`, `channel`, `security` |
| GET `dns/stats` | `total`, `blocked`, `cache_hits`, `upstream_errors`, `malformed`, `dropped`, `tcp_fallback_errors`, `untracked_clients`, `latency_ms`, `upstream`, `upstream_ip`, `history[]`, `history_allowed[]`, `history_blocked[]`, `top_blocked[]`, `clients[]`, `cache_entries`, `cache_capacity`, `cache_bytes`, `listening`, `enabled`, `paused_s` |
| GET `dns/queries` | `items[]` với `domain`, `type`, `result`, `latency_ms`, `uptime_s`, `client_ip` |
| GET `dns/blocklist` | `built_in[]` là preview tối đa 32 rule nhập, `allow[]`, `deny[]`, `imported_count`, `import_limit`, `import_bytes_limit`, `indexed_bytes`, `persistent` |
| POST `dns/blocklist/update` | `text/plain` dạng một domain/dòng. `*.domain` gồm domain gốc và tên miền con. Dòng trống và chú thích bắt đầu bằng # được bỏ qua. Thành công trả cấu trúc `dns/blocklist` |
| POST `dns/whitelist`, `dns/blacklist` | `domain`, `mode` exact/suffix, `operation` add/remove. Trả cấu trúc `dns/blocklist` |
| POST `dns/pause` | `seconds` nguyên 0–86400. 0 tiếp tục lọc. Không ngừng forward DNS |
| POST `dns/cache/clear` | `{}` xóa cache |
| GET `network/devices` | `items[]` chỉ simulator ở phiên bản này |
| GET/POST `simulation/scenario` | `scenario` normal/wifi_down/upstream_down và chỉ simulator |
| POST `simulation/query`, `simulation/reset` | `domain`, `type`, `client_ip` tùy chọn cho query. `{}` cho reset demo |

`wifi` có `state`, `ssid`, `ip` và `rssi_dbm`. `mode` là simulation hoặc firmware. `modules` có trạng thái active, simulated hoặc not_implemented. `top_blocked[]` gồm `domain` và `count`. `clients[]` gồm `ip`, `total` và `blocked`. Thời gian của Query Log dựa trên uptime, còn ba mảng lịch sử có 24 bucket một giờ. `latency_ms` là lượt forward gần nhất hoặc null khi không có mẫu. `cache_bytes` và `indexed_bytes` có thể null trong simulator. Trạng thái upstream online/offline/unknown lấy từ lần trao đổi thật hoặc kịch bản simulator. Các route OTA, monitor, MQTT, Robotics, Wake-on-LAN và LAN scan hiện trả 501.


## Bổ sung V0.2.1

- GET `system/resources` trả `internal_free_bytes`, `internal_min_bytes`, `largest_internal_block_bytes` và `dns_stack_min_bytes` (null khi không có mẫu hoặc dịch vụ không chạy). Stack là watermark thấp nhất trong DNS listener/workers của firmware.
- GET/POST `dns/upstreams` dùng object có `source` bằng `dhcp` hoặc `manual`, `primary`/`secondary` IPv4 có thể null. Đọc trả thêm `effective_primary`, `effective_secondary`. Manual cần primary hợp lệ, không trùng Hub hoặc secondary. Manual tách khỏi chế độ DHCP.
- `dns/stats` thêm `forwarding_loops`, `cache_only`. `upstream` có thêm `degraded` và `loop`. Thiếu traffic forward có thể giữ upstream ở `unknown`.
- POST `dns/blocklist/compact` nhận `application/octet-stream` chứa TCI1. Cap 32 KiB RAM nội, 64 KiB PSRAM. Index được kiểm tra CRC32, form và thứ tự trước khi commit. Có thể trả 503 `memory_budget` khi thiếu headroom. GET blocklist thêm `compact_active` và `compact_bytes_limit`.
- POST `dns/blocklist/rollback` nhận `{}` và phục hồi danh sách TXT còn lưu. Công cụ host tạo metadata/source SHA riêng; firmware chỉ ghi blob compact đã xác minh. Chưa có browser endpoint fetch URL.

### V0.3 dev

`dns/queries` có thể trả `result: "policy_changed"` khi điều kiện lọc đổi giữa lúc quyết định và chuẩn bị gửi. Client DNS nhận SERVFAIL trong trường hợp câu trả lời NXDOMAIN cũ đã hết hiệu lực. `dns/blocklist.import_limit` là giới hạn TXT. `compact_bytes_limit` là giới hạn tệp TCI1 còn `indexed_bytes` là bộ nhớ tổng dành cho các index đang dùng. [Chi tiết AdBlock](ADBLOCK_ENGINE.md).

`GET display/status` trên MASTER dev.2 trả trạng thái kết nối, kết quả lệnh (`pending`, `applied`, `rejected`, `timeout`), capability, `revision`, mode, sáng, tốc độ, power, chữ, pixel, mapping và `last_key` khi SLAVE gửi sự kiện. `POST display/command` dùng session và CSRF như đường ghi khác, nhận `{command,value}` cho text, mode, brightness, speed hoặc power. `mapping`, `pixels`, `preset` và `playlist` cần `revision` đang hiển thị để SLAVE từ chối ghi khi config đã đổi. 202 nghĩa là đã xếp hàng, 409 nghĩa là bận/offline. [Protocol](MASTER_SLAVE_PROTOCOL.md).

## Bổ sung V0.2.2 Reliability Update

- `system/status.wifi` thêm `phase`, `ap_active`, `pending`, `rolled_back`, `disconnect_reason`. `phase` là `recovery`, `retry`, `association_auth`, `dhcp`, `handoff` hoặc `online`. `ip` tiếp tục là địa chỉ đang dùng để quản trị. Trong `handoff`, giá trị là IP STA mới. `disconnect_reason` là mã Espressif hoặc `null` khi chưa có.
- `POST config` có thể báo `wifi_trial: true` rồi reboot thử Wi-Fi. Trong khi có trial, yêu cầu cấu hình mới trả 409 `wifi_trial_in_progress`. Chuyển sang cấu hình tốt sau 5 giây có IP ổn định. Hết 50 giây thì hoàn nguyên. MAC, hostname DHCP và recovery key đều được xử lý cục bộ; key không có trong API.
- `auth/setup` và `auth/login` giữ nội dung JSON và cookie hiện có. Một phép PBKDF2 được xử lý tại một thời điểm. Lượt song song nhận 503 `authentication_busy`. Login thành công thêm `Server-Timing` chứa thời gian hashing, xác thực, tạo session và xử lý ứng dụng.
- GET `dns/import_metrics` cho firmware trả `captured`, `bytes`, `elapsed_us`, `internal_before_bytes`, `internal_after_bytes`, `psram_before_bytes`, `psram_after_bytes` và các trường `*_min_bytes` khi đo vùng heap thành công trong cửa sổ import compact.
`GET dns/performance` có trong MASTER dev.3. Endpoint đã xác thực. Trả priority listener/worker và histogram theo UDP/TCP, nhóm cached/blocked/other. Đơn vị µs, percentile là giới hạn trên bucket, `max` là mẫu lớn nhất. Mỗi stage đếm số query thực sự đi qua giai đoạn đó. Thời gian socket kết thúc khi lệnh gửi trả về. [Phương pháp đo](../reports/V030_HARDWARE_PERFORMANCE.md).
