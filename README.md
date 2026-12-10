# TOTET NETWORK HUB · V0.2.2-rc.4

Hub quản trị mạng nội bộ cho ESP32-S3 và simulator chạy trên Windows. Dashboard song ngữ dùng chung, cập nhật định kỳ, có chế độ sáng/tối và hoạt động với tài nguyên tĩnh cục bộ.

## Mở simulator trên Windows

```powershell
Set-Location D:\esplocal\TOTET_NETWORK_HUB
powershell -NoProfile -ExecutionPolicy Bypass -File .\START_SIMULATOR.ps1
```

Mở [dashboard tại localhost](http://127.0.0.1:8765/). Tạo mật khẩu quản trị lần đầu. Máy hiện có Python 3.12.4 và Flask 3.1.2. File trạng thái nằm trong `.local/simulator.json`. Tuỳ chọn `-Port` đổi cổng, `-State` dùng hồ sơ thử riêng. Nếu Flask thực sự thiếu trên máy khác, danh sách phụ thuộc ở `simulator/requirements.txt`.

Simulator có truy vấn DNS thử, allow/deny, cache TTL, nhật ký tùy chọn, danh sách LAN, mẫu Wi-Fi scan và kịch bản mất Wi-Fi hoặc upstream. Mục **Mô phỏng** phục hồi về bình thường hoặc đặt lại bộ đếm và nhật ký demo. **Khôi phục gốc** xóa cả cấu hình quản trị của hồ sơ đang chạy.

V0.2 có một resolver UDP/TCP trên Wi‑Fi STA cho LAN, DNS DHCP forward/failover, cache TTL/LRU, whitelist/blacklist và cập nhật blocklist atomic. Dashboard hiển thị số liệu thật khi kết nối board và luôn đánh dấu phiên simulator.

Board COM20 đang chạy V0.2.2-rc.4 N16R8 tại `192.0.2.109`, truy cập được trên laptop bằng IP hoặc `totet-hub.local`. Đã kiểm thử TCI1 6.005 rule và phục hồi policy gốc. Xem [Thiết lập DNS](docs/DNS_SETUP.md) và [bằng chứng LIVE](reports/LIVE_VALIDATION_2026-12-09.md) trước khi chọn Hub làm DNS hằng ngày.

## Firmware và kiểm thử

Mở thư mục hiện tại trong VS Code với PlatformIO. Profile mặc định `totet-s3-base` dành cho Flash ít nhất 4 MB. Profile `totet-s3-n16r8` dành cho cấu hình phần cứng đã được xác nhận. Hai profile đã build với PlatformIO và ESP-IDF 5.5.0. Xem [hướng dẫn build](docs/BUILD_GUIDE.md) và [hướng dẫn nạp](docs/FLASH_GUIDE.md).

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\RUN_TESTS.ps1 -Native -Browser
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\check_arduino_sdk.ps1
```

`-Native` dùng GCC đã cài trong WSL Ubuntu 24.04. `-Browser` dùng Node.js và Microsoft Edge có sẵn. Script Arduino SDK chỉ phân tích cú pháp C với header ESP32-S3.

- [Hướng dẫn tiếng Việt](docs/USER_GUIDE_VI.md)
- [Kiến trúc](docs/ARCHITECTURE.md) và [API v1](docs/API_REFERENCE.md)
- [Checkpoint](CHECKPOINT.md) và [báo cáo kiểm thử](reports/TEST_REPORT.md)
- [Ảnh desktop](artifacts/screenshots/dashboard-desktop.png) và [ảnh điện thoại](artifacts/screenshots/dashboard-mobile.png)


- [Backlog](BACKLOG.md) · [Hardware readiness](reports/HARDWARE_READINESS.md) · [V0.2.1 N16R8](artifacts/release/totet-0.2.1-n16r8.zip)
