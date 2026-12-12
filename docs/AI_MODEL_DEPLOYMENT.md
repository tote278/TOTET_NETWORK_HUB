# Triển khai mô hình

MASTER giữ một bộ xử lý tại một thời điểm. Tất cả capture, decode, resize, HSV, suy luận, NMS và tracking màu chạy trên ESP32-S3. Tắt laptop sau khi kích hoạt không ngắt tác vụ nếu S3 vẫn có nguồn. Sau khi mất nguồn, camera và AI trở lại OFF. Mẫu trong PSRAM cần nạp lại. Face 224, chuyển động, màu, QR và blob nằm trong app.

Tại Kho model, dừng AI và chọn tệp .espdl đúng tên. Năm adapter RAM nhận từng phần 8 KiB có session và CSRF. MASTER khóa kích thước và SHA-256 theo components/vision/pinned.inc. Chỉ cho chạy sau khi toàn bộ dữ liệu khớp. Không mở endpoint tải code hoặc tệp hệ thống. Chọn Giải phóng sau khi tác vụ đã dừng. Dùng mạng LAN tin cậy vì máy chủ HTTP hiện chưa mã hóa.

Để thêm model, kiểm input và output bằng spec.fbs, license, giới hạn Flash/PSRAM. Cập nhật PROFILES trong scripts/model_zoo.py, ID trong engine.h, pinned.inc, danh sách esp_dl_strip_add trong CMakeLists, tiền xử lý, class và hậu xử lý trong engine.cpp. Cập nhật vCatalog, vNames và kiểm tra ID phía web. Xác minh bằng test_vision.py và package_vision.py. Chỉ duyệt trọng số đã review. Model tùy chỉnh không được tự động đưa vào allowlist. Ngân sách nhúng tăng thêm hiện đặt bảo thủ 730.000 B. Không đưa model thiếu bộ xử lý vào dropdown chạy.

## OTA

MASTER hiện dùng factory 0x10000–0x30FFFF và NVS dns_rules từ 0x310000, không có otadata hay ota_1. Gói app-only không chứa bootloader hoặc partition. Giữ nguyên hai vùng NVS. Rollback hiện tại cần kết nối CH343 và duyệt app-only riêng. [ESP-IDF OTA](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/system/ota.html) yêu cầu metadata. Giai đoạn sau có thể khảo sát di chuyển có backup sang otadata 8 KiB và hai slot căn 64 KiB, mỗi slot ít nhất 3 MiB, giữ địa chỉ dns_rules hoặc có migration riêng. Xác minh chữ ký, tự kiểm DNS/UART/HTTP/heap, chỉ đánh dấu hợp lệ sau kiểm tra và quay lại slot cũ khi boot lỗi. Chưa áp dụng bất kỳ thay đổi partition hay eFuse nào.
