# V0.5 · Nghiệm thu candidate · 12/12/2026

**Chưa nạp firmware.** Windows giữ Automatic DHCP. Không thao tác GPIO, nguồn, partition, NVS, Wi-Fi, DNS hoặc router. Người dùng xác nhận chưa kiểm điện VBUS của cổng OTG. HW-479 và TCS3200/GY-31 đã tháo. Không dùng buzzer.

## Kết quả

- **PASS_HARDWARE chỉ baseline**. Đối chiếu MAC 02:00:00:00:00:00 qua neighbor, session firmware, xác thực API trên 192.0.2.109. MASTER 0.4.0-alpha.2-time.1-perf-none, UART online và master_ntp. SLAVE theo bản đọc Flash trước đó là 0.4.0-alpha.2 AP RAM. Không mở cổng nạp trong phiên này.
- **PASS_HOST**. RUN_TESTS.ps1 -Native -Browser qua 41 test Python, 21 nhóm native gồm sanitizer và Edge. Kiểm chưa đăng nhập 401, thiếu CSRF 403 và camera simulator 501. Kiểm năm trang Vision, không tràn ngang ở kích thước thử 390×844 và 1440×900. Bằng chứng .local/vision-tests.log và .local/vision-captures. Không tính số lần lặp của harness thành test riêng.
- **PASS_HOST fixture**. tests/vision_fixtures.py kiểm shape và tên output của sáu model theo adapter, tạo 26 JPEG 160×120 và 320×240. scripts/test_vision_fixtures.sh kiểm RGBW, HSV, tracking sau khi rời ROI, mất vật và góc QR bằng C/quirc. OpenCV chỉ tạo và đọc lại JPEG thử trên host. Không chạy neural inference trên laptop. Dữ liệu thử trong .local/vision-fixtures. .local/vision-qr.log còn cảnh báo signedness và unused parameter của thư viện bên thứ ba, không có lỗi ASan/UBSan trong lần chạy cuối với halt_on_error.
- **FAIL đã sửa**. PyYAML có trong Python máy, thiếu trong venv IDF. CMake dùng Python máy cho bước sinh operator. PlatformIO không sinh file .espdl.S như target_add_binary_data yêu cầu, thay bằng face.S căn 16 byte. Sửa mã HTTP 503 cho IDF 5.5.0, selector test khi dùng chung vùng Studio và dòng kết thúc shell LF. UBSan phát hiện quirc 1.2.0~1 gọi memcpy với nguồn NULL khi resize đầu. qr_safe.c cấp nguồn hợp lệ. Lần sửa qr1 đã build lại, kiểm fixture riêng và xác minh artifact. Bộ regression chung ở trên chạy trước thay đổi qr1.
- **PASS_BUILD**. MASTER profile n16r8-perf-none, espressif32 6.12.0 và ESP-IDF 5.5.0. SLAVE totet-display-esp32 AP. Đã xác minh SHA-256, header/digest ảnh ESP, slot, ba gzip web và nhúng Face 224 đủ 480.384 B cùng năm digest allowlist RAM. Hai bảng partition build khớp byte với gói MASTER time.1 đã kiểm trên board hoặc backup SLAVE 4 MiB. Không đọc lại Flash lần này. Bootloader build mới khác time.1 và đã được loại khỏi ZIP. [Số liệu](V050_AI_BENCHMARK.md).
- **UNKNOWN**. VBUS, dòng webcam và USB role trên mạch cụ thể, descriptor thật, MJPEG, ESP decoder, neural inference và độ chính xác, tracking thực, hot-plug, RAM cao nhất, watchdog, đồng tồn tại DNS/UART/game và hoạt động khi tắt máy tính. Không có PASS_HARDWARE V0.5.
- **BLOCKED**. Cần duyệt phần cứng riêng. Không chạy huấn luyện, esp_ppq và onnxsim chưa có trong Python máy. Chưa hỗ trợ streaming multipart liên tục, policy nhiều rule AI, thao tác game liên tục, inference ImageNet/pose/mask/ReID/nhận diện danh tính hoặc OTA. Không thực hiện cập nhật thiết bị khi chưa được phép.

## Gói duyệt app-only 0x10000

| Board | ZIP và kích thước ứng dụng | SHA-256 ZIP |
|---|---|---|
| COM10 CP210x ESP32 | [SLAVE AP](../artifacts/release/totet-smart-display-0.5.0-alpha.1-esp32-ap-app-only.zip) · 856.768 B | `f04d1bdd0770438f409f3712d2a6e7839a45ce2de9e905a7e34d0a06412c6a14` |
| COM20 CH343 S3 N16R8 | [MASTER qr1](../artifacts/release/totet-0.5.0-alpha.1-qr1-n16r8-perf-none-app-only.zip) · 2.409.536 B | `3952494a6ab67db32b31af24b388c2a572949cbdf6c6874fb938071cde8b27af` |

- SHA-256 firmware.bin SLAVE `afd643b91a4e54512baf220fc729ac1e23b7e17425e3e0e583803305668a26ca`. MAC 02:00:00:00:00:00. Rollback alpha.2 AP RAM ZIP `213313a75dd2731cb46595f1d2786de98c9f8e798cde1c2fa7a5d5c2e4a6b2b8`.
- SHA-256 firmware.bin MASTER qr1 `ec0102d18805d9d86a5e53744f1bd5291ceafeaf6f9ac8b2be4bafaa33711d67`. Rollback MASTER time.1 ZIP `b3e53ba0cb7a2e22f1dd8364038b4abfcfc9387efb60a7d8b39dd66bc117333f`. SHA-256 partition MASTER `999b1a542d404c09548fc259ceea0202d4275b1be485573f8714716dc5d11707`.
- **Loại MASTER alpha.1 trước qr1** (ZIP 84129935…85951) do lỗi khởi tạo QR. Giữ bản cũ để đối chiếu. Không dùng phê duyệt cũ. Mỗi lượt phải đối chiếu thiết bị và Flash, sao lưu, kiểm độc lập app và vùng bảo vệ. Dừng nếu sai board, offset, partition, digest hoặc phiên bản. [Trình tự cắm USB](../docs/USB_CAMERA_GUIDE.md).

## Nhật ký phiên

Ghi nhận nguồn ngoài 5 V theo người dùng, chưa biết cấp VBUS. Git d4a0527 tách phần thử RGB chưa hoàn tất ra stash, 00a86b7 lưu catalog, 2aa9be6 tắt ngoại vi đã tháo, c485f3c tích hợp Vision. Cài component dự án qua IDF Component Manager trong PlatformIO, không thêm toolchain. Năm thư mục component mới chiếm 88.813.861 B tính theo tổng độ dài file. Dữ liệu model, backup gốc và secrets chỉ lưu local.
