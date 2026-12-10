# Live Validation và sử dụng hằng ngày · 09/12/2026

## Nạp và phương án quay lui

Board là ESP32-S3 rev v0.2 N16R8, COM20 CH343 `REPLACE_USB_SERIAL`, MAC `02:00:00:00:00:00`. Trước mỗi lượt nạp, kiểm tra SHA-256 của ZIP và manifest, Flash 16 MiB, PSRAM khai báo 8 MiB, và digest trực tiếp từ board của bootloader, partition table và app đang chạy. Lượt RC.3 giữ chính xác app V0.2.1 làm rollback. Lượt sửa lỗi RC.4 giữ chính xác app RC.3 làm rollback. Cả hai lượt chỉ ghi app ở `0x10000` và esptool xác minh lại sau ghi. Bootloader `0x0`, bảng `0x8000`, NVS và eFuse không bị công cụ nạp ghi. Backup Flash gốc vẫn ở `.local` ngoài Git.

Lượt thử đầu RC.3 bị chặn trước ghi vì wrapper yêu cầu upload lại stub đã chạy. Lượt ghi sau thành công và esptool xác minh digest. Một lệnh đọc lại ngay trên cùng handle gặp lỗi giao thức khi stub đã chuyển trạng thái. Lần xác minh độc lập sau đó kết nối lại và đọc khớp cả ba vùng. Không lặp ghi vì lỗi đọc lại. Bằng chứng trong `.local/rc3-live-2026-12-09/` gồm `upload.log`, `upload-retry.log`, `readback.log`, `boot.json`, `upload-rc4.log`, `readback-rc4.log`, `boot-rc4.json`.

| Mốc | Phiên bản | Thực tế |
| --- | --- | --- |
| Nạp app 957.712 B | RC.3 | **PASS** esptool xác minh cả bootloader, partition và app sau ghi |
| Boot và Wi-Fi cũ | RC.3 | **PASS** bootloader IDF 5.5.0, Flash 16 MB, PSRAM khả dụng 8.388.608 B, STA trở lại `192.0.2.109`, đúng MAC và trạng thái đã có admin |
| Nhập app sửa lỗi 960.608 B | RC.4 | **PASS** digest app đọc lại, boot ESP-IDF 5.5.0, giữ cấu hình STA và admin, `192.0.2.109` phục hồi |

Để rollback sau phê duyệt, xác minh lại board và hash rồi ghi riêng app N16R8 ở `0x10000`. RC.3 quay về được qua [gói RC.3](../artifacts/release/totet-0.2.2-rc.3-n16r8.zip). [V0.2.1 gốc](../artifacts/release/totet-0.2.1-n16r8.zip) là mốc ban đầu nếu cần. Chỉ chạy rollback khi trial Wi-Fi đã kết thúc. V0.2.1 vẫn đọc schema NVS `settings` 1. Không dùng ảnh backup gốc thay rollback app thường vì ảnh đó chứa layout trước TOTET và bí mật.

## RC.3 trên phần cứng

- **PASS** dashboard, HTTP Host IP thuần và `:80` đều trả 200. Windows phân giải `totet-hub.local` thành `192.0.2.109`; phản hồi mDNS trên wire đến từ chính board và GET tên `.local` trả 200. Android/iOS chưa đo trên thiết bị có sẵn.
- **PASS** A/AAAA qua UDP/TCP trả bản ghi. Trong lần login thật, REST công khai song song trả 12/12, DNS UDP và TCP cũng có phản hồi dương suốt cửa sổ kiểm tra. Login chính vẫn **FAIL** vì client đợi 15.060,533 ms rồi timeout. Một phép chẩn đoán với mật khẩu fixture sai duy nhất trả 401 sau 15.801,010 ms đợi header; yêu cầu cạnh tranh trả 503 `authentication_busy` nhanh. Điều này xác nhận worker và đường gửi phản hồi có hoạt động. RC.3 chạy worker cùng mức idle; trong ESP-IDF cài trên máy, `configIDLE_SHOULD_YIELD=0` và time slicing bật. Chưa định lượng riêng phần trễ scheduler so với network trong hai ảnh.
- **Sửa RC.4**. Chạy worker một mức trên idle và nhường một tick mỗi 1.024 vòng. Giữ nguyên PBKDF2-HMAC-SHA256 120.000 vòng, salt 16 B và digest 32 B. Host so với `hashlib.pbkdf2_hmac` trên 1, 2, 4.097 và 120.000 vòng, kiểm tra số lần nhường và xóa khi lỗi. Edge đã qua DNS Setup Assistant trong simulator. [Gói RC.4 N16R8](../artifacts/release/totet-0.2.2-rc.4-n16r8.zip).

## Đường DNS laptop và triển khai

`nslookup example.com` dùng `192.0.2.1`. DNS IPv4 trên Wi-Fi là `192.0.2.1` và `123.23.23.23`; Wi-Fi có IPv6 default route, nhưng không có resolver IPv6 đang cấu hình trên chính Wi-Fi. Adapter ảo/VPN khác vẫn có mục DNS riêng; Windows có chính sách NRPT đang hoạt động. Chưa quy mọi ứng dụng về cùng đường DNS chỉ từ kiểm tra mặc định. Cốc Cốc 156.0.8078.102 đọc bằng hồ sơ tách biệt báo `dns_over_https.mode=automatic`; không thấy override tại các file hồ sơ thường. Chưa bắt được lưu lượng DoH của phiên duyệt thật.

RC.4 có trang [Thiết lập DNS](../docs/DNS_SETUP.md) với địa chỉ Hub, trạng thái resolver/upstream/rules, lệnh đối chứng, hướng dẫn Windows 11, Android, iOS, DHCP LAN, Secure DNS và đường hoàn nguyên. Gói TCI1 đã ghim 65.503 B, 6.005 domain, SHA-256 `e45b0a72b7d74eb343e0612077b09eb746514a54833700fb995368d52e6699a6`, lưu trong `.local`. Chỉ bật danh sách hằng ngày sau khi gate tương ứng đạt và người dùng xác nhận. Các bài đối chứng chỉ thay rule tạm và cần xác minh khôi phục.

## RC.4 trên phần cứng

| Kiểm tra | Kết quả và bằng chứng |
| --- | --- |
| Boot, Wi-Fi và LIVE | **PASS** authenticated REST báo `0.2.2-rc.4`, `mode=firmware`, STA hiện vẫn ở `192.0.2.109`, tài khoản cũ đăng nhập được |
| Auth có tải đồng thời | **PASS** TCP 352,067 ms; gửi request 0,549 ms; đợi headers 11.028,354 ms; tải body 0,045 ms. Board báo PBKDF2 10.835,550 ms, auth check gồm hashing 10.835,578 ms, session creation 0,315 ms, application 10.837,388 ms. HTTP, DNS UDP và DNS TCP đều 12/12 trong lúc login |
| Cookie, CSRF và Host | **PASS** `HttpOnly`, `SameSite=Strict`, thiếu CSRF và Origin không khớp trả 403, Host có `:80` trả 200 |
| Manual → DHCP | **PASS** chọn manual với resolver địa phương đã biết, kiểm tra trả lời, trả lại DHCP và tiếp tục phân giải. Settings cuối khớp snapshot |
| Cache và rule tạm | **PASS** hit tăng 50, TTL 91 → 89, exact/suffix, whitelist, pause/resume được đối chiếu trực tiếp upstream |
| Heap/PSRAM/stack | **PASS số đo runtime** heap nội free 200.487 B, minimum từ boot 191.911 B, largest block 124.928 B, PSRAM usable 8.388.608 B, free 8.208.196 B và DNS stack watermark 1.336 B ở snapshot sau đăng nhập |
| TCI1 cùng tải | **FAIL lượt đầu / PASS lượt đo lại**. Lượt đầu HTTP 400 và request tài nguyên đồng thời chờ header 2.645,701 ms. Root cause chưa xác định. Lượt đo lại nhập đủ 6.005 domain, đối chiếu trên board và hồi phục policy PASS |
| SSID không tồn tại | **PASS board** trial staged, UART thấy AP phục hồi và nhiều reason `201` (không tìm thấy AP). Hết deadline, xác minh `rolled_back=true`, `wifi_state=online` và REST cấu hình khớp last-known-good. Fixture chỉ thay mạng đích tạm của Hub; laptop tiếp tục dùng DNS router |
| Các tình huống Wi-Fi khác | **BLOCKED board** mật khẩu sai và DHCP im lặng cần mạng fixture riêng. Mất lease, deadline DHCP và backoff có native regression PASS |

Không quy RC.4 nhanh hơn login V0.2.1. Lượt nền V0.2.1 trước đó chờ khoảng 10,09 giây nhưng làm request HTTP khác timeout. RC.4 chờ khoảng 11 giây, với header p95 301,802 ms của các lượt HTTP song song và p95 DNS UDP/TCP 341,755/377,711 ms, mỗi nhóm 12 mẫu. Lượt load fixture riêng trở về DHCP và khôi phục policy.

| Đường đi hoặc giai đoạn | Kích cỡ mẫu | p50 / p95 / p99 trên LAN |
| --- | ---: | ---: |
| Upstream trực tiếp UDP | 12 | 5,606 / 31,578 / 31,578 ms |
| Upstream trực tiếp TCP | 12 | 68,199 / 929,541 / 929,541 ms |
| Hub cold UDP | 5 | 29,094 / 31,960 / 31,960 ms |
| Hub warm UDP, 1 / 2 / 4 socket | 12 mỗi mức | p95 lần lượt 216,304 / 204,963 / 203,247 ms |
| Hub warm TCP | 12 | 136,125 / 404,914 / 404,914 ms |
| Hub blocked UDP | 12 | 108,802 / 354,441 / 354,441 ms |

Mỗi mức tải có 0 timeout trong các mẫu trừ bài import HTTP ghi riêng. Tất cả socket DNS phát từ laptop, chưa chứng minh fairness giữa các thiết bị. Các giai đoạn lạnh/ấm chạy nối tiếp và upstream trực tiếp không cùng thời điểm với tải Wi-Fi, nên chưa đủ để kết luận về chênh lệch latency do cache, mutex hoặc ưu tiên task. Log có timestamp trong `.local/rc3-live-2026-12-09/acceptance-rc4.json`.

### Đo lại TCI1, Wi-Fi scan và khôi phục

Lượt `import-rc4.json` xác minh file 65.503 B, HTTP 200 và 6.005 domain đã active. Board đo import **887,986 ms**. Trong cùng cửa sổ, HTTP đợi header 920,188 ms; DNS có 8/8 và p95 44,386 ms. Đọc `dns/import_metrics` xác nhận PSRAM trước/min/sau **8.208.196 / 8.142.628 / 8.142.656 B**, internal trước/min/sau **196.823 / 194.755 / 200.215 B**. Scope heap là watermark cho cả tác vụ đồng thời. Lượt Wi-Fi scan 12/12 từ hai socket, p95 202,942 ms.

`a8.net` có hai bản ghi A qua Hub và upstream trước import. Hub trả NXDOMAIN sau import và sau reboot; upstream vẫn trả hai A. Query Log ghi `allowed`, `cached` và `blocked`. Sau rollback, blocklist khớp policy trước và Hub trả hai A cho `a8.net`. Lỗi HTTP 400 lượt trước chưa tái hiện. Một lần đo 400 và một lần 200 chưa đủ để quy nguyên nhân cho thời hạn đọc request, mutex hoặc Wi-Fi; giữ đây là mục theo dõi trước khi phát hành.

### Artifact RC.4 và điều kiện phát hành

**PASS** 30 unittest Python, native C gồm 20.000 mutation, PBKDF2 vector 120.000 vòng và Edge. Base app **952.848 B**, N16R8 app **960.608 B**. Đã kiểm CRC, SHA-256, manifest và so bootloader/partition của cả hai với V0.2.1. N16R8 ZIP SHA-256 `68450a300f9a4acbe3010bfe4cc5f7e8d04bbae17e2f27422c9a835e9f24e565`. Sáu ZIP release gốc, RC.3 N16R8 và backup Flash gốc khớp SHA-256 trước phiên. [N16R8](../artifacts/release/totet-0.2.2-rc.4-n16r8.zip) · [Manifest N16R8](../artifacts/firmware/0.2.2-rc.4/n16r8/manifest.json) · [Base](../artifacts/release/totet-0.2.2-rc.4-base.zip).

RC.4 vẫn là candidate. Chưa có fixture HIL riêng cho Wi-Fi sai mật khẩu hoặc DHCP timeout. Chưa xác minh Android/iOS mDNS và chưa đánh giá đủ độ lặp lại của lỗi import dưới tải. TCI1 hằng ngày đang chờ các gate và phê duyệt kích hoạt. Không mở V0.3 theo kết quả chưa hoàn chỉnh.

## TAB1 và gate tiếp theo

Prototype adapter NOR qua test host ở 50.000, 100.000 và 200.000 domain, gồm khôi phục marker ghi dở và payload lỗi. Slot 3 MiB chứa được mẫu 200.000 domain với 447.509 B dư, khoảng 660 sector erase trong một lần cài theo mô hình. Hai OTA slot 2,5 MiB vẫn giữ factory/recovery và metadata riêng. [Layout và migration](../docs/BLOCKLIST_STORAGE.md) · [Kết quả host](../artifacts/benchmarks/tab1-nor-host-2026-12-09.json).

Fixture phần cứng với sai mật khẩu trên AP riêng và DHCP timeout cần một mạng thử độc lập với mạng đang dùng. Kết quả trên native chỉ xác minh state machine và deadline, chưa đủ để công nhận fixture HIL. Không dùng dữ liệu mô phỏng để mở gate V0.3.
