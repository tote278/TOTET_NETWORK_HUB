# Bảo mật V0.2

- Cấu hình mật khẩu quản trị khi thiết lập. PBKDF2-HMAC-SHA256 với salt ngẫu nhiên và 120.000 vòng. Một phiên quản trị kéo dài 30 phút. Năm lần đăng nhập sai tạm khóa thử trong một phút.
- Cookie HttpOnly/SameSite=Strict, CSRF trên thao tác quản trị, kiểm tra Origin/Host, JSON tối đa 2 KiB. Blocklist đi qua route xác thực riêng, giới hạn 8/64 KiB theo RAM/PSRAM, kiểm tra toàn bộ trước commit một NVS blob.
- NVS firmware có thể lưu Wi‑Fi password. Event log và response quản trị chỉ có trường cấu hình công khai. AP thiết lập dùng khóa WPA2 ngẫu nhiên theo boot, hiển thị một lần qua serial cục bộ.
- Hub dùng HTTP local và DNS thuần. Dùng mạng quản trị tin cậy trong giai đoạn thử nghiệm. HTTPS quản trị, DNS mã hóa, NVS encryption, secure boot và OTA ký số nằm ở giai đoạn sau.
- DNS listener bind IPv4 STA và chấp nhận client on-link thuộc subnet riêng. SoftAP và nguồn ngoài subnet không được phục vụ. Socket upstream được connect và xác minh ID/câu hỏi. Upstream lấy từ DHCP, không tự thêm dịch vụ DNS công cộng. Registry rule trên firmware mới bắt đầu rỗng.
- Query Log và thống kê IP/domain có giới hạn, lưu trong RAM và xóa khi tắt logging. Các bộ đếm tổng vẫn dùng để theo dõi hệ thống. Không cấu hình router hoặc DNS máy khi kiểm thử bằng truy vấn gửi thẳng đến IP của Hub.

