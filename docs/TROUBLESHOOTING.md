# Khắc phục kết nối và DNS

1. Kiểm tra cổng COM và nhận diện USB, IP máy cùng subnet và neighbor cho IP/MAC Hub. Nếu COM có nhưng STA không tới được, nghe Serial thụ động và kiểm SSID AP thiết lập hoặc DHCP lease. Đọc trạng thái Wi-Fi trước khi thử thay đổi cấu hình.
2. Mở dashboard bằng IP đã xác minh. Đối chiếu **LIVE MODE**, version và listener. Chỉ thử đăng nhập sau khi có HTTP. Mật khẩu nằm trong cấu hình local đã được Git bỏ qua.
3. So sánh `Resolve-DnsName example.com -Server <IP-Hub> -DnsOnly` với truy vấn mặc định. Thử riêng `-Type AAAA` và `-TcpOnly`. Kiểm tra `Get-DnsClientServerAddress -InterfaceAlias 'Wi-Fi'` và Secure DNS/Private DNS trên thiết bị. Nếu log Hub trống mà DNS chỉ định tới Hub có phản hồi, kiểm đường resolver của OS/trình duyệt.
4. Kiểm `enabled`, `paused_s`, upstream, dung lượng list và exact/suffix. Chọn một domain đang trả dương qua upstream và có rule thử đã biết. Whitelist có ưu tiên. Kiểm TTL và cache hit khi AdBlock bật lại. Nếu host được chặn nhưng quảng cáo khác còn hiển thị, xem request domain và resource type trong profile thử riêng. [Chẩn đoán ngày 10/12](../reports/ADBLOCK_RELIABILITY_DIAGNOSIS.md).

Để người dùng đưa Windows về DNS DHCP, vào **Settings → Network & internet → Wi-Fi → Hardware properties**, chọn **Edit** cạnh **DNS server assignment**, chọn **Automatic (DHCP)** rồi **Save**. Giao diện có thể khác theo Windows build. Kiểm kết quả bằng `Get-DnsClientServerAddress`. Tách thao tác này khỏi test chỉ định server để tránh gián đoạn mạng. [DNS Setup Assistant](DNS_SETUP.md).
