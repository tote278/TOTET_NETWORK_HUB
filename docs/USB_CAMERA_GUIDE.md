# USB Camera · ESP32-S3 N16R8

## Điều kiện điện trước khi cắm

**Chưa xác minh VBUS.** Số đo 5 V ở jack ngoài chỉ mô tả điểm đã đo. Cần mã board, revision, sơ đồ cổng native và mạch mở rộng. Đối chiếu D−/D+ với GPIO19/20, vai trò host của đầu chuyển, khả năng cấp VBUS, bảo vệ dòng ngược và dòng khởi động/làm việc của webcam với tài liệu của nhà sản xuất. Nếu chưa rõ có đường cấp VBUS đúng chuẩn, giữ webcam rời. Không nối tắt nguồn, đổi strap hoặc thử điều khiển GPIO nguồn. Trường declared_ma trong REST lấy từ descriptor khi đã enumerate, chỉ là dòng khai báo. [USB Host ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/peripherals/usb_host.html) và [ví dụ board OTG có mạch chọn nguồn riêng](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-usb-otg/user_guide.html) giúp phân biệt vai trò host với đường cấp nguồn của từng board. Sơ đồ board ví dụ không áp trực tiếp lên TOTET.

## Trình tự sau khi duyệt

1. Giữ Windows Automatic DHCP. Rút webcam. Xác minh USB, MAC, JEDEC, bảng phân vùng, SHA-256 app cũ, bản sao lưu và hai vùng ngoài sector cần ghi. Chỉ dùng gói app-only đúng board ở 0x10000 khi có duyệt. [Bảng hash](../reports/V050_TEST_REPORT.md).
2. Đọc digest độc lập trên board. Xác minh vùng bảo vệ trước khởi động app. Kiểm phiên bản, UART và Dashboard. Khi nguồn riêng ổn định, tháo cáp CH343. Cắm webcam native sau khi qua điều kiện điện. Không cần hai dây USB đồng thời.
3. Đăng nhập trên LAN, mở Camera Studio. Xác nhận kiểm tra điện rồi chọn Khởi tạo USB. Đọc VID/PID, tên, bcdUVC, tốc độ, mA khai báo, các chế độ và khoảng frame. Chọn MJPEG tốc độ thấp nhất. Chỉ chấp nhận 160×120 hoặc 320×240 từ 1 đến khoảng 15 FPS. Chưa hỗ trợ thiết bị chỉ xuất YUY2, camera chỉ có độ phân giải lớn hoặc yêu cầu High-Speed.
4. Bật camera, xem seq tăng, kích thước, FPS, bộ đếm lỗi và ảnh thật. Dừng camera để ngắt stream và AI. Sau lần khởi tạo, host còn lắng nghe hot-plug. Khởi động lại đưa camera về OFF.
5. Thử rút camera khi chạy, kiểm trạng thái offline, UART, dịch vụ DNS trực tiếp và cắm lại cùng camera. Cùng mode được yêu cầu sẽ thử lại. Sau ba lỗi liên tiếp cần khởi chạy lại. Kiểm độ trễ, lỗi và watermark theo [báo cáo](../reports/V050_AI_BENCHMARK.md).

Driver [usb_host_uvc 2.6.1](https://components.espressif.com/components/espressif/usb_host_uvc/versions/2.6.1) dùng host trong ESP-IDF 5.5.0. Chọn API này vì có callback sự kiện và frame list. [usb_stream](https://components.espressif.com/components/espressif/usb_stream) và [esp-iot-solution](https://github.com/espressif/esp-iot-solution) là nguồn đối chiếu. USB Serial/JTAG console phụ tắt trong profile Vision. Giữ UART console và UART ứng dụng riêng.
