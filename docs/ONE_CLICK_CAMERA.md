# One-Click Camera trên Dashboard TOTET

Mở `artifacts/release/TOTET_CAMERA_BRIDGE.exe` trong cây dự án. Bridge chạy dưới System Tray. Trên Dashboard của MASTER, mở **Camera Studio**.

1. Điền MAC Wi-Fi STA đã xác minh vào master_mac trong settings.json tại %LOCALAPPDATA%/TOTET/Camera Bridge. Dùng [mẫu cấu hình](../tools/bridge-settings.example.json) cho hồ sơ mới hoặc đặt biến TOTET_MASTER_MAC cho tiến trình Bridge. Với hồ sơ có sẵn, thêm trường vào tệp hiện có.
2. Cắm webcam USB Jieli. Biểu tượng TOTET trong System Tray có mục **Ghép nối MASTER** khi cần đổi mật khẩu.
3. Chọn **Bật Camera**. Bridge tự tìm MASTER, kiểm MAC, chọn Jieli và tạo khóa phiên truyền ảnh.
4. Chọn model ngay dưới nút bật camera. Bridge tự tải file tương ứng từ kho local vào PSRAM nếu cần. MASTER chạy AI khi có frame.
5. Chọn **Dừng Camera** để dừng thu hình. **Kết nối lại** bỏ phiên truyền cũ và thử ghép luồng mới.

Camera Studio hiển thị trạng thái Bridge, lỗi mở webcam, lỗi TCP 8765 và lỗi xác thực ảnh. Cài đặt nguồn thủ công và USB trực tiếp nằm trong **Cài đặt nâng cao**. Menu System Tray có tùy chọn tự khởi động khi đăng nhập Windows.

Firmware `bridge3` giữ riêng phiên Dashboard và quyền của Bridge. Bridge chỉ được báo trạng thái, điều khiển camera LAN và gửi model. MASTER giữ lựa chọn camera và model trong RAM. Đóng rồi mở trình duyệt hoặc khởi động lại Bridge có thể dùng lại trạng thái này trong cùng lần khởi động MASTER. Sau khi MASTER khởi động lại, chọn **Bật Camera** để bắt đầu phiên mới.

Gói EXE mang theo ứng dụng và giao diện. Máy này sử dụng Python 3.12, pywin32 và FFmpeg DirectShow đã cài. Giữ EXE trong cây dự án để Bridge tìm các model local đã tải. Có thể tái tạo EXE bằng lệnh sau.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/build_camera_bridge.ps1
```

Mật khẩu ghép nối được mã hóa bằng DPAPI theo tài khoản Windows và lưu trong `%LOCALAPPDATA%\TOTET\Camera Bridge`. Khóa MJPEG được tạo mới trong RAM cho mỗi phiên truyền. Giao tiếp với firmware hiện có dùng HTTP trên LAN tin cậy. Preview, màu, QR, motion và inference lấy kết quả từ MASTER. Bridge dùng DirectShow ở chế độ sao chép gói MJPEG. [DPAPI](https://learn.microsoft.com/windows/win32/api/dpapi/nf-dpapi-cryptprotectdata) · [Bridge V0.5](CAMERA_BRIDGE.md).
