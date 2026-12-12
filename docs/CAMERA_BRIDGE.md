# Camera Bridge · V0.5

Webcam Jieli → DirectShow trên Windows → JPEG qua Wi-Fi → Vision trên MASTER. Laptop cần chạy Bridge trong thời gian thu ảnh. Camera Studio, Color Lab, Dataset Studio, Model Manager và Automation dùng cùng pipeline Vision trên S3.

## Bật và dừng

1. Cắm webcam vào Windows. Trong thư mục dự án chạy `python tools/camera_bridge.py`. Ứng dụng tìm FFmpeg đã cài và chỉ liệt kê moniker USB chứa VID/PID `4C4A:4A55`. Nếu có nhiều thiết bị cùng mã, chọn đúng mục trong danh sách.
2. Nhập IPv4 hiện tại của MASTER và chọn **Tìm webcam** để điền IP laptop theo tuyến LAN. Chọn **Bật truyền**, sau đó **Chép khóa**. Bridge chỉ lắng nghe tại IP laptop đã chọn, TCP 8765, và chỉ nhận yêu cầu từ IP MASTER đã nhập.
3. Đăng nhập Dashboard MASTER. Trong **Camera Studio → Nguồn camera → Network Camera**, điền IP laptop, khóa phiên và chọn 2 FPS. Chọn **Kết nối MJPEG 352×288**. Xem ảnh và số frame tăng. Ở lượt đo 2 FPS ảnh, Face đạt khoảng 0,63 lượt/giây. Nếu khung hình tiếp tục chạy nhưng AI dừng sau gián đoạn mạng, chọn lại bộ xử lý rồi bấm **Áp dụng và chạy**. Có thể dùng **Dừng camera và AI** rồi chọn 3–5 FPS. Nguồn USB trực tiếp vẫn có lựa chọn riêng.
4. Trong **Vision Studio**, chọn toàn ảnh và **Khuôn mặt**, sau đó **Áp dụng và chạy**. Số lượt AI, thời gian xử lý và kết quả theo frame lấy từ MASTER. Muốn thử model RAM, chọn file trong kho đã tải qua **Model Manager**. Danh mục có 25 mục. Bản hiện tại có sáu adapter ESP-DL gồm Face nhúng và năm model nạp vào PSRAM.
5. Chọn **Dừng** trong Bridge để ngừng capture và đóng socket. MASTER xóa kết quả cũ khi phát hiện mất nguồn ảnh. Khi kết nối lại có ảnh mới, áp dụng lại AI. Mỗi lần **Bật truyền** tạo khóa mới, cần ghép lại. Bộ lọc nguồn trên firewall của Windows có thể chặn kết nối đến TCP 8765. Chẩn đoán trên đúng interface trước khi thay đổi bất kỳ quy tắc nào.

## Dữ liệu và giới hạn

FFmpeg mở luồng MJPG gốc 352×288 ở 25 FPS bằng moniker, sao chép gói với `-c:v copy`. Bridge giữ frame mới nhất trong RAM, loại frame quá 65.536 B hoặc cũ hơn một giây. MASTER chủ động lấy 2–5 FPS, kiểm HMAC, kích thước và header JPEG trước khi công bố frame. Khóa ghép nối 128 bit được tạo cho mỗi phiên, chỉ lưu trong RAM của ứng dụng. HTTP truyền ảnh không mã hóa. Chỉ dùng trên LAN tin cậy. Hai máy cần giờ hệ thống khớp trong 30 giây để xác thực.

MASTER dự trù bốn vùng JPEG 64 KiB trong PSRAM cho nhận, frame mới nhất, frame kết quả và tác vụ AI. RGB888 cho 352×288 dùng 304.128 B khi chạy engine, ngoài bộ nhớ của model, bộ giải mã và buffer preview. Mất Bridge được xử lý trong tác vụ camera riêng. Frame và kết quả cũ mất hiệu lực, automation bằng camera được tắt. Việc chọn nguồn LAN từ khi bật nguồn giữ USB Host ở trạng thái OFF. Nếu USB Host đã do người dùng bật trước đó, dừng stream USB trước khi chọn LAN.

[Camera Bridge Windows](../tools/camera_bridge.py) · [Client trên MASTER](../components/vision/lan_camera.c) · [Engine trên chip](../components/vision/engine.cpp) · [Kiểm thử](../reports/V050_TEST_REPORT.md)
