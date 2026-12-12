# One-Click Camera trên Windows

Mở `artifacts/release/TOTET_CAMERA_BRIDGE.exe` trong cây dự án. Camera Studio mở trên laptop. Chương trình nằm trong System Tray và có thể mở lại từ biểu tượng TOTET.

1. Cắm webcam USB Jieli. Lần đầu, nhập mật khẩu Dashboard MASTER rồi chọn **Ghép nối**.
2. Chọn **Bật Camera**. Bridge tự tìm MASTER, kiểm MAC, chọn Jieli và cấp khóa phiên.
3. Chọn model. Các model cần PSRAM được lấy từ kho local và kiểm SHA-256. Chọn **Bật AI** để chạy trên S3.
4. Dùng **Dừng Camera** trên trang hoặc trong menu System Tray để dừng thu hình.

Trong **Cài đặt nâng cao**, có thể bật tự khởi động khi đăng nhập Windows, bật chạy lại AI sau gián đoạn, chỉnh tốc độ ảnh hoặc ghép nối lại. Sau khi từng chọn Bật Camera, Bridge lưu trạng thái bật để khôi phục khi ứng dụng chạy lại. Chọn **Dừng Camera** hoặc **Thoát** để lưu trạng thái tắt. Lần đầu mở ứng dụng, camera tắt.

Camera Studio One-Click chạy tại loopback trên laptop và dùng API của firmware `bridge2`. Nút **TOTET Network Hub** mở Dashboard chính. Phiên bản firmware này có một phiên quản trị cho mỗi MASTER. Đăng nhập trên Dashboard chính có thể thay phiên hiện tại của Bridge và ngược lại.

Gói EXE mang theo ứng dụng và giao diện. Máy này sử dụng Python 3.12, pywin32 và FFmpeg DirectShow đã cài. Giữ EXE trong cây dự án để Bridge tìm các model local đã tải. Có thể tái tạo EXE bằng lệnh sau.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/build_camera_bridge.ps1
```

Mật khẩu ghép nối được mã hóa bằng DPAPI theo tài khoản Windows và lưu trong `%LOCALAPPDATA%\TOTET\Camera Bridge`. Khóa MJPEG được tạo mới trong RAM cho mỗi phiên truyền. Giao tiếp với firmware hiện có dùng HTTP trên LAN tin cậy. Preview, màu, QR, motion và inference lấy kết quả từ MASTER. Bridge dùng DirectShow ở chế độ sao chép gói MJPEG. [DPAPI](https://learn.microsoft.com/windows/win32/api/dpapi/nf-dpapi-cryptprotectdata) · [Bridge V0.5](CAMERA_BRIDGE.md).
