# V0.5 · Nghiệm thu trên board

## 13/12/2026 · Camera Bridge

Windows mở duy nhất DirectShow moniker của Jieli `4C4A:4A55` và chuyển tiếp MJPEG 352×288 nguyên gói. Bridge giữ frame mới nhất, kiểm IP MASTER và xác thực HMAC-SHA256 kèm thời gian và nonce. Ảnh truyền qua HTTP trên LAN. [Hướng dẫn vận hành](../docs/CAMERA_BRIDGE.md).

- **PASS_HOST** Lượt Windows tự nhận 6/6 ảnh ở 2 FPS và 15/15 ở 5 FPS. Kiểm chữ ký, SOF 352×288, kích thước 6.874–11.437 B. Trong 158 gói nguồn, 0 gói vượt 64 KiB. Bằng chứng `.local/bridge1-webcam.json`.
- **PASS_HARDWARE bridge1** Ghi app-only MASTER 2.510.688 B, xác minh MD5 app và các vùng được bảo vệ. MASTER lấy 40 frame, REST trả JPEG 11.463 B ở seq 3. USB Host OFF. Lượt khác, chip chạy Color Lab, Motion và QR mỗi chế độ ít nhất 3 lần. Thời gian xử lý riêng tại các frame #48, #52, #56 lần lượt 64.670, 2.224, 97.386 µs. Các mẫu đo thời gian chạy thuật toán, chưa kiểm độ chính xác. Bằng chứng trong `.local/v050-bridge1/`.
- **FAIL bridge1 · Face** Ở hai lượt, heap nội khi tạo model còn 35.071 và 38.915 B. Điều kiện dự phòng 98.304 B khiến tác vụ lấy ảnh ghi `lan_memory` rồi xóa lựa chọn AI. Ảnh mới về khiến trạng thái chuyển lại `stream`. Bằng chứng `trace.json` và `trace2.json`.
- **PASS_BUILD bridge2** 2.510.592 B trong slot 3.145.728 B tại 0x10000. SHA-256 ZIP `e00442d39ad0b72a06f170cbbaa9cdbbe10ac1a89cac9da023d5ccec934d4285`. Đã kiểm partition, web nhúng, 25 file model, digest rollback bridge1 và tham chiếu từ ESP-DL tới `__wrap__Znwj` trong bản liên kết cuối. Cấp phát C++ khi tạo model ưu tiên PSRAM trong tác vụ Vision. Tạm hoãn lấy frame khi tác vụ AI bận và heap dưới ngưỡng, giới hạn theo tuổi ảnh hai giây.
- **PASS_HOST bridge2** 45 test Python, Edge smoke và hai bài native về điều kiện probe USB cùng phạm vi cấp phát theo tác vụ. Lượt build đầu dùng cache phiên bản cũ bị trình đóng gói từ chối. Đã tạo lại cấu hình CMake và xác nhận phiên bản trong app.

### PASS_HARDWARE · bridge2 trên ESP32-S3 N16R8

Đã xác minh bản sao gốc 16 MiB và rollback bridge1. CH343 COM20, MASTER MAC 02:00:00:00:00:00, JEDEC 184020. Ghi app-only 2.510.592 B tại 0x10000 trong 30,9 giây. MD5 đọc lại ở phiên ROM độc lập khớp app và hai vùng Flash nằm ngoài các sector vừa ghi. SHA-256 app `4ee9fa8140d0c0aa1ad5376b50132596846f87b7f657a0a088f19aa7197256f3`. Bằng chứng cục bộ ở `.local/v050-bridge2/master-verified.json`.

Lượt 2 FPS, MASTER nhận 168 frame với `source=lan`, `host=0`. Endpoint preview trả ảnh JPEG 11.925 B ở frame 4. Mỗi model dưới đây đã xử lý ít nhất ba lượt. Bảng ghi một mẫu `run_us` ở lượt thứ ba, chưa gồm thời gian giải mã và hậu xử lý. Các model RAM được kiểm SHA-256, nạp qua API rồi dừng và giải phóng lần lượt. [Dữ liệu đo cục bộ](../.local/v050-bridge2/acceptance.json).

| Model | Nơi lưu trên S3 | Frame kết quả | Inference (ms) | Heap nội sau khởi tạo (B) |
|---|---|---:|---:|---:|
| Face | Flash | 12 | 392,447 | 134.843 |
| Person | PSRAM | 50 | 280,371 | 132.683 |
| Cat | PSRAM | 75 | 293,681 | 134.831 |
| Dog | PSRAM | 101 | 299,779 | 134.831 |
| Hand | PSRAM | 125 | 346,073 | 131.803 |
| Gesture | PSRAM | 155 | 158,380 | 140.527 |

- **PASS_HARDWARE** Color Lab, Motion, QR và Blob đều có ba lượt hoàn thành. Face trả một khung ở frame 12 với điểm 0,788. Trước khi ngắt Bridge, Face chạy lại ở frame 165, thời gian inference 348,882 ms, điểm 0,920, PSRAM trống 7.125.096 B. Sau khi ngắt, `lan_offline`, `bytes=0`, `result_seq=0`, `loaded=0`, PSRAM trống 7.878.040 B.
- **PASS_HARDWARE · Edge LIVE** Ở mục tiêu 2 FPS, canvas 352×288 cập nhật và Vision Studio hiển thị kết quả. MASTER báo 2,02 FPS ảnh và 0,63 FPS AI, 7 lượt Face, 0 lỗi LAN trước ngắt. Truy vấn trực tiếp UDP/TCP tới Hub trả hai địa chỉ ở cả hai thời điểm. Khi AI chạy đo 7,863/21,532 ms, khi Bridge dừng đo 12,403/39,715 ms. UART online ở cả hai mẫu, RTT 31 ms. [Mẫu Dashboard 2 FPS](../.local/v050-bridge2/dashboard2.json).
- **FAIL · lượt đầu ở 5 FPS** Ảnh đạt 4,98 FPS nhưng một lỗi `lan_offline` làm dừng AI. Preview kết quả trên Edge quá thời gian chờ. Sau khi đường truyền trở lại, người dùng cần bật lại AI. [Mẫu Dashboard 5 FPS](../.local/v050-bridge2/dashboard.json).
- **PASS_HARDWARE · thử lại 5 FPS sau chỉnh Bridge Windows** Gom header và JPEG vào cùng bộ đệm ghi, bật TCP_NODELAY. Edge hiển thị cả hai lớp ảnh, 104 frame gửi, 0 lỗi LAN trước khi chủ động ngắt. Mẫu cuối ghi 5,13 FPS đầu vào, 0,55 FPS AI và 11 lượt Face. Frame 398 có điểm 0,905. Khi AI chạy, UDP/TCP 9,222/34,338 ms, UART RTT 25 ms. Sau ngắt, UDP/TCP 13,177/30,014 ms, UART RTT 30 ms. Một lần chạy lại thành công chưa xác định nguyên nhân lỗi LAN ở lượt đầu. [Lượt sau chỉnh Bridge](../.local/v050-bridge2/dashboard5_buffered.json).
- **UNKNOWN** Độ chính xác với các đối tượng đã gắn nhãn, độ ổn định dài hạn, nghiệm thu trực quan LED và chơi game khi mất Bridge. Các số đo trên áp dụng cho những lượt ngắn. Trong 25 mục của danh mục, sáu model ESP-DL đã chạy trên thiết bị.

## 13/12/2026 · MASTER diag2 · đối chứng cổng native

| Kết quả | Quan sát thực tế |
|---|---|
| PASS_HARDWARE | REST probe trả HTTP 200. Khởi tạo host với PHY nội, tác vụ host, USB client và UVC đều trả ESP_OK. |
| FAIL_HARDWARE · lượt webcam | Khi người dùng xác nhận đã cắm webcam, cổng báo `port_no_attach`, chưa có descriptor. |
| INVALID · lượt chuột | Người dùng đính chính chưa cắm chuột, không có chuột USB có dây. Thu hồi kết luận ở commit `730d617` và loại `.local/v050-diag2/mouse-control.json` khỏi phép đối chứng. |
| UNKNOWN | Chưa đo được VBUS tại thiết bị khi có tải. Log chưa phân biệt được nguyên nhân nằm ở nguồn, vai trò cổng hay đường tín hiệu. |
| BLOCKED | Chưa có tốc độ bus, mode MJPEG hoặc frame trên MASTER để nghiệm thu camera và Face Detection. |

### Brownout trên MASTER

Hai lần GET `system/status` trên MASTER diag2 tại 192.0.2.101 trả `brownout` lúc 00:26:58 và 00:27:00 ngày 13/12/2026 (UTC+7). Uptime tương ứng 415 và 418 s. Lấy giờ laptop trừ uptime nguyên giây cho mốc boot xấp xỉ 00:20:02–03. Firmware lấy lý do từ `esp_reset_reason()`. Đây là bằng chứng bộ dò sụt áp của chip đã kích hoạt. Điện áp thấp nhất, thời gian sụt và vị trí sụt trên đường cấp nguồn chưa được đo. [Mẫu REST](../.local/v050-diag2/reset-observation-20261213-002700.json) · [Brownout trên ESP32-S3](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-guides/fatal-errors.html#brownout).

Lần boot diag2 trước đó báo `power_on` và từng chạy USB Host. Log USB của lần boot brownout ghi hai lần từ chối probe do ngưỡng dự phòng heap ở giây 81,410 và 92,946. Host và UVC sau đó khởi tạo thành công ở giây 125,682–125,683, rồi ghi `port_no_attach` ở giây 125,732. Khi đọc REST, `connected=0`, `usb_errors=0`, `seq=0`. Các sự kiện này đều sau reset. Log trên chip lưu trong RAM theo từng lần boot. Chưa có bản ghi đồng thời về thao tác cắm webcam, VBUS có tải hay nguồn của chip ngay trước 00:20:02. Quan hệ nhân quả giữa webcam và brownout là **UNKNOWN**.

### Đối chiếu USB Camera của Espressif và khả năng dùng Jieli

So với ví dụ ESP-IDF v5.5 cho ESP32-S3, TOTET dùng cùng chuỗi `usb_host_install`, xử lý sự kiện thư viện, `uvc_host_install`, mở rồi chạy stream. Cả hai cho IDF thiết lập PHY nội và dùng ngắt level 1. TOTET dùng `usb_host_uvc` 2.6.1, thêm USB client để đọc descriptor và theo dõi root port. Ví dụ mở theo cấu hình MJPEG đặt trước, mặc định 640×480 ở 15 FPS khi có PSRAM. TOTET đợi frame list và chỉ chấp nhận mode camera công bố. Khác biệt khi chọn mode chỉ có tác dụng sau enumeration. [Mã ví dụ v5.5](https://github.com/espressif/esp-idf/blob/v5.5/examples/peripherals/usb/host/uvc/main/main.c) · [Driver TOTET](../components/vision/vision.c).

**UNKNOWN · Full-Speed.** Webcam Jieli `4C4A:4A55` khai báo 400 mA. Windows đã đọc descriptor ở High-Speed với MJPEG nhỏ nhất 352×288 ở 25/30 FPS. V0.5 chỉ nhận MJPEG 160×120 hoặc 320×240 ở 1–15 FPS. Espressif nêu khả năng đọc khoảng 0,5 MB/s trên S3 và giới hạn gói 512 byte trong ví dụ. Nếu nhận được descriptor Full-Speed, cần đối chiếu endpoint, alternate setting và khoảng frame thực tế trước khi đánh giá 352×288. Khi đó còn phải kiểm kích thước JPEG đỉnh so với trần 64 KiB/frame, ba buffer PSRAM cho driver, ba URB 4 KiB và decoder. Một ảnh RGB888 352×288 cần 304.128 B, tăng 73.728 B so với buffer 320×240 hiện tại. Chưa có frame hoặc FPS đo được trên board. [Giới hạn ví dụ](https://github.com/espressif/esp-idf/blob/v5.5/examples/peripherals/usb/host/uvc/README.md) · [Descriptor Windows và tốc độ đã đo](../CHECKPOINT.md).

### Phương án DVP cho phiên bản sau

Driver `esp32-camera` của Espressif hỗ trợ ESP32-S3, OV2640 và OV5640. OV2640 đáng ưu tiên cho JPEG 320×240 đưa vào decoder và model hiện có. OV5640 phù hợp nếu cần ảnh tĩnh độ phân giải cao hơn. Khả năng lắp trên MASTER cụ thể còn **UNKNOWN**. DVP song song cần tám đường dữ liệu, PCLK, XCLK, VSYNC, HREF và hai đường SCCB. RESET/PWDN phụ thuộc module. Cần sơ đồ đúng revision để kiểm chân thực sự đưa ra ngoài, tránh xung đột với Flash/PSRAM, UART, native USB và chân strap, đồng thời xác minh nguồn và mức logic. DVP cũng cần ngân sách DMA/PSRAM khi AI và Wi-Fi cùng hoạt động. Đây là đánh giá khả thi, chưa triển khai backend hoặc phân chân. [Driver camera và kết nối mẫu của Espressif](https://github.com/espressif/esp32-camera).

## 12/12/2026 · SLAVE AP và MASTER qr1

**Đã nạp SLAVE AP và MASTER qr1.** Phiên này giữ Windows dùng DNS qua DHCP. Camera, USB Host và AI đều OFF. Bằng chứng cục bộ nằm trong `.local/v050-live/`. Không đưa thư mục đó, bản sao Flash, mật khẩu hoặc session vào Git.

## Nhật ký nghiệm thu sau sửa QR

- **PASS_HOST** Source sạch `8a394a4`. `RUN_TESTS.ps1 -Native -Browser` qua 41 test Python (1,211 s), 21 nhóm native và Edge. `python tests/vision_fixtures.py` kiểm sáu hợp đồng output và 26 JPEG. `scripts/test_vision_fixtures.sh` qua ASan/UBSan, gồm QR tại 160×120 và 320×240. Các kiểm thử host không chạy neural inference. Nhật ký bộ chung ở `regression.log`.
- **PASS_HARDWARE** Trước khi ghi từng board, đối chiếu USB và serial, chip, MAC, JEDEC, dung lượng, SHA-256 ZIP cùng manifest, backup Flash gốc và gói rollback. Kiểm tra app đang chạy khớp bản V0.4 tương ứng. So khớp bảng partition tại `0x8000` với baseline và kiểm tra MD5 bảng. Ghi duy nhất app tại `0x10000`. Đối chiếu MD5 Flash bằng phiên esptool riêng cho app và cả hai vùng ngoài sector ghi trước khi cho app chạy. Giữ nguyên bootloader, bảng partition, NVS và vùng rule tại thời điểm xác minh.

| Thứ tự | USB, MAC, JEDEC | Backup và slot | Dữ liệu ghi | Bằng chứng đọc lại và boot |
|---|---|---|---|---|
| 1. SLAVE COM10 | CP210x 10C4:EA60 · 02:00:00:00:00:00 · 164020 | 4 MiB · app0 | 856.768 B trong 25,3 s | `slave-verified.json` · `TOTET Smart Display 0.5.0-alpha.1 ready` |
| 2. MASTER COM20 | CH343 1A86:55D3 · 02:00:00:00:00:00 · 184020 | 16 MiB · factory | 2.409.536 B trong 29,6 s | `master-verified.json` · API `0.5.0-alpha.1-qr1-perf-none` |

Các file `*-preflight.json`, `*-write.log` và `*-boot-filtered.json` lưu thông tin kiểm tra theo board. So sánh vùng bảo vệ kết thúc trước khi app chạy. Không suy rộng thành cam kết NVS bất biến trong lúc sử dụng.

### Kiểm tra nhanh trên firmware mới

| Kết quả | Bằng chứng |
|---|---|
| PASS_HARDWARE · DNS | `before.json` và `after.json` cùng báo 6.005 domain, compact active và persistent. Truy vấn trực tiếp 192.0.2.109 cho example.com qua UDP và TCP đều có 2 bản ghi trả lời, rcode 0. a8.net trả NXDOMAIN qua cả hai. Đây là thử chức năng với 4 truy vấn. |
| PASS_HARDWARE · SLAVE | `com10.json` ghi keypad idle 0xf, raw và stable 255, giờ 19:23 ngày 12/12/2026, chuỗi module 3210. `io-smoke.json` ghi joystick 2846/2871 về 0/0 sau xác nhận hiệu chuẩn đã có cho lần boot này, SW tắt. DHT11 31,8 °C và 91% RH. Frame 32 byte thay đổi khi chọn nhiệt độ và độ ẩm. |
| PASS_HARDWARE · Game Center | Menu state 1, cả 9 kind 0–8 vào state 2 và nhận frame khác rỗng. Loop đi qua 2 → 3 → 2. Thoát về state 0. Điểm cao Trail 3 và Loop 36 được giữ. |
| PASS_HARDWARE · Automation | `automation.json` ghi quy tắc nhiệt độ tạm kích hoạt 1 lần, UART trả applied và frame thay đổi. Khôi phục trigger 0. Driver RGB unavailable, PWM 0/0/0. TCS3200 disabled. UART online và master_ntp cuối lượt, RTT mẫu 31 ms. |
| PASS_HARDWARE · Edge LIVE | `live-edge.json` kiểm Display, Peripherals, Games và 5 trang Vision trên board bằng profile riêng, 0 lỗi JS, 0 request ngoài Hub từ trang. GET status/frame chưa đăng nhập trả 401, POST control thiếu CSRF trả 403, frame/result khi OFF trả 503. |
| PASS_HARDWARE · PSRAM | Năm model RAM qua kiểm SHA-256 và đổi model trên S3. Hai lần unload đều về đúng mức đầu. [Số đo từng model](V050_AI_BENCHMARK.md). |
| UNKNOWN | Chưa kiểm vật lý 16 phím, hướng gạt và hình ảnh LED trong lượt này. COM10 báo AP RAM đang tắt. Không tự bật AP hoặc thay đổi mạng. Chưa đo tải kéo dài. |
| BLOCKED | Người dùng chưa thể rút cáp CH343. VBUS cổng native, dòng khả dụng và bảo vệ dòng ngược chưa xác minh. Chưa gửi probe. Không có descriptor, mode, frame thật, kết quả AI hay kiểm chứng độc lập bằng điện thoại. |

Không ghi nhận FAIL trong phần đã chạy. [Tiếp tục từ bước tháo cáp và kiểm điện](../docs/USB_CAMERA_GUIDE.md). Chưa có dữ liệu để kết luận webcam tương thích hoặc lỗi.

## Lịch sử trước khi được duyệt nạp

- **PASS_HARDWARE chỉ baseline**. Đối chiếu MAC 02:00:00:00:00:00 qua neighbor, session firmware, xác thực API trên 192.0.2.109. MASTER 0.4.0-alpha.2-time.1-perf-none, UART online và master_ntp. SLAVE theo bản đọc Flash trước đó là 0.4.0-alpha.2 AP RAM. Không mở cổng nạp trong phiên này.
- **PASS_HOST**. RUN_TESTS.ps1 -Native -Browser qua 41 test Python, 21 nhóm native gồm sanitizer và Edge. Kiểm chưa đăng nhập 401, thiếu CSRF 403 và camera simulator 501. Kiểm năm trang Vision, không tràn ngang ở kích thước thử 390×844 và 1440×900. Bằng chứng .local/vision-tests.log và .local/vision-captures. Không tính số lần lặp của harness thành test riêng.
- **PASS_HOST fixture**. tests/vision_fixtures.py kiểm shape và tên output của sáu model theo adapter, tạo 26 JPEG 160×120 và 320×240. scripts/test_vision_fixtures.sh kiểm RGBW, HSV, tracking sau khi rời ROI, mất vật và góc QR bằng C/quirc. OpenCV chỉ tạo và đọc lại JPEG thử trên host. Không chạy neural inference trên laptop. Dữ liệu thử trong .local/vision-fixtures. .local/vision-qr.log còn cảnh báo signedness và unused parameter của thư viện bên thứ ba, không có lỗi ASan/UBSan trong lần chạy cuối với halt_on_error.
- **FAIL đã sửa**. PyYAML có trong Python máy, thiếu trong venv IDF. CMake dùng Python máy cho bước sinh operator. PlatformIO không sinh file .espdl.S như target_add_binary_data yêu cầu, thay bằng face.S căn 16 byte. Sửa mã HTTP 503 cho IDF 5.5.0, selector test khi dùng chung vùng Studio và dòng kết thúc shell LF. UBSan phát hiện quirc 1.2.0~1 gọi memcpy với nguồn NULL khi resize đầu. qr_safe.c cấp nguồn hợp lệ. Lần sửa qr1 đã build lại, kiểm fixture riêng và xác minh artifact. Bộ chung lúc chuẩn bị candidate chạy trước thay đổi qr1. Kết quả chạy lại sau sửa ở đầu báo cáo.
- **PASS_BUILD**. MASTER profile n16r8-perf-none, espressif32 6.12.0 và ESP-IDF 5.5.0. SLAVE totet-display-esp32 AP. Đã xác minh SHA-256, header/digest ảnh ESP, slot, ba gzip web và nhúng Face 224 đủ 480.384 B cùng năm digest allowlist RAM. Hai bảng partition build khớp byte với gói MASTER time.1 đã kiểm trên board hoặc backup SLAVE 4 MiB. Không đọc lại Flash lần này. Bootloader build mới khác time.1 và đã được loại khỏi ZIP. [Số liệu](V050_AI_BENCHMARK.md).
- **UNKNOWN**. VBUS, dòng webcam và USB role trên mạch cụ thể, descriptor thật, MJPEG, ESP decoder, neural inference và độ chính xác, tracking thực, hot-plug, RAM cao nhất, watchdog, đồng tồn tại DNS/UART/game và hoạt động khi tắt máy tính. Đây là tình trạng lúc chuẩn bị candidate.
- **BLOCKED**. Cần duyệt phần cứng riêng. Không chạy huấn luyện, esp_ppq và onnxsim chưa có trong Python máy. Chưa hỗ trợ streaming multipart liên tục, policy nhiều rule AI, thao tác game liên tục, inference ImageNet/pose/mask/ReID/nhận diện danh tính hoặc OTA. Không thực hiện cập nhật thiết bị khi chưa được phép.

## Gói duyệt app-only 0x10000

| Board | ZIP và kích thước ứng dụng | SHA-256 ZIP |
|---|---|---|
| COM10 CP210x ESP32 | [SLAVE AP](../artifacts/release/totet-smart-display-0.5.0-alpha.1-esp32-ap-app-only.zip) · 856.768 B | `f04d1bdd0770438f409f3712d2a6e7839a45ce2de9e905a7e34d0a06412c6a14` |
| COM20 CH343 S3 N16R8 | [MASTER qr1](../artifacts/release/totet-0.5.0-alpha.1-qr1-n16r8-perf-none-app-only.zip) · 2.409.536 B | `3952494a6ab67db32b31af24b388c2a572949cbdf6c6874fb938071cde8b27af` |

- SHA-256 firmware.bin SLAVE `afd643b91a4e54512baf220fc729ac1e23b7e17425e3e0e583803305668a26ca`. MAC 02:00:00:00:00:00. Rollback alpha.2 AP RAM ZIP `213313a75dd2731cb46595f1d2786de98c9f8e798cde1c2fa7a5d5c2e4a6b2b8`.
- SHA-256 firmware.bin MASTER qr1 `ec0102d18805d9d86a5e53744f1bd5291ceafeaf6f9ac8b2be4bafaa33711d67`. Rollback MASTER time.1 ZIP `b3e53ba0cb7a2e22f1dd8364038b4abfcfc9387efb60a7d8b39dd66bc117333f`. SHA-256 partition MASTER `999b1a542d404c09548fc259ceea0202d4275b1be485573f8714716dc5d11707`.
- **Loại MASTER alpha.1 trước qr1** (ZIP 84129935…85951) do lỗi khởi tạo QR. Giữ bản cũ để đối chiếu. Không dùng phê duyệt cũ. Mỗi lượt phải đối chiếu thiết bị và Flash, sao lưu, kiểm độc lập app và vùng bảo vệ. Dừng nếu sai board, offset, partition, digest hoặc phiên bản. [Trình tự cắm USB](../docs/USB_CAMERA_GUIDE.md).

## Nhật ký chuẩn bị candidate

Ghi nhận nguồn ngoài 5 V theo người dùng, chưa biết cấp VBUS. Git d4a0527 tách phần thử RGB chưa hoàn tất ra stash, 00a86b7 lưu catalog, 2aa9be6 tắt ngoại vi đã tháo, c485f3c tích hợp Vision. Cài component dự án qua IDF Component Manager trong PlatformIO, không thêm toolchain. Năm thư mục component mới chiếm 88.813.861 B tính theo tổng độ dài file. Dữ liệu model, backup gốc và secrets chỉ lưu local.
