# Build, kiểm và chuẩn bị nạp

Từ gốc dự án, dùng PlatformIO Core và package đã cài. Hai profile MASTER dùng ESP-IDF 5.5.0 qua `espressif32@6.12.0`. Build kiểm kê phụ thuộc đầu vào. [Hướng dẫn môi trường](BUILD_GUIDE.md).

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File BUILD_FIRMWARE.ps1 -Profile base
powershell -NoProfile -ExecutionPolicy Bypass -File BUILD_FIRMWARE.ps1 -Profile n16r8
powershell -NoProfile -ExecutionPolicy Bypass -File RUN_TESTS.ps1 -Native -Browser
powershell -NoProfile -ExecutionPolicy Bypass -File PACKAGE_RELEASE.ps1 -Profile n16r8
```

Tùy chọn Bypass áp dụng cho tiến trình gọi script. `PACKAGE_RELEASE.ps1` chạy verifier trước khi tạo ZIP với app, bootloader, bảng phân vùng, manifest và `SHA256SUMS.txt`. Phiên bản đến từ [VERSION](../VERSION). COM20 là MASTER N16R8. SLAVE có build offline `pio run -d slave -e totet-display-esp32`; target dự kiến ESP32-WROOM-32, xác minh đúng chip, cổng và backup firmware trước lần nạp riêng. [Smart Display](SMART_DISPLAY.md).

Mở PlatformIO Monitor 115200 cho đúng cổng. Để thu sự kiện thụ động đã lọc cho MASTER, dùng `scripts.hardware_boot_probe` và bỏ tùy chọn `--reset`. Giữ COM chỉ một công cụ mở tại một thời điểm.

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" -m scripts.hardware_boot_probe COM20 --seconds 12 --output .local/serial-passive.json
```

Chỉ sau khi duyệt thao tác nạp, kiểm gói và Flash layout rồi làm theo hướng dẫn riêng. PlatformIO **Upload** có thể ghi bootloader và partition cùng app, nên một phê duyệt app-only cần quy trình chỉ ghi app. [Flash Guide](FLASH_GUIDE.md) · [Rollback](ROLLBACK.md).
