# Dùng TOTET Network Hub

Mở simulator theo README rồi tạo mật khẩu riêng. **SIMULATION MODE** đánh dấu dữ liệu mô phỏng. Firmware hiển thị **LIVE MODE** và chỉ lấy dữ liệu đo được.

1. Mở **Tổng quan** để xem kết nối, chỉ số DNS và tài nguyên. Chọn 12h/24h để xem lượng truy vấn cho phép và chặn. Nút **AdBlock bật/tắt** áp dụng ngay cho bộ lọc.
2. Vào **DNS AdBlock** để xem upstream, độ trễ, bộ nhớ cache và thống kê theo IP. Tạm dừng 5 phút, 15 phút hoặc 1 giờ. DNS vẫn forward trong lúc dừng lọc. Nút **Tiếp tục lọc** kết thúc sớm.
3. Trong **Quản lý Blocklist**, nhập file ASCII .txt một rule/dòng, thêm `*.` để áp dụng cho domain và tên miền con. Import hợp lệ thay danh sách cũ. Whitelist có ưu tiên cao hơn các danh sách chặn. Firmware mới có danh sách nhập rỗng; simulator có sẵn dữ liệu .test. Mức base hỗ trợ 256 dòng dữ liệu/8 KiB, còn N16R8 có PSRAM hỗ trợ 2.048 dòng/64 KiB.
4. Trong **Nhật ký DNS**, tìm domain và chọn IP/khoảng thời gian. Firmware giữ 32 kết quả gần nhất. Tắt logging ở **Cài đặt** để xóa dữ liệu IP, domain và nhật ký chi tiết trong RAM.
5. Mục **Mô phỏng** có lỗi upstream hoặc Wi‑Fi và nút phục hồi. Dùng domain chưa cache hoặc xóa cache khi muốn thấy lỗi upstream. Nút **Gửi truy vấn** chỉ có trong simulator.
6. Dùng **Wi-Fi Analyzer** để quét và chọn SSID. Chọn **Bảo mật → Đăng xuất** để đóng phiên. **Khôi phục gốc** yêu cầu xác nhận và xóa cấu hình, danh sách DNS của Hub.

Mỗi máy có thể thử DNS riêng qua địa chỉ IP của Hub theo [hướng dẫn nạp và kiểm thử](FLASH_GUIDE.md).

