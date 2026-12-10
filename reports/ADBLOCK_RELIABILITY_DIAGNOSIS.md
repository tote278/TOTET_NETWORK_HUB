# Chẩn đoán AdBlock bật lại · 10/12/2026 (UTC+7)

**Đã tìm lại Hub ở `192.0.2.108`.** DNS LIVE hiện chặn được qua Hub. Hai nguyên nhân đã xác minh cho những gì quan sát trong phiên là địa chỉ Hub thay đổi và Windows dùng resolver của router. Nguyên nhân của lần bật lại trước đây vẫn UNKNOWN. Bản `0.3.0-dev.1` sửa một đường đua DNS, một lỗi bộ biên dịch và một lỗi hiển thị, đã kiểm thử trên máy phát triển.

## Bằng chứng hiện trường

| Kiểm tra 10/12 | Kết quả | Bằng chứng |
| --- | --- | --- |
| COM20 | PASS nhận diện USB | CH343 `1A86:55D3` đúng serial đã biết. Mở 115200, DTR/RTS thấp, 12 giây không có sự kiện nằm trong mẫu lọc. Không đủ để suy ra trạng thái STA hoặc firmware đang chạy. |
| IP LAN cũ | FAIL | Lúc đầu neighbor `192.0.2.109` báo `Unreachable`, HTTP hết hạn 4 giây. Lần đọc mạng sau đó thấy IP cũ từng hiện MAC khác. |
| DNS trực tiếp | FAIL tại IP cũ | `example.com` qua UDP A/AAAA và TCP A đều hết hạn 2 giây. Router `192.0.2.1` trả dương 3/3 với cùng ba phép thử. Bằng chứng `direct-dns.json` trong thư mục `.local/v030-2026-12-10/`. |
| DNS mặc định laptop | PASS xác định đường đi | Wi-Fi trên 2,4 GHz, Windows liệt kê `192.0.2.1` và `123.23.23.23`. `nslookup` mặc định chọn router. Kết quả xác nhận các truy vấn kiểu này đi qua router trong phiên hiện tại. DoH và định tuyến riêng của trình duyệt chưa đo. |
| Tìm lại Hub | PASS_HARDWARE | Laptop `192.0.2.102/24`, gateway `192.0.2.1`. Windows mDNS, `Get-NetNeighbor` và lượt ARP theo MAC STA `02:00:00:00:00:00` cùng xác nhận `.108`. `GET auth/session` trả 200 tại IP mới. |
| Đăng nhập và đọc policy | PASS_HARDWARE RC.4 | LIVE `0.2.2-rc.4`, DNS bật, pause 0, TCI1 6.005 domain, bốn deny riêng, không có allow riêng. Upstream DHCP online. Login HTTP 200, PBKDF2 10.557 ms và tạo session 0,317 ms. Trong lúc login, A/UDP và AAAA/TCP vẫn trả dương. |
| Đối chứng DNS | PASS_HARDWARE RC.4 | `a8.net` A qua router trả dương bằng UDP/TCP, qua Hub trả NXDOMAIN trên cả hai giao thức. AAAA ở router trả NOERROR/NODATA, Hub trả NXDOMAIN. `example.com` A/AAAA cho phép, cache tăng ba hit và blocked tăng ba trong lượt thử. |
| Tài nguyên | PASS_HARDWARE RC.4 | PSRAM usable/free 8.388.608/8.142.656 B, heap nội free/min 202.687/189.619 B, largest block 124.928 B, DNS stack watermark 1.400 B. Dữ liệu chụp tại thời điểm kiểm tra, chưa đo peak import lần này. |

**Phép đo lặp trên RC.4.** Một laptop gửi 96 query A luân phiên, 12 mỗi tổ hợp domain/giao thức/resolver, chờ 120 ms giữa các lượt. Hub chặn `a8.net` 24/24, router trả dương 24/24. `example.com` cho phép cả 48/48. Không timeout. DNS socket elapsed p50 Hub/router của `example.com` là 85,27/6,20 ms UDP và 84,49/65,34 ms TCP. p95 Hub tương ứng 325,17 và 779,93 ms. Độ trễ này gồm Wi-Fi và socket scheduling. Mẫu nhỏ, cache tự nhiên, và không đủ để quy phần chênh lệch cho thiết bị hay dự báo throughput. Dữ liệu `.local/v030-2026-12-10/live-readonly-benchmark.json`.

**Đối chứng trang truyện.** Hub và router cùng trả A dương cho `truyenqqko.com`, `st.truyenqqko.com`, `i.hinhhinh.com` và `goctruyentranhvui41.com`. `assets.yougetwhatyoupayfor.net`, `mplmncb.com` và `bundlemoviepumice.com` có A dương khi hỏi router và NXDOMAIN qua Hub. REST xác nhận deny hiện có bốn tên đã kiểm, gồm ba tên trên và `gp.allooparmack.com`. Dấu vết Query Log đã lọc theo địa chỉ laptop và hai tên đối chứng có một `allowed`, 15 `cached` và 16 `blocked`; không lưu log ngoài mẫu. Phần ảnh, chuyển chương, tìm kiếm và overlay cần regression trình duyệt riêng.

## Tái hiện và bản sửa

1. **Cache và truy vấn đang chờ upstream.** RC.4 kiểm tra `enabled/pause_until` một lần trước forward và chỉ rà lại thế hệ mạng khi gửi. Chuỗi có thể xảy ra là tắt hoặc pause, nhận yêu cầu cho domain vốn bị chặn, chuyển lại bật, rồi nhận câu trả lời dương từ upstream. Đường cũ cho phép gửi câu trả lời đó. Khi chặn đã bật ổn định thì rule được tra trước cache, nên chưa có bằng chứng rằng cache dương tự vượt chính sách ở trạng thái ổn định. [Worker và cache](../components/dns_service/dns_service.c).
2. **Bản sửa trạng thái.** Đổi hiệu lực bật/tắt, pause/resume hoặc hết hạn pause xóa cache. Thay rule cũng xóa cache qua đường cập nhật hiện có. Worker tái xét quyết định sát lúc chuyển phản hồi cho socket. Trả NXDOMAIN nếu policy mới chặn, hoặc SERVFAIL có nhãn `policy_changed` nếu phản hồi đã chuẩn bị là NXDOMAIN và policy vừa cho qua. Kết quả từ thế hệ cache cũ không đi vào cache mới. Thời điểm quyết định TCP là trước khi giao dữ liệu cho lần ghi bounded. Negative cache chưa triển khai. [Native regression](../tests/dns_v02_test.c).
3. **False positive của compiler.** Test đỏ cho thấy `news.example##.ad`, ngoại lệ cosmetic và CSS injection có thể bị rút thành hostname do thao tác tách tại `#`. Cả workflow nhiều nguồn và công cụ TCI1 thô đã được sửa. Firmware TXT parser kiểm tra hostname nguyên dòng và từ chối cú pháp như vậy. [Test đỏ/xanh](../tests/test_blocklist_workflow.py).
4. **Đếm compact.** Edge test đỏ quan sát `1 / 256` sau nhập TCI1 trên simulator. UI hiện `1` ở chế độ đó, vẫn `1 / 256` cho TXT, và hiện ngân sách byte riêng. Cùng UI dùng cho firmware. [Edge regression](../tests/browser_smoke.mjs).

## Kiểm tra chuyển trạng thái trong phiên được duyệt

1. Mở dashboard LIVE bằng [IP mới](http://192.0.2.108/) hoặc [mDNS](http://totet-hub.local/). Đối chiếu query mặc định của OS với query chỉ định server, UI Query Log và đồng hồ đếm. Hiện Windows đi qua router, có thể chạy phép thử chỉ định Hub mà không đụng cấu hình Windows.
2. Dùng domain đối chứng dương tại upstream, chẳng hạn `a8.net` nếu còn nằm trong fixture ngày 09/12, rồi thử UDP/TCP A và AAAA, exact/suffix, allow trước deny. Ghi riêng trường hợp upstream có A nhưng không có AAAA. DNS hiện áp rule theo tên câu hỏi. CNAME đích trong phần trả lời, DNSSEC và IP trực tiếp là các ca kiểm riêng, chưa xác minh chặn alias theo đích.
3. Trong môi trường được duyệt thay đổi policy, lần lượt disable/enable, pause/resume/hết hạn, thay hoặc rollback file, upstream chậm; ghi TTL, cache, errno và task health. Tạo truy vấn in-flight đúng thời điểm đổi trạng thái bằng upstream fixture có thể trì hoãn. NVS persistence sau reboot/power loss, Wi-Fi reconnect và đổi resolver trên OS cũng cần phiên được duyệt. Giữ snapshot policy và khôi phục sau test.

Việc xóa cache ở Hub chỉ có hiệu lực khi client hỏi Hub. TTL và cache trên Windows, trình duyệt hoặc Service Worker có thể giữ dữ liệu cũ, và trình duyệt có thể tái dùng socket đang mở. Dùng query chỉ định server và kiểu bản ghi để chẩn đoán, rồi kiểm riêng đường đi của ứng dụng.

**Phạm vi xác minh.** PASS_HOST gồm test logic chuyển trạng thái và 20.000 parser mutation. PASS_SIMULATOR gồm Edge và API. PASS_BUILD gồm base/N16R8. PASS_HARDWARE trong bảng thuộc RC.4 và kiểm tra chỉ đọc. Bật/tắt, pause/resume, nhập lại blocklist và dev build trên board đang BLOCKED do cần quyền thử riêng. Không có bằng chứng RAM gây lỗi. Dữ liệu đã lọc ở `.local/v030-2026-12-10/moved-ip-live.json`. [LIVE RC.4 ngày 09/12](LIVE_VALIDATION_2026-12-09.md).
