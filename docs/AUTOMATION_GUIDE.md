# Automation Studio

Alpha.1 có các ngưỡng hiển thị trên trình duyệt và RGB điều khiển thủ công. Rule engine, Audio Studio và lưu rule còn ở Phase 3.

## Hợp đồng dự kiến

Mỗi rule dùng trigger, condition và action từ enum định trước. Kiểm kiểu/đơn vị/ngưỡng, hết hạn mẫu và trạng thái nguồn trước khi xét trigger. Nhiệt độ dùng °C nội bộ. Rule cảm biến cần mẫu mới và hysteresis để tránh dao động quanh ngưỡng. Khoảng cooldown dựa trên monotonic timer. Hành động dùng queue giới hạn và rate limit, cùng marker nguồn để tránh vòng lặp giữa rule. Ưu tiên dự kiến theo thứ tự dừng an toàn, điều khiển thủ công, cảnh báo, rồi hiệu ứng tự động.

Mỗi tác vụ ghi vào driver sở hữu thiết bị. RGB đi qua [rgb_light.c](../components/rgb_light/rgb_light.c). Display đi qua renderer SLAVE. Buzzer active và passive giữ OFF cho đến khi kiểm linh kiện/driver và có giới hạn thời gian kêu. Melody dùng note, duration và rest có mức tối đa; chế độ mute/quiet hours có quyền chặn phát âm thanh.

Sau khi có runtime, thêm ca kiểm `stale`, bật/tắt, cooldown, giờ qua nửa đêm và vòng lặp két quả. Thao tác thử dùng một output nhẹ riêng trước khi cài rule tự động lên thiết bị sử dụng hàng ngày.
