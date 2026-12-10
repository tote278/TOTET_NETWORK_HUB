# DNS Setup Assistant

Mở **Thiết lập DNS** trên dashboard LIVE của Hub. Trang hiển thị IPv4 STA, DNS listener, upstream, trạng thái tạm dừng và số rule chặn đã nạp. `Ready` xác nhận điều kiện trên Hub. Để xác minh máy khách đi qua Hub, chạy lệnh đối chứng ngay trên thiết bị đó. Không dùng địa chỉ của chế độ mô phỏng để cấu hình DNS.

## Windows và IP DHCP của Hub

Mở `http://totet-hub.local/` để giữ cùng origin khi DHCP cấp IP mới, hoặc dùng IP trong dashboard. Trường DNS Windows nhận địa chỉ IP. Dashboard dev.2 ghi nhận IP lần trước trên cùng origin và nhận báo cáo cục bộ để cảnh báo resolver khác Hub. Báo cáo đo trên máy được chạy lệnh, có thời hạn 24 giờ và mất hiệu lực khi IP Hub thay đổi.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File DNS_CLIENT.ps1 -Action Status -ReportPath .local/windows-dns.json
```

Chọn file JSON trong mục **Đọc báo cáo DNS từ Windows**. Để áp dụng trên máy này từ PowerShell quản trị, chạy lệnh dưới đây sau khi xác nhận. Chế độ Apply tự dò IP thật qua mDNS, xác minh Wi-Fi trực tiếp và kiểm phân giải A trước khi đặt địa chỉ.

Khi đang chẩn đoán và Windows đã ở Automatic, kiểm trực tiếp Hub bằng lệnh chỉ đọc dưới đây. `health` cho biết router và Hub có trả A, `defaultResolver` cho biết resolver mặc định của `nslookup`. Status vẫn tạo báo cáo nếu mDNS lỗi. Có thể so nhiều hostname, EDNS và TCP bằng `python -m scripts.dns_incident_probe --hub 192.0.2.109 --control 192.0.2.1 --output .local/dns-comparison.json`. Các phép thử này giữ DNS và SSID đang dùng.

```powershell
.\DNS_CLIENT.ps1 -Action Status -InterfaceIndex 23 -HubAddress 192.0.2.109
```

```powershell
.\DNS_CLIENT.ps1 -Action Apply -InterfaceIndex 23 -Confirm
```

Trước lần reboot hoặc flash MASTER tiếp theo, dùng DNS router tạm bằng `DNS_CLIENT.ps1 -Action Router -InterfaceIndex 23 -Confirm`. Khi dashboard, LIVE và DNS trực tiếp đã kiểm lại, chạy Apply. Để phục hồi nguồn DNS DHCP ban đầu, dùng `DNS_CLIENT.ps1 -Action Reset -InterfaceIndex 23 -RestoreIpv6Dns -Confirm`. Trên laptop này, thao tác ngày 10/12 giữ IPv6 SLAAC và default route, chỉ ngăn resolver IPv6 tự học bằng việc tắt DHCPv6 và DNS trong Router Advertisement riêng trên Wi-Fi. Kiểm tra IPv6 và bản chụp gốc trước khi dùng cách đó trên máy khác. [Báo cáo kiểm tra](../reports/V030_LIVE_IMPLEMENTATION.md) · [Microsoft DNS client](https://learn.microsoft.com/en-us/powershell/module/dnsclient/set-dnsclientserveraddress).

Nếu cần IP ổn định lúc sử dụng hằng ngày, cấu hình DHCP reservation trên router cho MAC STA đã xác minh của MASTER `02:00:00:00:00:00`. Kiểm tra DHCP pool và lease trước khi dành IP. Tính năng này không đổi router hoặc IP tĩnh của ESP32.

## Kiểm tra trước và sau khi chọn DNS

1. Từ một máy cùng LAN, chạy `nslookup example.com 192.0.2.108` nếu IPv4 hiện được dashboard hiển thị vẫn là `.108`. Sau đó chạy `nslookup example.com` để thấy resolver mặc định. Trên Windows có thể đối chiếu bằng `Get-DnsClientServerAddress -InterfaceAlias 'Wi-Fi'`.
2. Kiểm tra Secure DNS trong mục bảo mật của trình duyệt, Private DNS trên Android, DNS riêng của VPN và resolver IPv6 do LAN quảng bá. Hub hiện nghe IPv4 UDP/TCP 53. Truy vấn AAAA vẫn dùng được qua DNS IPv4. Máy khách có thêm resolver khác có thể gửi truy vấn ngoài Hub, kể cả resolver được ghi là dự phòng.
3. Khi một domain đối chứng có bản ghi dương trực tiếp upstream và rule chặn đã bật trên Hub, truy vấn riêng Hub có thể trả NXDOMAIN trong khi direct upstream vẫn dương. Kiểm tra Query Log để đối chiếu. Tỷ lệ query bị chặn không đo tỷ lệ quảng cáo biến mất.

## Cấu hình từng thiết bị

- **Windows 11**. Ghi lại DNS đang dùng. Mở Settings → Network & internet → Wi-Fi hoặc Ethernet → thuộc tính kết nối → DNS server assignment → Edit. Chọn Manual, bật IPv4, nhập IP Hub, giữ IP assignment qua DHCP. Hub dùng DNS thường nên không dùng mẫu DoH cho địa chỉ Hub. Trả DNS server assignment về Automatic hoặc điền lại cấu hình đã ghi để hoàn nguyên. [Microsoft Support](https://support.microsoft.com/en-us/windows/experience/connectivity-networking/essential-network-settings-and-tasks-in-windows).
- **Android**. Nếu phiên bản máy có mục DNS riêng từng Wi-Fi, chỉ áp dụng cho mạng quản trị. Private DNS provider hostname cần DoT, khác với cổng 53 của Hub. Nếu giao diện chỉ cho đổi DNS cùng IP tĩnh hoặc cần giữ DHCP, dùng cấu hình DHCP LAN của router sau thử nghiệm. Hoàn nguyên DNS Wi-Fi hoặc chế độ Private DNS về giá trị trước đó. [Android Help](https://support.google.com/android/answer/9654714).
- **iOS/iPadOS**. Settings → Wi-Fi → nút thông tin của mạng → Configure DNS → Manual. Ghi lại DNS đang có trước khi nhập IP Hub. Để hoàn nguyên, chọn Automatic hoặc khôi phục danh sách thủ công trước đó. [Apple Support](https://support.apple.com/guide/iphone/manage-wi-fi-settings-iphw5gjwl8k2/ios).
- **Router**. Chỉ đổi DHCP DNS của LAN sau khi chạy ổn định trên một máy. Ghi lại DNS đang cấp và lấy IP Hub ổn định bằng DHCP reservation. Kiểm tra riêng DNS IPv6, DNS dự phòng, chính sách router và mạng khách. Để hoàn nguyên, phục hồi DNS DHCP cũ rồi kết nối lại máy khách để lấy lease mới. [Apple Support về cấu hình router](https://support.apple.com/en-us/102766).

## Dấu vết laptop trong phiên 09/12/2026

Windows Wi-Fi liệt kê resolver IPv4 `192.0.2.1` và `123.23.23.23`. Truy vấn mặc định bằng `nslookup` chọn `192.0.2.1`. Wi-Fi có route IPv6 mặc định, nhưng danh sách DNS IPv6 trên interface đó trống. Các adapter ảo/VPN vẫn có thể có đường DNS khác tùy chính sách Windows và ứng dụng. Cốc Cốc 156.0.8078.102 ở hồ sơ tách biệt báo Secure DNS `automatic`; file cấu hình hồ sơ thường chưa có override đọc được. Chưa quan sát được DoH trong phiên duyệt web thật của hồ sơ đang dùng. Kết quả Windows giải thích vì sao số query gửi Hub thấp. [Báo cáo LIVE](../reports/LIVE_VALIDATION_2026-12-09.md).
