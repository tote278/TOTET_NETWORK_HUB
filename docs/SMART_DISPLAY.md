# Smart Display V2

SLAVE V1 chưa tìm được sketch xác thực. Firmware Arduino ESP32 riêng trong `slave/` có MAX7219 FC16, keypad 4×4, UART, animation và Preferences NVS. MASTER COM20 chạy dev.2 và SLAVE COM10 chạy `0.3.0-dev.3-display.3`. Người dùng đã xác nhận phím, giờ, ngày và chữ trên LED ở bản `display.2`. [Pinout](PINOUT.md) · [Báo cáo hiển thị](../reports/V030_DISPLAY_RELIABILITY.md) · [Gói SLAVE ESP32](../artifacts/release/totet-smart-display-0.3.0-dev.3-display.3-esp32-app-only.zip).

## Mapping yêu cầu cho V2

| Phím | Hành động | Phím | Hành động |
| --- | --- | --- | --- |
| 1 | Giờ | 2 | Ngày |
| 3 | Chữ chạy | 4 | Sóng sin |
| 5 | Mưa | 6 | Equalizer mô phỏng |
| 7 | Rắn | 8 | Sao |
| 9 | Tim | A | Auto |
| B | Tăng sáng | C | Giảm sáng |
| D | Tốc độ | `*` | IP |
| 0 | Bấm giờ | `#` | Hiển thị bật/tắt |

Candidate hiển thị dùng `esp_timer` cho animation và đồng hồ, keypad có debounce riêng. MASTER gửi epoch UTC theo giây. SLAVE cộng UTC+7 lúc dựng hình, giữ đồng hồ khi UART mất và hiển thị `NO SYNC` trước bản tin giờ hợp lệ đầu tiên. Chế độ `1` hiển thị HH:MM, `2` cuộn DD/MM/YYYY và `3` cuộn chữ tùy chỉnh. Equalizer mô phỏng được ghi nhãn.

## Source và sử dụng Studio

- SLAVE `display.3` dựng chữ 5×8, số 6×8 và đồng hồ dùng đủ bề ngang 32 cột. Phím `2` và `3` cuộn nối vòng. Mã font và cách sửa glyph nằm trong phần [tự chỉnh font LED](HUONG_DAN_TU_CHINH_SUA.md#tự-chỉnh-font-led-8-hàng). Studio trên MASTER vẫn dùng font preview cũ. [Xem trước framebuffer](../artifacts/release/totet-smart-display-0.3.0-dev.3-display.3-preview.html)
- `slave/src/display_model.cpp` định nghĩa font 3×5, quy ước framebuffer bit thấp ở hàng trên, ánh xạ FC‑16, UTC+7, cuộn chữ và timeline. `slave/src/screen.cpp` gửi từng hàng có thay đổi qua SPI 1 MHz, dùng GPIO hiện tại. Chế độ hiển thị được dựng ở `render()` trong `slave/src/main.cpp`. Font tùy chỉnh ASCII áp dụng cho chữ chạy. Playlist giữ giới hạn ba frame 32×8, thời lượng 100–10.000 ms mỗi frame.
- Keypad debounce 35 ms, long press 650 ms, bỏ tổ hợp chưa xác định, S1–S16 có thể gán mode khác hoặc trở về mapping V1. `display_key()` chứa default. Mapping, preset, pixel và playlist lưu cục bộ sau khi thay đổi ổn định.
- Khi Studio thấy state thật, chọn mode, tốc độ, sáng, chữ hoặc power. Pixel editor có thể lưu một ảnh, hoặc chụp tối đa ba frame và **Lưu playlist** rồi chọn mode **Playlist**. Xuất/nhập preset JSON gộp mode, sáng, tốc độ, power, chữ, pixel và 16 mapping. Playlist lưu riêng. REST 202 nghĩa là đã xếp hàng. Chờ trạng thái `applied` từ ACK để xác nhận lệnh.
- Sau khi nạp bản SLAVE mới, có thể chẩn đoán trên COM10 115200 trong khi MASTER vẫn chạy dev.2. Các lệnh `display`, `diag` và `orient` được mô tả trong [hướng dẫn](HUONG_DAN_TU_CHINH_SUA.md). LED Diagnostic và lưu nâng cao từ dashboard cần candidate MASTER tương ứng. Font và timeline đang lưu trên SLAVE, phần editor giữ bản nháp trong phiên trình duyệt và chưa đọc lại font/playlist đã lưu khi tải lại trang. [Kết quả và trạng thái phần cứng](../reports/V030_DISPLAY_RELIABILITY.md).

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d slave -e totet-display-esp32
```

Chuyển firmware SLAVE qua USB sau khi xác thực board/sketch và có phê duyệt. OTA Wi-Fi cần ảnh đúng profile, xác minh checksum/tính tương thích, bảo vệ cập nhật và rollback theo layout của SLAVE. Ba dây UART ứng dụng không vào ROM bootloader. [Espressif ESP Serial Flasher](https://github.com/espressif/esp-serial-flasher).
