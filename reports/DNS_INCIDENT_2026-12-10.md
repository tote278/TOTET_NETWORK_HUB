# Chẩn đoán Internet và DNS TOTET · 10/12/2026

Windows đang dùng DNS Automatic theo DHCP trên `TEST-NETWORK`, kênh 11, 2,4 GHz. Đối chiếu đọc trực tiếp thấy `192.0.2.1` và `123.23.23.23`, resolver mặc định `192.0.2.1`. HTTPS Google trả 200. Sau khi người dùng yêu cầu giữ cấu hình, tất cả phép đo DNS chỉ định resolver trong từng request. Không nạp board và không sửa router, DNS Windows, policy Hub hay cài đặt trình duyệt chính. Nguồn dữ liệu đo thực tế nằm ở `.local/dns-incident`.

## PASS trên đường đang dùng

- MASTER `192.0.2.109`, MAC `02:00:00:00:00:00`, firmware `0.3.0-dev.2`, RSSI STA `−62 dBm`. Laptop báo `−47` đến `−46 dBm`. DNS listener hoạt động, upstream thực `192.0.2.1`, dự phòng DHCP `123.23.23.23`. Free heap nội 190.727 B, min heap 166.919 B và free PSRAM 8.140.264 B lúc bắt đầu. Cuối đợt truy vấn có 392 query tích lũy, 241 cache hit, 52/96 entry, không ghi `upstream_errors`, `dropped` hoặc `tcp_fallback_errors`. Đây là quãng đo hữu hạn.
- Ma trận gồm 13 domain, A và AAAA, UDP cổ điển, UDP EDNS 1232 và TCP. Hub trả NOERROR 78/78, router 72/78 với 6 timeout TCP. Đợt ba luồng song song trả 24/24 trên mỗi resolver. CNAME `www.facebook.com` đúng, NXDOMAIN đối chứng `.invalid` đúng. Với `org DNSKEY`, EDNS 512 cho TC, truy vấn TCP trả 4 DNSKEY và EDNS 1232 cũng trả đủ qua UDP. Không thấy SERVFAIL ở lưu lượng thực đã lấy mẫu. Native fixture riêng kiểm lỗi upstream và TCP fallback.
- HEAD HTTPS ghim IP lấy trực tiếp từ từng resolver, giữ TLS/SNI đúng hostname. Cả 10 endpoint cho cùng mã giữa hai nhánh. Facebook, YouTube, ChatGPT, Google và hai URL chương truyện trả 200. Graph Facebook trả 400, API YouTube trả 405 và CDN ảnh YouTube trả 404 khi thử HEAD ở root. Các mã này xác nhận máy chủ đã phản hồi.

## FAIL và giới hạn truy nguyên

| Phép đo cùng SSID | MASTER `.109` | Router DHCP `.1` |
| --- | --- | --- |
| ICMP 20 gói | 19/20, min 5, trung bình 80, max 227 ms | 19/20, min 1, trung bình 3, max 13 ms |
| DNS A ấm · UDP | 60/60; p50 78, p95 141 ms | 59/60; p50 gần 0, p95 46 ms |
| DNS A ấm · TCP | 60/60; p50 125, p95 313 ms | 35/60; p50 94, p95 1.500 ms, giới hạn timeout |
| 24 DNS đồng thời có giới hạn | 24/24; p95 141 ms | 24/24; p95 46 ms |

Các lượt benchmark đầu dùng đồng hồ monotonic trên Windows, độ phân giải mẫu khoảng 15,6 ms. Script ghi thời gian bằng `perf_counter` cho lượt kế tiếp. Độ trễ cao của đường tới MASTER xuất hiện ngay ở ICMP và còn thấy khi cache ấm, trước khi quy lỗi cho upstream hoặc blocklist. Một số truy vấn TCP trực tiếp router cũng hết hạn. `WIFI_PS_MIN_MODEM` có thể làm trễ nhận tới một chu kỳ DTIM. Chưa có số DTIM hoặc phép đổi mode trên board, nên chưa quy độ trễ cho modem-sleep. [ESP-IDF Wi-Fi Power Save](https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32s3/api-guides/wifi.html)

### Đối chứng trình duyệt và blocklist

- Cốc Cốc cô lập trên DHCP mở trang vào Facebook, YouTube và Google, cùng TruyenQQ với 52 ảnh tải. Lượt mở video YouTube thật đạt `readyState=4`, đã phát đến 6,60 giây, `video.error=0`. Hai hostname video nhìn thấy ở lượt phát đều có A từ Hub, router và DHCP dự phòng. ChatGPT và GócTruyện gặp HTTP 403 challenge ở trình duyệt headless, trong khi HTTPS ghim IP tới hai site trả 200 với HEAD. Facebook feed đã đăng nhập và nghiệm thu ChatGPT/GócTruyện có phiên trình duyệt thật còn **UNKNOWN**.
- Request YouTube `rr5---sn-ntqe6nel.googlevideo.com` có `ERR_NAME_NOT_RESOLVED`. Ba lượt thử A và AAAA đều NXDOMAIN từ Hub, router và DHCP dự phòng. Sự cố cụ thể này xảy ra với DNS DHCP và chưa có bằng chứng do denylist TOTET.
- Trong 35 hostname lấy từ lưu lượng web và một số endpoint đối chứng, các phản hồi Hub NXDOMAIN trong khi router NOERROR gồm `assets.yougetwhatyoupayfor.net`, `googleads.g.doubleclick.net`, `mplmncb.com`, `static.cloudflareinsights.com`, `static.doubleclick.net` và `www.google-analytics.com`. Query Log xác nhận chặn 5 tên sau, cửa sổ log không còn ghi tên đầu. Các hostname first-party và CDN chức năng được quan sát trong đợt kiểm tra có phản hồi tốt. Chưa phát hiện false positive làm hỏng các trang đã đo. TCI1 6.005 rule giữ nguyên.
- Preferences profile Cốc Cốc hiện tại có AdBlock tích hợp `enabled=true`. Lượt chạy cô lập ghi `ERR_BLOCKED_BY_ADMINISTRATOR` trên một số tài nguyên quảng cáo. Chưa thấy override Secure DNS rõ ràng trong file cấu hình chính. Chưa xác minh DoH thực tế của phiên đăng nhập. Ở lần thử riêng, Cốc Cốc không quan sát được worker Browser Shield, nên chưa nghiệm thu tương tác extension trên profile đang dùng.

### Lỗi EDNS đã tái hiện và sửa trong mã

Parser firmware cũ từ chối cả phản hồi nếu phần Additional chứa bản ghi khác cùng với OPT, kể cả cấu trúc hợp lệ. Native test với một bản ghi bổ sung và một OPT thất bại trước sửa, sau sửa đi qua và có kiểm duplicate OPT vẫn bị từ chối. Chưa thu được phản hồi kiểu này trong request thất bại ban đầu, nên chưa nối nguyên nhân trực tiếp của Facebook/YouTube với lỗi parser này. [RFC 6891 §6.1](https://www.rfc-editor.org/rfc/rfc6891.html#section-6.1)

`RUN_TESTS.ps1 -Native -Browser` qua 36 Python, native DNS/transport và Edge. Hai candidate MASTER N16R8 có histogram và bản sửa EDNS build từ cùng source, khác chế độ power save. Đo A/B thực tế còn chờ phê duyệt app-only riêng. Bản sửa Windows chỉ bổ sung Status chỉ đọc và báo resolver đối chứng kể cả khi mDNS Hub biến mất. Tùy chọn khôi phục DNS tự động của hệ thống hiện do người dùng kiểm soát.

| Candidate | App | SHA-256 ZIP |
| --- | ---: | --- |
| [MIN_MODEM](../artifacts/release/totet-0.4.0-alpha.1-n16r8-perf-min.zip) | 1.017.152 B | `41a7e61f60870df5307d6ad48b1ae1e3d6bfe390197ae6b4087ccdc003473849` |
| [NONE](../artifacts/release/totet-0.4.0-alpha.1-n16r8-perf-none.zip) | 1.017.024 B | `6208a46b62736abd45b817656c8ba730ce6051a92ece781604b0d0db2a860fe1` |
