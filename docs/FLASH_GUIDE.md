# Upload và kiểm thử ESP32-S3

## Chọn profile trong VS Code

1. Mở `D:\esplocal\TOTET_NETWORK_HUB`. Chọn PlatformIO environment `totet-s3-base` cho ESP32-S3 có ít nhất 4 MB Flash. Chọn `totet-s3-n16r8` khi đã xác nhận nhãn 16 MB Flash và PSRAM octal.
2. Cắm board và đối chiếu cổng COM mới trong PlatformIO Devices hoặc Windows Device Manager. Các cổng thu được trong phiên này là Bluetooth COM6/COM9. Cần xác định cổng USB đúng của board.
3. Khi đã cho phép ghi, dùng **Upload**, sau đó **Monitor** ở 115200. Upload ghi bootloader, bảng phân vùng và app. V0.2 thêm phân vùng DNS ở vùng trống và giữ offset NVS/app của V0.1. Không chọn Erase Flash.
4. Dùng Serial Monitor trực tiếp để đọc SSID và khóa WPA2 cấp cho lần boot. Mở `http://192.168.4.1/` khi đang vào AP thiết lập. Sau khi cấu hình STA, dùng IP DHCP của Hub để mở **LIVE MODE**.

Tuỳ chọn dòng lệnh `FLASH_FIRMWARE.ps1 -Port COMx -Profile base` dùng đúng COM thực tế. Script kiểm tra artifact, hỏi trước khi đọc chip, xác minh ESP32-S3/Flash rồi hỏi lần nữa trước khi ghi. N16R8 còn yêu cầu xác nhận nhãn phần cứng. [Gói base](../artifacts/release/totet-0.2.0-base.zip) · [Gói N16R8](../artifacts/release/totet-0.2.0-n16r8.zip).

## Kiểm thử sau khi nạp

- Xác minh boot, STA/AP, LIVE MODE, IP, số liệu Flash/PSRAM, DNS listener và trạng thái upstream.
- Từ máy cùng subnet, dùng `Resolve-DnsName example.org -Server <IP-Hub> -DnsOnly` và lặp để kiểm tra cache. Thêm `-TcpOnly` để kiểm tra TCP trực tiếp. Dùng tên miền tương ứng với rule kiểm thử để xác nhận NXDOMAIN, whitelist và tạm dừng.
- Tạo một file rule dạng `*.ads.example.test`, nhập rồi thử tên miền con qua IP của Hub. Thử nhập file sai cú pháp và xác minh bản hợp lệ trước đó vẫn hoạt động. Khởi động lại để kiểm tra NVS.
- Xác minh độ trễ, bảng IP và bộ lọc Query Log. Kiểm tra logging off xóa dữ liệu nhận dạng. Khi thử mất upstream hoặc Wi‑Fi, truy vấn tên chưa cache, quan sát status và thử lại sau phục hồi.
- Kiểm tra failover khi DHCP đã cấp hai địa chỉ DNS. Kiểm tra fallback UDP→TCP với upstream kiểm soát được trả TC. Các lệnh trên chỉ định server cho từng truy vấn thử và giữ cài đặt DNS hệ thống hiện tại.


## Candidate V0.2.1 cho COM20

COM20 đã xác minh ESP32-S3 rev v0.2 với Flash 16 MB và PSRAM khai báo 8 MB. Chọn N16R8, kiểm tra COM còn đúng sau khi cắm, rồi mới bấm Upload khi người dùng phê duyệt. Xác thực SHA-256 trong ZIP. [V0.2.1 N16R8](../artifacts/release/totet-0.2.1-n16r8.zip) · [Đọc nhận diện board](../reports/HARDWARE_READINESS.md).

Giữ các partition và offset của V0.2.0. Để rollback, nạp đúng profile từ ZIP V0.2.0 bằng quy trình upload đã duyệt, giữ NVS cấu hình. V0.2.0 đọc danh sách TXT cũ; nó bỏ qua TCI1 và cấu hình upstream riêng của V0.2.1. V0.1.0 cũng được lưu, nhưng layout V0.1 chưa có phân vùng DNS. Không erase khi chỉ muốn chuyển phiên bản. Hai phiên bản rollback ghi đúng profile từ artifact cũ, không build lại từ source hiện tại.

Kiểm thử thụ động qua PlatformIO Python, sau khi Hub có IP đã xác minh:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" scripts/hardware_smoke.py --port COM20 --profile n16r8 --ip <IP-Hub> --name <domain-thu> --output reports/board-smoke.json
```

Đặt `--blocked-name` và `--whitelisted-name` bằng các domain trong policy đã cấu hình sẵn. Script yêu cầu mật khẩu qua prompt, chỉ lưu kết quả đã lọc. Sau khi smoke đạt và người dùng phê duyệt riêng, thêm `--soak-hours 24 --authorize-soak` hoặc dùng 48/72. Gate dừng khi thấy reset, dấu hiệu lỗi heap/stack, TCP/DNS bất thường hoặc vượt deadline. Pause/resume, upstream timeout và mất nguồn vẫn cần fixture được kiểm soát. Không dùng lệnh smoke làm phương án kiểm tra sau khi máy chủ khác đang chiếm COM20.