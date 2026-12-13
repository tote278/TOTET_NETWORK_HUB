# TOTET NETWORK HUB · Checkpoint

## Bàn giao GitHub

Kho chính thức ở [tote278/TOTET_NETWORK_HUB](https://github.com/tote278/TOTET_NETWORK_HUB), chế độ Private. Lịch sử xuất bản giữ trình tự commit main đã làm sạch. IP thực nghiệm trong báo cáo lịch sử dùng địa chỉ tài liệu. Các artifact đã đối chiếu SHA-256 được tập hợp tại [Releases](https://github.com/tote278/TOTET_NETWORK_HUB/releases).

## 13/12/2026 · Camera Studio trên Dashboard MASTER

MASTER đã nạp app-only `0.5.0-alpha.1-bridge3-perf-none` vào CH343 COM20, tại 0x10000. ZIP SHA-256 `1a7971cf4286abc3b0bf2891a469ed65e2958c199e7cd89353d022d1acb0b9c5`. Xác minh MD5 app và vùng Flash ngoài sector ghi bằng phiên ROM độc lập. Rollback bridge2 khớp hash. Bằng chứng cục bộ trong `.local/v050-bridge3/`.

Đã tái hiện hai lỗi. Trên bridge2, API Vision của phiên thứ nhất đổi từ HTTP 200 sang 401 sau lần đăng nhập thứ hai. Bridge chạy dưới `pythonw.exe` có FFmpeg và TCP 8765 lắng nghe, nhưng Windows Firewall hồ sơ Public chặn kết nối vào chương trình đó. Đối chiếu mDNS, MAC và DPAPI đều đúng. Bridge3 dùng phiên riêng giới hạn ở camera LAN và model. Gói Windows khởi chạy `python.exe` ẩn, trình thực thi đã được phép trong hồ sơ Public của máy. SHA-256 EXE `92597d0a1d94b6b64da4a6bf0a842fbb9b070bcd0d7f8b7c7dc8a30797ecad86`. **PASS_HARDWARE** Cốc Cốc trên máy này, hồ sơ kiểm thử riêng. Đã xác nhận phiên Dashboard tiếp tục trả HTTP 200 sau khi EXE xác thực. Đủ 10/10 lượt bật/tắt, mỗi lượt hiện ảnh JPEG 352×288 mới, frame 33 đến 76. Chọn Cat tự nạp model PSRAM từ kho local. Mẫu inference frame 103 là 308,727 ms. **Kết nối lại** nhận frame mới và chạy lại Cat. Đóng rồi mở lại Cốc Cốc cùng hồ sơ, phiên còn đăng nhập, preview xuất hiện và bộ đếm Cat tăng. Cuối lượt đã dừng camera. Kiểm DNS trực tiếp trên Hub, UDP và TCP đều trả hai địa chỉ với RCODE 0. Bằng chứng `.local/v050-bridge3/live-ui.json`, `reopen.json` và `.local/one-click/bridge2-session-reproduction.json`.

**PASS_HOST** 50 test Python. Kiểm Cốc Cốc simulator và cú pháp JavaScript. **UNKNOWN** Tự khởi động sau khi Windows đăng nhập và chuyển mạng vật lý vẫn cần nghiệm thu riêng. Dashboard duy trì lần bật trong RAM của MASTER, nên sau khi MASTER khởi động lại người dùng bật camera từ Dashboard. [Hướng dẫn sử dụng](docs/ONE_CLICK_CAMERA.md).

## 13/12/2026 · One-Click Camera

Đã đóng gói `TOTET_CAMERA_BRIDGE.exe` và mở Camera Studio trên Windows. SHA-256 `60894836dd33d6e4c372af6575b0da5cd742e6dd3e14c0ecec7bc5769989195c`. Ghép nối Windows bằng DPAPI, tự tìm MASTER qua mDNS và kiểm MAC bằng ARP. Camera Studio tại loopback dùng API firmware bridge2 để điều khiển camera và AI. Camera đã dừng sau nghiệm thu.

- **PASS_HARDWARE** Edge bấm Bật Camera, hiện ảnh Jieli MJPEG 352×288 ở 2,02 FPS. Chọn Cat tự nạp từ kho local vào PSRAM. Bấm Bật AI trả frame 423, inference 340,388 ms. Dừng FFmpeg có phục hồi camera, thay khóa phiên và bật lại AI theo tùy chọn. Khởi động lại tiến trình Bridge bằng cùng hồ sơ DPAPI cho kết quả tương tự. Lượt cuối xác nhận camera đã dừng.
- **PASS_HOST** 48 kiểm thử Python. EXE mở tiến trình System Tray. Hồ sơ mặc định tắt thu hình. Kiểm từ chối cung cấp trạng thái khi thiếu token và từ chối lệnh có Origin sai. Bằng chứng `.local/one-click/validation.json`.
- **UNKNOWN** Chưa thử ép DHCP đổi địa chỉ, ngắt Wi-Fi, rút dây webcam hoặc khởi động lại Windows và MASTER trong lượt One-Click. Tự khởi động cùng Windows là tùy chọn để người dùng bật.

[Hướng dẫn One-Click Camera](docs/ONE_CLICK_CAMERA.md).

## 13/12/2026 · Network Camera Bridge

MASTER 192.0.2.101 đang chạy `0.5.0-alpha.1-bridge2-perf-none`. Đã dùng cả hai phê duyệt app-only bridge1 và bridge2. Đã kiểm app và vùng bảo vệ trên MASTER, rollback bridge1. Ở 2 FPS với Jieli 4C4A:4A55, ESP32-S3 nhận JPEG 352×288 qua LAN, USB Host OFF. Đã chạy Face, Person, Cat, Dog, Hand, Gesture, Color Lab, Motion, QR và Blob. Edge LIVE đã hiện preview và kết quả. Dừng Bridge đưa AI về offline, DNS UDP/TCP và UART vẫn phản hồi. Lượt đầu ở 5 FPS có một lỗi LAN và AI dừng. Sau khi gom dữ liệu HTTP phía Windows, lượt thử lại 5 FPS qua được 104 frame và 11 lượt Face, 0 lỗi LAN trước khi chủ động ngắt. Ưu tiên 2 FPS. Bằng chứng ở `.local/v050-bridge2/`. [Báo cáo nghiệm thu](reports/V050_TEST_REPORT.md) · [Bridge Windows](docs/CAMERA_BRIDGE.md).

## 13/12/2026 · diag2 nạp thành công, đang chờ tín hiệu attach của webcam

MASTER LIVE ở 192.0.2.101, MAC 02:00:00:00:00:00, version 0.5.0-alpha.1-diag2-perf-none. Phê duyệt diag2 đã dùng. CH343 1A86:55D3, serial REPLACE_USB_SERIAL tự dò ra COM20. Đã nạp app-only 2.412.832 B tại 0x10000, JEDEC 184020. MD5 app và các vùng trước/sau sector ghi đều khớp khi đọc lại trước boot. SHA-256 app 203edf581c254640e607cfeacb9f3ff8fc6f8798c0cdb3f98d06eb0281afb4ed. Rollback qr1 còn nguyên.

- **PASS_HARDWARE** Probe đã xác nhận điều kiện điện trả HTTP 200. Khởi tạo internal PHY, tác vụ host, USB client và driver UVC đều ESP_OK. Upstream tự chuyển online qua 192.0.2.1, 25 ms, nguồn mẫu probe, tổng truy vấn client 0.
- **FAIL_HARDWARE nhận webcam trong lượt thử.** Người dùng xác nhận webcam và adapter đã cắm native. Nhật ký root port ghi port_no_attach, connected=0, vid=pid=0, modes rỗng, seq=0 qua các lần đọc. Đây là bit prtconnsts lấy mẫu từ phần cứng mỗi khoảng 50 ms. COM20 thụ động 115200 trong 22 s trả 0 byte. Nguyên nhân điện hoặc đường dữ liệu còn UNKNOWN. Cuối lượt heap nội 136.947 B, DMA rảnh 128.283 B, khối DMA lớn nhất 57.344 B, PSRAM 8.137.860 B. Chưa đo VBUS tại webcam khi có tải.
- **INVALID · chuột đối chứng.** Người dùng xác nhận chưa cắm chuột và không có chuột USB có dây. Thu hồi kết luận ở commit `730d617`. Loại `.local/v050-diag2/mouse-control.json` khỏi bằng chứng nghiệm thu thiết bị. Bằng chứng riêng của lượt webcam là `live-usb.json` và `attach-followup.json` trong cùng thư mục.
- **Đã xác minh brownout qua LAN.** Hai mẫu lúc 00:26:58 và 00:27:00 ngày 13/12 (UTC+7) cho uptime 415 và 418 s, cùng reset reason `brownout`. Ước tính boot khoảng 00:20:02–03. USB Host khởi tạo thành công ở giây 125,682 của lượt boot mới và chưa báo attach. Chưa có thời điểm cắm webcam hoặc số đo điện trùng lúc reset. [Chi tiết và đối chiếu ví dụ Espressif](reports/V050_TEST_REPORT.md).
- **UNKNOWN** Nguyên nhân cổng không báo attach. Chưa có số đo VBUS phía thiết bị khi có tải. Bước tiếp theo là đối chiếu mã PCB hoặc ảnh hai mặt của board và mạch mở rộng với sơ đồ đúng phiên bản để xác định cách cấp VBUS và đấu cổng native ở vai trò host.
- **BLOCKED** Descriptor Full-Speed, MJPEG 352×288, frame thật và Face Detection chờ cổng nhận thiết bị.

## 13/12/2026 · cổng native được Windows nhận ở COM25

Windows PnP nhận USB Serial Device COM25 với 303A:1001 MI_00, driver usbser, thiết bị cha có serial 02:00:00:00:00:00 và interface MI_02 USB JTAG/serial debug unit. MAC khớp MASTER tại 192.0.2.101. CH343 1A86:55D3 serial REPLACE_USB_SERIAL báo Present=False. Khi đọc REST cùng lượt, qr1 báo host=0, state=off, không có descriptor. Chờ đường laptop → CH343 và đường native OTG → webcam để kiểm attach và Full-Speed. Thủ tục nạp cục bộ .local/v050-diag2/flash.py đã chọn CH343 theo VID/PID và serial động, tiếp tục kiểm MAC/chip/Flash và partition trước ghi. Kiểm offline PASS. Quyền nạp app-only diag2 vẫn áp dụng khi đúng CH343 xuất hiện.

## MASTER diag2 · probe thực tế và điều kiện nạp

MASTER qr1 tại **192.0.2.101**, xác nhận mDNS, REST và MAC 02:00:00:00:00:00. IP cũ .109 đang thuộc MAC khác. Người dùng xác nhận đã kiểm tra điều kiện điện và cho phép probe với native OTG và CH343. Điện áp/dòng cụ thể chưa được ghi nhận qua phần mềm.

- PASS_HARDWARE trên qr1. Probe với vbus_checked=false trả 409 và vision_rejected. Probe thật trả 200 và ok=true. Từ uptime 144 tới 260 s, host chuyển 0 → 1, state waiting_usb, chưa có descriptor hoặc modes. Heap nội trước/sau 156.883/135.167 B, khối lớn nhất 77.824/61.440 B. qr1 không xuất DMA. Vị trí lỗi chi tiết trước khi nhận descriptor cần nhật ký diag2. NTP đồng bộ giây 28, Wi-Fi GOT_IP giây 4. DNS trực tiếp UDP thành công, upstream 192.0.2.1, mẫu cuối 15 ms. Nguồn thực sự cấp board và nguyên nhân các lần rớt trước vẫn UNKNOWN.
- COM20 lưu trong PnP với serial REPLACE_USB_SERIAL nhưng Present=False, CM_PROB_PHANTOM. Chưa có mẫu serial từ board. Không dùng COM10 thay thế. Bằng chứng trong .local/v050-live/diag2-{live,probe,settled,serial-dns}.json.
- PASS_HOST và PASS_BUILD. Gộp diag1 cùng mã lỗi riêng cho probe/start và bảng mode cấp phát PSRAM. Ngưỡng heap giữ 153.304 B. RAM tĩnh 60.692 B. App 2.412.832 B. Đã kiểm nhánh từ chối, hai biên bộ nhớ, lỗi cấp phát, idempotence và render Dashboard bằng fixture. ZIP [MASTER diag2 app-only](artifacts/release/totet-0.5.0-alpha.1-diag2-n16r8-perf-none-app-only.zip) SHA-256 `90c852e1c0525cd12fcf3e4e01619a435a5a7a22b8965dca89e597f6fe4aa68e`.
- Đã duyệt nạp đúng MASTER khi Windows nhận CH343, app-only 0x10000, rollback qr1. Kiểm offline backup, partition và hash đã PASS. Kiểm chip, Flash đang chạy và vùng bảo vệ khi cổng xuất hiện. Camera và Face Detection chờ frame MJPEG hợp lệ.

## MASTER diag1 · chẩn đoán USB và khởi động độc lập

**Đang chạy qr1.** Hai mẫu REST trên cùng lần boot tại 192.0.2.109 cho uptime 38 và 389 s, reset reason power_on. Nhật ký ứng dụng ghi association ở giây 2, GOT_IP và SNTP ở giây 3, clock_synchronized ở giây 5. Wi-Fi chuyển từ handoff sang online, RSSI −63 / −65 dBm. Windows vẫn liệt kê COM20 lúc kiểm tra. Chưa bắt được lần rút cáp gây mất liên lạc, chưa quy nguyên nhân cho nguồn hay brownout.

- DNS listener mở với total 0, unknown và latency null trước lần forward. Cuối lượt upstream online 192.0.2.1, 11 ms. Router trả A example.com nhưng timeout với NS của root. Candidate kiểm A example.com bằng worker hiện có khi nhận tuyến DHCP hoặc upstream mất trạng thái online. Thử lại sau 30 s khi cần, có kiểm generation, phản xạ DNS, fallback và timeout. Probe dùng upstream cấu hình của Hub, tách khỏi Query Log, cache và bộ đếm client.
- USB thực tế ở cả hai mẫu là OFF, host 0. Heap nội của Vision 151.227 rồi 156.815 B, ngưỡng probe 153.304 B. Khối lớn nhất 77.824 B, PSRAM 8.140.336 B. DMA và tín hiệu attach của lần báo lỗi trước còn UNKNOWN. PHY nội OTG do IDF cấp khi host_install thành công, GPIO19 D− / GPIO20 D+, console UART0 và secondary NONE. UART SLAVE dùng 17/18. CH343 phục vụ UART. VBUS, vai trò đầu nối và dòng cấp của mạch cần xác minh bằng phần cứng.
- Candidate đăng ký cả observer và UVC trước khi xử lý sự kiện enumeration. Camera Studio lưu 16 sự kiện gần nhất trong RAM theo uptime, mã lỗi và giá trị, gồm memory gate, host/PHY, client, UVC, attach/enable của root port, mở thiết bị, descriptor, số mode và lỗi mở stream. Cờ attach được lấy mẫu khoảng 50 ms khi host chạy. Log chỉ ra giai đoạn quan sát được, VBUS vẫn cần đo tại cổng.
- **PASS_HOST** Kiểm lịch probe và query A, DNS transport/failover, Wi-Fi recovery và SNTP trong native tests. Kiểm logic Dashboard với ba input gồm cổng trống, mode MJPEG ngoài giới hạn và mode tương thích. **PASS_BUILD** MASTER 2.411.696 B, app-only tại 0x10000, slot 3 MiB, partition và rollback đã đối chiếu. **UNKNOWN** Kết quả candidate trên board, lý do mất mạng lúc tháo cáp, camera Full-Speed và ảnh. **BLOCKED** Nạp candidate chờ phê duyệt riêng, webcam chờ xác minh VBUS.
- [Gói MASTER diag1](artifacts/release/totet-0.5.0-alpha.1-diag1-n16r8-perf-none-app-only.zip) có SHA-256 `e988ee1a7a2ac73fbb5c057eb0a0d11637e4046d4a68b09937569da47e3b3515`. SHA-256 app `9e5d34e5444862664b2debd4c02556ad2e04f3dd6a9780674c4f8282760c6b22`. Rollback qr1. Bằng chứng cục bộ trong `.local/v050-live/external-diag.json`, `external-diag-end.json`, `build-diag.log`.


**Webcam trên Windows (12/12/2026).** USB Camera Jieli Technology `4C4A:4A55`, usbvideo, USB 2.00, UVC 1.00. Qua đầu chuyển của người dùng, hub Windows xác nhận kết nối High-Speed, configuration 1, 4 interface, bus-powered, bMaxPower 200 tương ứng 400 mA. Config descriptor 652 B ở `.local/v050-live/usb4c4a-2.bin`. Endpoint video IN 0x84 isochronous, alt 1, wMaxPacketSize 0x13ff, bInterval 1.

| VideoStreaming đã đọc trên laptop | Kích thước | FPS công bố |
|---|---|---|
| MJPEG | 1920×1080, 1280×720, 640×480, 640×360, 352×288 | 30 và 25 ở mỗi kích thước |
| YUY2 | 640×480, 640×360, 352×288, 320×240 | 30 ở mỗi kích thước |

**Không có mode High-Speed khớp qr1.** Firmware yêu cầu Full-Speed, MJPEG 160×120 hoặc 320×240, 1–15 FPS. 320×240 trong still-image descriptor thuộc nhóm MJPEG là kích thước chụp tĩnh. GET_DESCRIPTOR cho Device Qualifier và Other-Speed Configuration qua hub Windows cùng trả lỗi 31. Do đó bảng mode Full-Speed còn UNKNOWN. Chỉ cân nhắc sửa sau khi có descriptor ở 12 Mbit/s. VBUS của MASTER còn UNKNOWN. Phiên này chỉ đọc webcam trên laptop.

**20:03 · Kiểm qua LAN sau khi dùng nguồn ngoài.** Người dùng đã rút webcam để đo VBUS tại cổng native. USB Host và AI OFF. Tiếp tục từ [đo điện áp](docs/USB_CAMERA_GUIDE.md), sau đó đọc lại heap ngay trước probe.

- **PASS_HARDWARE DNS** Uptime 71 s, tổng 0, upstream unknown và latency null. Chặn a8.net tại chỗ vẫn unknown. Chuyển tiếp Wikipedia UDP và YouTube TCP thành công, Query Log lần lượt 21 và 9 ms, upstream online 192.0.2.1. a8.net qua router có 2 đáp án, qua Hub UDP/TCP đều NXDOMAIN. Blocklist compact 6.005 active và persistent, pause 0.
- **Windows** Wi-Fi interface 21 dùng DHCP, resolver mặc định 192.0.2.1. Đã lưu baseline và chạy Apply với WhatIf, xác định đúng Hub qua mDNS. Dữ liệu cục bộ trong `.local/v050-live/lan-resume.json`, `lan-idle.json` và `windows-before-camera.json`.
- **Bộ nhớ trước USB** Heap nội lần đầu 149.503 B, bốn mẫu sau 154.911–154.923 B. Ngưỡng lúc probe 153.304 B. Khối nội lớn nhất 73.728 B, PSRAM trống 8.140.336 B. Uptime 108 s, UART online, RTT mẫu 40 ms. Webcam, FPS và DNS dưới tải AI chờ kiểm điện.

- **PASS_HOST** Trên source sạch `8a394a4` sau sửa QR, đã chạy xong 41 test Python, 21 nhóm native, Edge, 26 JPEG, sáu hợp đồng output và sanitizer cho QR. Không cần lặp hoặc tải lại model.
- **PASS_HARDWARE** Đã đối chiếu SHA-256, USB, MAC, JEDEC, backup, app cũ, bảng phân vùng và nạp app-only tại `0x10000` theo thứ tự SLAVE COM10 `0.5.0-alpha.1` AP rồi MASTER COM20 `0.5.0-alpha.1-qr1-perf-none`. Đọc lại digest app và các vùng bảo vệ đều khớp trước khi boot. Quyền nạp hai gói đã dùng xong.
- **PASS_HARDWARE** Dashboard LIVE, DNS UDP/TCP trực tiếp và 6.005 domain còn active. UART, giờ UTC+7, DHT11, joystick tại tâm, menu, 9 game, tạm dừng và tiếp tục Loop, Automation nhiệt độ qua UART. Đã thoát game và khôi phục rule OFF. Keypad kiểm mức chờ. AP RAM đang tắt. HW-479, TCS3200 và buzzer không dùng. [Pinout](docs/PINOUT.md).
- **PASS_HARDWARE lưu model** Hai lượt Person → Hand và Gesture → Cat → Dog, mỗi lượt giải phóng về 8.140.336 B PSRAM trống. Face 224 nằm trong Flash. Năm model RAM cần nạp lại sau mất nguồn. Chưa chạy suy luận. [Số đo](reports/V050_AI_BENCHMARK.md).
- **UNKNOWN / BLOCKED** Chưa xác minh VBUS, vai trò host, dòng webcam và bảo vệ dòng ngược. Khi người dùng sẵn sàng, tiếp tục [bước 2–3 trong hướng dẫn USB](docs/USB_CAMERA_GUIDE.md). Sau khi xác nhận đủ điều kiện điện và kết nối webcam, đọc descriptor thực từ `vision/usb`, kiểm MJPEG và JPEG thật trên [Camera Studio](http://192.0.2.109/#camera) trước khi thử AI. Không bật `vbus_checked` thay người dùng khi chưa có xác nhận. Không dùng laptop suy luận.

# Checkpoint · 11/12/2026 · V0.4 alpha.2

- Windows Wi-Fi 23 dùng DNS Automatic DHCP `192.0.2.1` và `123.23.23.23`. Không trỏ máy tính vào Hub. Hai lượt A/B đã hoàn tất. MASTER alpha.1 `WIFI_PS_NONE` thắng và được chọn cho alpha.2. [Số liệu](reports/V040_ALPHA2.md)
- **PASS_HARDWARE alpha.1** Joystick ADC và Trail, DHT11, hiệu chuẩn trắng/đen TCS3200, mẫu đỏ, HW-479 đủ ba màu và hai hiệu ứng. Công tắc joystick chờ xác nhận pull-up ngoài. Loop đã xác nhận bắt đầu, mẫu hiển thị, pause/resume và thoát qua REST/UART. Lượt quan sát restart chưa kết luận.
- **PASS_HARDWARE alpha.2** MASTER COM20 đang chạy `0.4.0-alpha.2-time.1-perf-none` tại `192.0.2.109`. SLAVE COM10 chạy alpha.2 AP RAM. Đọc Flash độc lập khớp app và phần bảo vệ. Dashboard LIVE, UART, tám game qua REST và Trail đã có bằng chứng, số đo lên LED, RGB theo màu, thử Automation và DNS smoke qua. Người dùng xác nhận AP `TOTET-LOCAL` hiển thị số đo và điều khiển LED từ điện thoại.
- **PASS_HARDWARE HW-479** Trắng 100% trên MASTER cho PWM `[255,255,255]`, tự tắt về `[0,0,0]` sau lượt hẹn 90 giây. Sau nạp time.1, người dùng xác nhận đèn đủ sáng trong lượt 100% và phím `1` hiển thị đúng giờ trên LED thật.
- **PASS_HARDWARE đồng bộ giờ sau sửa.** Bản gốc từng trả `utc=0` và `NO SYNC`. Với time.1, MASTER chọn NTP dự phòng tại giây 23, nhận giờ ở giây 24. COM10 nhận epoch qua UART, tuổi sync 368 ms, giờ `00:22:05` UTC+7 ngày 11/12/2026 và có framebuffer đồng hồ. AP SLAVE giữ kết nối sau reboot MASTER. Profile BLE chờ phiên kiểm riêng. [Báo cáo](reports/V040_ALPHA2.md) · [Tự chỉnh sửa](docs/HUONG_DAN_TU_CHINH_SUA.md)

## Checkpoint lịch sử · 10/12/2026 · ưu tiên ổn định DNS

**DNS Windows Automatic DHCP trên SSID `TEST-NETWORK`.** Người dùng yêu cầu giữ nguyên Wi‑Fi và DNS hệ thống. MASTER `192.0.2.109` còn chạy dev.2, SLAVE COM10 đã nạp alpha.1 app-only trước lượt chẩn đoán và qua boot, UART, phím `1`, đồng hồ. Dừng phần mở rộng V0.4. Giữ việc kích hoạt lại DNS AdBlock trên máy khách sau xác nhận riêng. [Bằng chứng DNS](reports/DNS_INCIDENT_2026-12-10.md)

- **PASS** Google HTTPS hiện hoạt động. Truy vấn Hub trực tiếp qua bộ A/AAAA, UDP/TCP và kiểm EDNS/CNAME/TCP fallback. **FAIL** độ trễ tới MASTER còn cao, ICMP trung bình 80 ms so với 3 ms ở router. Ở lượt 35 hostname browser, chưa có bằng chứng denylist khóa Facebook feed hoặc YouTube. Một hostname video YouTube trả NXDOMAIN từ cả ba resolver.
- **PASS_HOST / PASS_BUILD** sửa parser EDNS chấp nhận OPT chung với Additional khác. Hai build MIN_MODEM/NONE chuẩn bị đo A/B. **UNKNOWN** nguyên nhân hoàn chỉnh của sự cố Facebook/YouTube ban đầu, tải toàn bộ phiên đăng nhập và hiệu ứng DTIM thực. Candidate chưa nạp. [Hướng dẫn DNS](docs/DNS_SETUP.md)

## Checkpoint V0.4 alpha.1

**Phase 0** đã đối chiếu pinout, board, tài nguyên và gói firmware rollback. **Phase 1** có candidate joystick, DHT11, TCS3200, RGB và trang ngoại vi. **Phase 2** có game engine, Trail/Loop, keypad/joystick, score/pause/restart và Game Center. Candidate MASTER N16R8, MASTER base và SLAVE đã qua build/host. Các board đang dùng baseline cũ. Kiểm phần cứng và các game còn lại của nhóm A là cổng tiếp theo. [Trạng thái đầy đủ, liên kết và SHA](reports/V0.4_TEST_REPORT.md)

**Phase 3–5** Bluetooth, AP offline, automation, audio, nhóm B, display editor nâng cao và stress/coexistence còn mở. Buzzer chưa được cấp quyền chạy. [Pinout](docs/PINOUT.md) · [Kiểm ngoại vi](docs/PERIPHERAL_TEST_GUIDE.md) · [Game](docs/GAME_DEVELOPMENT.md)

**Baseline LIVE kiểm lại.** MASTER dev.2 trả API tại `192.0.2.109`, khớp MAC và có SLAVE online. DNS UDP/TCP cho `example.com`, chặn `a8.net`. Hai backup Flash gốc khớp SHA-256. [Báo cáo](reports/V0.4_TEST_REPORT.md)

## Checkpoint sửa Smart Display

**SLAVE COM10 đang chạy `display.3` với font 8 hàng.** Người dùng yêu cầu nạp trực tiếp. **PASS_HOST** kiểm chiều cao 8 hàng, bố cục đồng hồ 32 cột, dấu hai chấm và cuộn qua điểm nối. **PASS_BUILD / PASS_HARDWARE nạp** app 311.952 B tại `0x10000`, digest ROM độc lập khớp và vùng ngoài các sector ghi được bảo toàn. Bản `display.2` đã PASS trên LED thật là bản rollback. [Artifact COM10](artifacts/release/totet-smart-display-0.3.0-dev.3-display.3-esp32-app-only.zip) · [Xem trước 32×8](artifacts/release/totet-smart-display-0.3.0-dev.3-display.3-preview.html)

**PASS_HARDWARE framebuffer.** COM10 xác minh đồng hồ đủ 8 hàng và dấu hai chấm nhấp nháy, ngày và chữ cuộn trái qua 32 cột. MASTER dev.2 qua đối chứng DNS UDP/TCP. Chờ đánh giá độ dễ đọc trên LED. [Bằng chứng](reports/V030_DISPLAY_RELIABILITY.md)

**17:36 UTC+7.** MASTER COM20 ở `192.0.2.108` chạy dev.2. SLAVE COM10 đã ghi và đọc lại app-only `0.3.0-dev.3-display.2`. Người dùng quan sát LED dev.2 chữ loạn và giờ/ngày chưa đúng. Bản `display.1` nhận đúng epoch và mẫu 32×8 nhưng gặp xung đột GPIO19 keypad. `display.2` dùng SPI chỉ ghi trên DIN23, CLK18 và LOAD27.

- **PASS_HOST / PASS_BUILD** Clock UTC+7, ngày đầy đủ, cuộn theo monotonic, SPI FC‑16 và chẩn đoán COM10. 36 Python, native C/C++ kể cả hồi quy không chiếm GPIO19, và Edge qua. MASTER base/N16R8 Studio `display.1` áp dụng riêng, đã xác minh partition và web assets. [Chẩn đoán, hash, phạm vi kiểm](reports/V030_DISPLAY_RELIABILITY.md).
- **PASS_HARDWARE nạp SLAVE** App `display.2` 310.656 B tại `0x10000`, kiểm digest ROM độc lập và tất cả sector ngoài vùng ghi. Dùng COM10 `keys`, `display`, `diag`, `orient` khi MASTER còn dev.2. [Gói SLAVE](artifacts/release/totet-smart-display-0.3.0-dev.3-display.2-esp32-app-only.zip).
- **PASS_HARDWARE hiển thị** Người dùng đã xác nhận keypad và đọc được giờ, ngày, chữ trên LED thật. COM10 ghi dấu hai chấm đổi trạng thái, framebuffer đổi phút `17:42 → 17:43` và đủ mẫu quét 32×8. Đối chứng DNS UDP/TCP trên MASTER dev.2 tiếp tục qua. [Bằng chứng](reports/V030_DISPLAY_RELIABILITY.md).

## Checkpoint hai board dev.2 · 17:08

**17:08 UTC+7.** MASTER ESP32-S3 N16R8 COM20 chạy dev.2 ở `192.0.2.108` / `totet-hub.local`. SLAVE ESP32-D0WD-V3 COM10 chạy dev.2. Flash backup SLAVE 4 MiB đã đối chiếu thiết bị và giữ riêng. Cả hai app-only tại `0x10000`, verify ROM lần đọc lại. [Tích hợp và benchmark](reports/V030_HARDWARE_PERFORMANCE.md).

- **PASS_HARDWARE** HELLO, heartbeat, báo nguồn giờ NTP, ACK/NACK, nhận lệnh đổi mode, sáng, tốc độ, power, chữ và pixel qua REST/UART. Xác minh MASTER giữ 6.005 rule, DNS UDP/TCP hoạt động. Windows tạm dùng router trước nạp rồi đã trở về DNS Hub.
- **FAIL mục tiêu performance** baseline dev.1 500 mẫu mỗi nhóm UDP, p95 21–22 ms nhưng có bốn timeout, TCP blocked chạm stop gate. **PASS_BUILD** dev.3 MIN_MODEM / NONE, có các histogram nội bộ, **BLOCKED** A/B trên board cần phê duyệt gói này. Giữ dev.2 LIVE.
- **PASS_HOST** Browser Shield 0.3.1 opt-in site, test parser và Edge/Cốc Cốc profile riêng. Chrome branded không qua đường startup flag, kiểm giao diện Load unpacked còn mở. Balanced 7.119 qua review hai rule Việt Nam và bảy hostname bảo vệ, chưa thành active.

## Checkpoint trước tích hợp · 16:37 UTC+7

**16:37 UTC+7 · MASTER COM20 chạy `0.3.0-dev.1` tại `192.0.2.108` / `totet-hub.local`.** App-only viết tại `0x10000` sau khi đối chiếu layout và rollback. Phiên ROM đọc lại xác minh app và vùng bảo vệ. DNS policy gốc 6.005 rule đã khôi phục sau các phép thử. [Kết quả LIVE](reports/V030_LIVE_IMPLEMENTATION.md).

- **PASS_HARDWARE** AdBlock bật lại, cache invalidation, pause/resume/hết hạn, suffix/exception và reboot giữ policy. Ba truy vấn đã forward qua upstream khi pause sắp hết, sau đó trả NXDOMAIN theo policy mới. Balanced 7.119 domain qua import/reboot, rồi rollback 6.005 gốc. Lần thử đua bằng HTTP toggle chưa bắt được overlap. p95 LIVE còn dao động, cold power-cycle và phân rã latency còn UNKNOWN.
- **PASS_HARDWARE Windows Wi-Fi 23** DNS mặc định `.108`, xóa cache, `a8.net` NXDOMAIN, `example.com` có A/AAAA, Query Log khớp. IPv6 Internet trả HTTP 200, vẫn giữ SLAAC/default route. Wi-Fi tắt riêng DHCPv6 và DNS quảng bá qua RA để loại bypass `fe80::1`, DNS IPv4 đặt duy nhất `.108`. Baseline DHCP ở `.local/v030-implementation/windows-dns-original-settings.json`. Trước flash/reboot kế tiếp dùng `DNS_CLIENT.ps1 -Action Router -InterfaceIndex 23 -Confirm`, rồi Apply khi LIVE. [Cách hoàn nguyên](docs/DNS_SETUP.md).
- **PASS_BUILD `0.3.0-dev.2`** MASTER base 981.216 B, N16R8 988.704 B, SLAVE Arduino ESP32 306.192 B. UART task, control, Studio, keypad mapping, NVS và tối đa ba frame animation đã có source runtime. MASTER dev.2 và SLAVE chưa nạp. [MASTER N16R8](artifacts/release/totet-0.3.0-dev.2-n16r8.zip) · [SLAVE ESP32](artifacts/release/totet-smart-display-0.3.0-dev.2-esp32.zip).
- **PASS_HOST / PASS_SIMULATOR** 34 unittest Python, native DNS/UART/display, 20.000 parser mutation, Edge dashboard và 2 test parser extension. Edge unpacked profile riêng qua DNR/ảnh lazy/chuyển chương cho hai fixture. TruyenQQ qua ảnh trang thật hai chương. Goctruyen mở URL chương đúng nhưng chưa thấy ảnh nội dung, kể cả khi tắt extension trong audit. Cốc Cốc default profile cô lập báo Secure DNS `automatic`, profile chính chưa chỉnh. [Browser Shield](docs/BROWSER_SHIELD.md).
- **BLOCKED** chưa thấy cổng SLAVE thứ hai hoặc sketch V1/AGV được xác thực. Cần đọc nhận diện, backup và duyệt SLAVE trước ghi. Chưa test GPIO, orientation MAX7219, UART hai bo hoặc LED/keypad thật. Không thay bảng phân vùng. TAB1/OTA và Network Tools mở rộng theo [backlog](BACKLOG.md).
- **File chính** `DNS_CLIENT.ps1`, `components/display_master/`, `shared/uart/display_link.*`, `slave/`, `browser_extension/`, `docs/blocklist-presets.json`, `web/` và báo cáo. Git local `main` chưa có commit. Lệnh test `RUN_TESTS.ps1 -Native -Browser`, `node --test tests/browser_shield.test.mjs`, `node tests/browser_shield_smoke.mjs`. Lệnh build MASTER/SLAVE và rollback ở [Build](docs/BUILD_AND_FLASH.md), [Rollback](docs/ROLLBACK.md) và [hướng dẫn tự sửa](docs/HUONG_DAN_TU_CHINH_SUA.md).

## Checkpoint trước triển khai thực tế · 10/12/2026 · V0.3 dev và RC.4 LIVE

**15:50 UTC+7 · Phase 1 Recovery đã tìm lại Hub.** COM20 vẫn chạy V0.2.2-rc.4. IP đang dùng [192.0.2.108](http://192.0.2.108/), thay cho `.109`, mDNS [`totet-hub.local`](http://totet-hub.local/), MAC STA khớp. Git local `main` chưa có commit. [Bằng chứng hiện trường](reports/ADBLOCK_RELIABILITY_DIAGNOSIS.md).

- **PASS_HARDWARE RC.4** login và REST, PSRAM 8 MiB, heap/stack, DNS UDP/TCP. Policy hiện bật, pause 0, TCI1 6.005 domain và bốn deny riêng. `a8.net` A dương ở upstream và NXDOMAIN ở Hub. Các query mặc định của Windows đang đi qua router. Có thể kiểm DNS Hub bằng server chỉ định mà không gián đoạn laptop.
- **PASS_HOST / PASS_SIMULATOR** sửa cache khi filter đổi hiệu lực, recheck khi trả lời, compiler phân loại rule trình duyệt và màn hình compact count. 33 unittest, native C với 20.000 mutation, Edge smoke. Phase 3 có codec UART v1 host trong `shared/uart`, chưa tích hợp cổng UART thật.
- **PASS_BUILD** `0.3.0-dev.1` staged, app base 953.296 B, N16R8 960.480 B. Kiểm app, gzip assets và partition. Mỗi ZIP có manifest, SHA-256, bootloader và partition. [base](artifacts/release/totet-0.3.0-dev.1-base.zip) · [N16R8](artifacts/release/totet-0.3.0-dev.1-n16r8.zip).
- **Phase 2 PASS_HOST** nguồn chọn lọc ghim SHA ở `docs/blocklist-research-sources.json`, policy thử trang truyện và bảo vệ host thiết yếu ở `filters/custom/`. TAB1 mới đo 25k, đối chiếu 50k/100k/200k cũ. Mẫu 300k vượt slot và cap parser. [Đo host](artifacts/benchmarks/blocklist-v030-host-2026-12-10.json).
- **FAIL** `.109` và mDNS ở lượt đầu. Đã phục hồi truy cập bằng `.108`, không sửa thiết bị. **UNKNOWN** sự cố bật lại lịch sử có đúng do đua in-flight hay không. **BLOCKED** test toggle, pause, relist, reboot và dev build trên board chờ phê duyệt riêng. **NOT_IMPLEMENTED** UART session/transport, Device Manager/SLAVE display runtime, Browser Shield và Network Tools mở rộng. Sketch V1 chưa tìm được.
- **File đã sửa** `VERSION`, DNS service/core, compiler, UI summary, native/Python/Edge tests, script chạy native và tài liệu. **File mới** `shared/uart/totet_uart.{h,c}`, `tests/uart_wire_test.c`, `filters/custom/`, manifest nguồn và các hướng dẫn V0.3. [Nhật ký](docs/sessions/2026-12-10.md) · [Tự chỉnh sửa](docs/HUONG_DAN_TU_CHINH_SUA.md).
- **Lệnh** `powershell -NoProfile -ExecutionPolicy Bypass -File RUN_TESTS.ps1 -Native -Browser`, `BUILD_FIRMWARE.ps1 -Profile base/n16r8` và `PACKAGE_RELEASE.ps1 -Profile base/n16r8` với hai profile chạy riêng. Dùng PlatformIO/WSL/Edge đã cài.
- **Rollback** RC.4 cũ và backup Flash 16 MiB đã đối chiếu digest. Bản backup có thể chứa bí mật, giữ riêng trong `.local`. Giữ TCI1 đang hoạt động trên board. Bước kế tiếp là tái hiện có kiểm soát trên RC.4 và duyệt N16R8 dev app-only nếu cần, song song xác nhận board/sketch SLAVE. [Rollback](docs/ROLLBACK.md).

## Checkpoint lịch sử · 09/12/2026 · V0.2.2-rc.4 LIVE

Board ESP32-S3 N16R8 COM20 hiện chạy **V0.2.2-rc.4** tại [192.0.2.109](http://192.0.2.109/). Đã nạp app RC.3 theo phê duyệt rồi nạp app RC.4 theo quyền sửa lỗi sau khi tái hiện timeout login RC.3. Bootloader và partition giữ SHA cũ. [Bằng chứng LIVE](reports/LIVE_VALIDATION_2026-12-09.md).

- **PASS board** kết nối bằng cấu hình đã lưu, LIVE REST, mDNS Windows, Host có/không `:80`, auth RC.4, cookie/CSRF và HTTP/DNS UDP/TCP đồng thời lúc login. PBKDF2 10,84 giây, tạo session 0,315 ms. Manual upstream → DHCP, rule tạm và TTL/cache qua. Fixture SSID không tồn tại phục hồi last-known-good.
- **FAIL lượt TCI1 RC.4 đầu / PASS đo lại**. Lượt đầu HTTP 400 chưa rõ nguyên nhân. Lượt đo lại nhập 6.005 domain trong 887,986 ms theo board, DNS 8/8 trong lúc import, đối chiếu `a8.net` và xác minh NVS sau reboot. Policy khớp snapshot sau rollback. Chưa kích hoạt danh sách hằng ngày.
- **BLOCKED** cần fixture AP riêng cho sai mật khẩu và DHCP timeout, thiết bị thích hợp cho Android/iOS mDNS, và xác minh các cổng còn lại trước stable/V0.3.
- **PASS host** 30 unittest, native C gồm vector PBKDF2 120.000 vòng và Edge DNS Setup Assistant. TAB1 NOR đã thử 50k/100k/200k bằng slot 3 MiB. [Artifact RC.4 N16R8](artifacts/release/totet-0.2.2-rc.4-n16r8.zip).

## Trạng thái trước lần nạp RC.3

Board COM20 chạy **V0.2.1** ở [192.0.2.109](http://192.0.2.109/). Candidate **V0.2.2-rc.3** đã chuẩn bị cho base/N16R8, chờ phê duyệt nạp. [Báo cáo Reliability](reports/V022_RELIABILITY.md).

- **PASS board** đăng nhập thực tế, cookie/CSRF, PSRAM 8.388.608 B usable, heap và DNS stack. DNS TTL/cache, exact/suffix/whitelist, pause/resume và TCI1 6.005 rule pass. `a8.net` vẫn dương tại upstream và NXDOMAIN qua Hub sau reboot. TCI1 thử đã rollback, policy khớp bản chụp, `a8.net` qua Hub dương trở lại.
- **FAIL V0.2.1** hashing đồng bộ làm một lượt login chờ ~10,09 giây và chặn HTTP đồng thời. Ghi lại DHCP có thể làm effective upstream rỗng. Candidate sửa hai lỗi và giữ số vòng PBKDF2. Board đã phục hồi DHCP sau một lần reset đúng COM20.
- **PASS host/build** state machine Wi-Fi với trial/last-known-good, AP handoff, LOST_IP, retry, telemetry import và mDNS trên STA. Native, Python và Edge qua. [Candidate N16R8](artifacts/release/totet-0.2.2-rc.3-n16r8.zip).
- **BLOCKED / UNKNOWN** chưa đo auth worker, Wi-Fi lỗi rồi rollback, mDNS Windows/Android, scoped import peak và manual → DHCP trên RC.3. Benchmark warm tải cao và nhiều máy thật còn thiếu. V0.3 chờ board qua gate P0. [Thiết kế TAB1/OTA đã kiểm kích thước](docs/BLOCKLIST_STORAGE.md).

## Bàn giao bản đang chạy trước Reliability Update

Dự án tại `D:\esplocal\TOTET_NETWORK_HUB`. Giữ PlatformIO Core 6.1.18, ESP-IDF 5.5.0 và `espressif32@6.12.0`. Git local đã khởi tạo tại đúng thư mục dự án và chưa có remote. Cả sáu ZIP V0.1.0/V0.2.0/V0.2.1 giữ SHA-256 ban đầu.

## PASS

- Sau provisioning, V0.2.1 N16R8 hoạt động lại tại [http://192.0.2.109/](http://192.0.2.109/). COM20 thu boot 115200; MAC STA khớp địa chỉ LAN, Wi-Fi đã lưu tự kết nối sau reboot, dashboard và REST public trả 200. UDP/TCP A/AAAA PASS. Mẫu 20/20 UDP A, p50/p95/p99 6,489/12,931/20,596 ms. [Bằng chứng phần cứng](reports/HARDWARE_VALIDATION.md).
- Nạp và xác minh ba ảnh gốc V0.2.1 N16R8 trên COM20 CH343, ESP32-S3 rev v0.2, Flash 16 MB. ROM nhận diện PSRAM 8 MB, serial báo bootloader 5.5.0 và AP `TOTET-SETUP-E491`. Board có layout OTA/SPIFFS cũ. Người dùng phê duyệt đổi sang bảng TOTET sau khi bản sao 16 MiB khớp digest trên board. [Bằng chứng board](reports/HARDWARE_VALIDATION.md).
- Firmware V0.2.1 build và link cả base lẫn N16R8. Đã đóng gói app, bootloader, partition, manifest và SHA-256. [ZIP base](artifacts/release/totet-0.2.1-base.zip) · [ZIP N16R8](artifacts/release/totet-0.2.1-n16r8.zip).
- Cơ chế DNS loại IP của Hub và client khỏi upstream, nhận ra truy vấn quay lại trong lúc forward, hỗ trợ manual IPv4 hoặc DHCP. Việc sửa rules/upstream xóa cache. TCI1 hỗ trợ nhập compact ngoài danh sách text, kiểm tra CRC, ngân sách heap và rollback về text đã lưu. Dashboard giữ layout V0.2.0, có cấu hình upstream, import/rollback, cảnh báo danh sách rỗng và tạm dừng cập nhật tab ẩn.
- PASS 24 unittest Python, native DNS gồm 20.000 ca mutation ASan/UBSan, loopback nhiều client, compact exact, loop policy và Edge. Công cụ host tải HTTPS feed ghim và tạo 3.404 rule base hoặc 6.005 rule N16R8. Prototype A/B đối chiếu exact/suffix cùng phục hồi ở 20k/50k/100k/200k domain trên host. [Test report](reports/TEST_REPORT.md) · [Storage](docs/BLOCKLIST_STORAGE.md).
- Benchmark cùng dataset thật chứa 2.536 domain trong 32.766 B base và 5.424 trong 65.536 B PSRAM. Mem index giảm 67,5%/69,3% so với sorted pointer/text trên host. Lookup p95 tăng. [Benchmark JSON](artifacts/benchmarks/dns-compact-0.2.1.json).

## FAIL đã xử lý

- V0.2.1 từ chối `Host: IP:80`. Công cụ smoke hiện bỏ cổng mặc định. Firmware V0.2.2-rc.1 chuẩn hóa Host/Origin, đã build và verify N16R8 cùng 25 Python test và native regression. Bản sửa lưu trên máy, board tiếp tục dùng V0.2.1. [Gói sửa](artifacts/release/totet-0.2.2-rc.1-n16r8.zip).
- ROM sync không reset không thấy dữ liệu. Chuyển board vào bootloader theo workflow nhận diện không ghi, đọc được chip/Flash ID.
- Trước V0.2.1 router có thể nhận truy vấn Hub gửi ngược và cấp lại ID mới. Bổ sung bộ lọc địa chỉ và theo dõi câu hỏi in-flight. Chưa chứng minh hành vi thực với router/NAT trên board.

## BLOCKED và UNKNOWN

- LIVE dashboard, REST public, STA và UDP/TCP đã xác minh. Lượt kiểm tra API đã xác thực ghi timeout; usable PSRAM, heap/stack, upstream, cache counters và các bài thử policy chưa có bằng chứng. Không cần provisioning lại khi IP hiện vẫn hoạt động.
- UNKNOWN heap/PSRAM/stack runtime, NVS khi mất điện, scan/reconnect, fault injection trên board và soak 24–72 giờ. Đã chuẩn bị [hardware smoke/soak](scripts/hardware_smoke.py) và API resource diagnostics. Chưa chạy soak.
- Mục 5–20 nghìn base và 50–100 nghìn N16R8 vẫn là mục tiêu nghiên cứu. 50.000 domain trên dataset hiện cần 571.356 B cho image, vượt NVS DNS 256 KiB hiện tại. Không tăng ngân sách khi chưa đo trên board.
- Xác minh upload TCI1 vào board, negative cache, DNSSEC, giới hạn per-client, full onboarding, LAN Tools, IoT/Robotics và OTA tiếp tục trong [BACKLOG](BACKLOG.md).

## Handoff

Kiểm tra IP hiện tại và chạy lượt smoke qua phiên quản trị để đo heap/stack, cache và upstream. Tiếp theo thử whitelist, lỗi upstream và blocklist trong LAN thử. Giữ V0.2.1 đang hoạt động, candidate sửa HTTP chờ phê duyệt trước khi nạp. [Hướng dẫn phần cứng và rollback](reports/HARDWARE_VALIDATION.md).

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\RUN_TESTS.ps1 -Native -Browser
powershell -NoProfile -ExecutionPolicy Bypass -File .\BUILD_FIRMWARE.ps1 -Profile n16r8
powershell -NoProfile -ExecutionPolicy Bypass -File .\START_SIMULATOR.ps1
```

