# Review V0.2.1 · 09/12/2026

## Rà soát trước khi dùng thường xuyên trên LAN

| Bề mặt | Bằng chứng và trạng thái |
| --- | --- |
| DNS transaction và poisoning | Native loopback PASS với gói sai ID. Firmware connect socket đến upstream, kiểm tra ID, QR và câu hỏi trước khi dùng data. Trường hợp đối chiếu trên N16R8 và tác động DNSSEC vẫn UNKNOWN. |
| DNS loop và cache | Native PASS cho source exclusion và loop in-flight, age/TTL/LRU. Trạng thái DNS trên board, các đường NAT và cache dưới Wi-Fi reconnect vẫn UNKNOWN. |
| Resolver ngoài LAN và flooding | Source bind vào IPv4 STA, lọc IP private/link-local cùng subnet. Hàng đợi có kích cỡ chung; chưa có quota riêng cho từng peer, nên một client local có thể lấy phần lớn lượt xử lý. Cần kiểm tra DROP, p95 và fairness trong fixture cô lập trước khi mở rộng sử dụng. |
| HTTP auth và CSRF | Source có ràng buộc Host/Origin, CSRF cho mutation, cookie HttpOnly/SameSite, PBKDF2 và khóa lượt thử theo toàn cục. Cả dashboard và uploader dùng cùng một phiên firmware, nên login mới có thể thay phiên hiện tại. PASS trên host cho API contract và Edge. Cần xác nhận hành vi thật tại IP Hub. |
| Secret và plaintext | Firmware dùng HTTP quản trị và DNS thường. Flash Encryption và Secure Boot của board đều disabled theo ROM. Cấu hình Wi-Fi trong NVS và backup Flash cần giữ cục bộ. Serial evidence chỉ ghi SSID setup, dùng cửa sổ local riêng để người dùng xem khóa. |
| Allocation và import | TCI1 có cap, CRC/thứ tự/format và kiểm tra headroom, native PASS khi cắt cụt hoặc đổi byte. Workflow laptop xác minh cert nguồn và SHA-256. Hash và CRC kiểm tra dữ liệu, HTTP upload cần session/CSRF. Peak allocator, heap phân mảnh và atomic commit trên board còn UNKNOWN. |
| NVS lỗi và riêng tư DNS | Cấu hình NVS lỗi dừng init trước AP; cần fixture recovery có backup. Trạng thái AP hiện tại xác nhận init NVS đi qua trong lần boot này. Query Log giới hạn RAM và có công tắc logging. Kiểm tra expiry, reboot và bật/tắt log thật vẫn UNKNOWN. |

Ưu tiên hoàn tất baseline P0 trên mạng thử nghiệm trước V0.3. Bản chạy vẫn là ảnh gốc V0.2.1. [Kiểm thử board](HARDWARE_VALIDATION.md) · [DNS runtime](../components/dns_service/dns_service.c) · [HTTP server](../components/web_server/web_server.c).

## Lỗi và kiểm thử

- V0.2.0 bỏ qua địa chỉ upstream đúng bằng STA nhưng vẫn có thể gửi một truy vấn quay lại chính router vừa gửi nó. Trong topology Hub → router → Hub, router có thể cấp ID mới. So transaction ID không phát hiện được vòng lặp. Regression tạo địa chỉ Hub/router/thứ hai, đổi transaction ID trong câu hỏi giống nhau, kiểm tra loại self/source, nhận ra query quay lại và giữ failover hợp lệ. Bản sửa phát hiện UDP re-entry trước queue và cả UDP/TCP tại worker. RCODE khi phát hiện là SERVFAIL. Có thể bỏ sót chu trình đổi địa chỉ hoặc câu hỏi. Cần kiểm tra ghi nhận nhầm khi lưu lượng từ cùng upstream trùng tên.
- V0.2.0 cấp cả buffer upload và text/index mới. Danh sách 2.048 tên miền host đã có dấu hiệu RAM xây chỉ mục lớn hơn dạng lưu. Test-first codec, CRC, prefix/suffix, cùng danh sách thật và đo footprint. TCI1 dùng one-buffer ownership, cap 32 KiB hoặc 64 KiB theo PSRAM, kiểm tra largest free block và giữ 64 KiB heap nội trước khi nhận buffer. Xác minh trước NVS commit, dùng O(1) swap dưới mutex. Bật/tắt compact giữ text cũ cho rollback.
- Connected upstream socket, ID và name/type/class kiểm tra trước cache. TTL giảm theo tuổi, phản hồi TC chuyển TCP, một request TCP phía client có deadline. Queued work vẫn có giới hạn toàn cục; per-IP fairness là hạng mục riêng. NXDOMAIN/NODATA được forward, cache âm chưa triển khai. Local block là NXDOMAIN theo policy, không tuyên bố DNSSEC xác thực cho trả lời tạo cục bộ.
- Khi đổi upstream hoặc rule, cache bị vô hiệu hóa. Upstream mặc định DHCP hoặc hai IPv4 do quản trị viên cấu hình. Trong chế độ manual Hub không gắn thêm resolver khác.
- HTTP login vẫn là local plaintext, session có thời hạn, PBKDF2 dùng salt và thường trực cookie HttpOnly, thao tác JSON/upload yêu cầu CSRF/Host/Origin. API compact kiểm tra file, kích thước, CRC và format. CRC phát hiện lỗi truyền/lưu, không thay xác thực hay chữ ký. Không có endpoint firmware tải URL tùy ý. DNS ACL vẫn giới hạn IPv4 riêng/on-link và Query Log có giới hạn RAM.

## Lựa chọn chỉ mục

| Hướng | Đánh giá |
| --- | --- |
| Sorted pointer/text pool V0.2.0 | Benchmark đối chứng cùng tập tên miền. Lookup nhanh, mảng pointer đắt và cần giữ text sau khi xây |
| String pool và offset | Có thể giảm pointer 64/32 bit nhưng vẫn lưu nguyên chuỗi và thêm offset từng domain |
| TCI1 front-coded | Nén prefix của tên đảo thứ tự byte, chỉ lưu offset mỗi 16 mục, giải mã hữu hạn khi lookup, xác minh exact trước kết luận. Chậm hơn nhưng giảm khoảng 2/3 footprint index trên host |
| Hash table | Có thể nhanh hơn, phải giữ chuỗi để exact comparison, còn tốn bucket và khoảng trống do load factor |
| Trie/radix nén | Có triển vọng cho suffix, cần benchmark representation transition và phân cấp node trên ESP32, tránh cấp phát phân mảnh |
| Bloom + exact lookup | Có thể tăng tốc miss khi exact index đắt. Bộ Bloom không được quyết định block, vẫn cần dung lượng exact index |
| Flash-backed và microSD | Có thể vượt cap RAM, cần cache page, đọc ngẫu nhiên, chống mất nguồn và wear. Không đổi layout ở candidate này |
| PSRAM | Giữ vùng cấp index/cache PSRAM và cap NVS tách biệt. Peak giữ bản cũ và bản mới, không dùng hết heap |

Mốc 5.000 domain cần 60.830 byte với dataset này. 20.000 cần 233.545 byte và 50.000 cần 571.356 byte. NVS DNS 256 KiB hiện còn chứa rule và upstream config, phải có chỗ cho bản ghi cũ, bản thay mới, GC và dữ liệu rollback. Vì vậy chưa mở cap. [Kết quả benchmark](../artifacts/benchmarks/dns-compact-0.2.1.json).

## Nguồn và phân phối

- StevenBlack hosts định dạng hosts, repository MIT và có nguồn hợp nhất. Dùng commit ghim đã có, 2.457.086 byte file đầu vào, để đo và tạo mẫu opt-in cục bộ. Giữ xuất bản bundle chính không có dữ liệu bên thứ ba cho đến khi rà nghĩa vụ các nguồn hợp nhất. [Repository](https://github.com/StevenBlack/hosts) · [License](https://github.com/StevenBlack/hosts/blob/master/license.txt).
- HaGeZi có nhiều tier/định dạng, GPL-3.0. Chọn tier nhẹ, ghi commit/URL/hash khi lấy mẫu. [Repository và chính sách danh sách](https://github.com/hagezi/dns-blocklists).
- OISD small/big có cập nhật cuốn chiếu và format theo client, FAQ ghi GPL-3.0. Không ghim hoặc nhúng bản rolling vào release. [OISD FAQ](https://oisd.nl/faq).
- Phương án URL tiếp theo ưu tiên công cụ laptop, HTTPS xác thực, giới hạn định dạng/kích thước, chính sách redirect/host và provenance trước parse. Bản hiện tại chỉ import file, tạo preview/metadata trên laptop và bắt đầu rỗng trên firmware mới.

