# Bluetooth và Wi-Fi offline

Trạng thái alpha.1 là **thiết kế**, chưa có endpoint Bluetooth và AP cho V0.4. SDK tích hợp của Arduino ESP32 đã bật `CONFIG_BT_CLASSIC_ENABLED`, `CONFIG_BT_SPP_ENABLED` và BLE trong profile `dio_qspi`. Lựa chọn ban đầu là SPP trên Android vì hỗ trợ dòng lệnh và client dễ triển khai. BLE GATT là phương án sau benchmark bộ nhớ và Wi-Fi coexistence. HC-06 giữ tùy chọn, chưa xác minh nối UART hay mức điện áp module cụ thể.

## Hợp đồng đề xuất

- Chỉ mở ghép nối trong cửa sổ ngắn do người vận hành kích hoạt local. Yêu cầu liên kết authenticated và encrypted theo SDK, sau đó mở phiên ứng dụng. Đóng phiên và xóa pending khi disconnect. Cần thao tác local để thu hồi quyền thiết bị đã ghép.
- Dùng request có phiên bản và ID, payload có giới hạn, dùng lại validator hiện có. Giới hạn lệnh đọc sensor/status, đổi text hoặc effect và các lệnh game đã cho phép. RGB và đồng bộ giờ sẽ có validation riêng trước khi mở quyền ghi. Không chuyển nguyên byte Bluetooth vào UART và không nhận code tùy ý.
- SPP/BLE dành cho client local, ví dụ Android. Trình duyệt truy cập qua AP WPA2 có mật khẩu `TOTET-LOCAL`, dùng subnet riêng đã xác minh. Địa chỉ dự kiến `192.168.4.1` khi subnet khả dụng. AP không thực hiện routing Internet mặc định. Bật cả Wi-Fi và Bluetooth chỉ sau khi kiểm tài nguyên và độ trễ trên board.

## Cổng kiểm trước phát hành

Kiểm pairing mới và tái kết nối, từ chối thiết bị chưa xác thực, timeout và rate limit. So với baseline keypad/UART/DNS khi chạy SPP, AP và cả hai. Xác nhận client Android thực. Tất cả nằm ở Phase 3, sau nghiệm thu nền tảng ngoại vi và game.
