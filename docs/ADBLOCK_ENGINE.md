# AdBlock Engine

`dns_service` nhận UDP/TCP 53 của IPv4 STA on-link. `worker()` kiểm tra whitelist exact/suffix trước deny và blocklist, rồi mới cache hoặc upstream. TCI1 `dns_compact_match()` đối chiếu exact theo nhãn, không dùng probabilistic match. Một lần đổi hiệu lực lọc xóa cache TTL dương. Worker xét lại quyết định khi gửi để xử lý query đang chờ upstream. Mất subnet hoặc đổi upstream làm mất giá trị thế hệ mạng cũ. [Mã runtime](../components/dns_service/dns_service.c) · [Policy](../components/dns_service/dns_policy.c).

NXDOMAIN do Hub chỉ áp dụng theo tên trong question, kể cả khi query type là AAAA. Cache giữ trả lời dương hợp lệ, giảm TTL khi trả lại. Truy vấn CNAME không triển khai chính sách riêng cho target của RR. URL, hình/banner cùng hostname, popup DOM và trình duyệt dùng DoH nằm ngoài phạm vi DNS 53. [Giới hạn và kiểm tra](../reports/ADBLOCK_RELIABILITY_DIAGNOSIS.md).

Chạy `powershell -NoProfile -ExecutionPolicy Bypass -File RUN_TESTS.ps1 -Native -Browser` từ gốc dự án. Muốn kiểm tra live, dùng `Resolve-DnsName -Server <IP-Hub>` với A/AAAA và `-TcpOnly`, ghi rõ DNS đích từng phép đo. [API](API_REFERENCE.md) · [Thiết lập DNS](DNS_SETUP.md).
