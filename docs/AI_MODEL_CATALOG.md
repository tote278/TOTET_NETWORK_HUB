# Danh mục mô hình S3

[MODEL_CATALOG.json](../models/catalog/MODEL_CATALOG.json) có 22 đồ thị ESP-DL S3 (34.915.920 B) và 3 mẫu TFLite (321.856 B). Tổng 35.237.776 B. Trên máy dự án, trọng số nằm ở models/espdl và models/tflite. models/pretrained chứa README, giấy phép và metadata. Tệp nhị phân và dữ liệu cá nhân được bỏ qua trong Git.

Chạy `python scripts/model_zoo.py` từ gốc với Python hiện có, flatbuffers và component ESP-DL trong managed_components. Dùng bản checkout mới thì chạy lần cấu hình PlatformIO để giải quyết dependencies, tải model rồi build lại. Script kiểm Git blob và số byte theo cây chính thức, đọc graph với spec.fbs và lấy SHA-256. Đối chiếu lại manifest trước khi dùng. Catalog ghi các mốc DOWNLOADED và VERIFIED. Bằng chứng BUILDABLE của profile được lưu riêng trong [báo cáo](../reports/V050_TEST_REPORT.md). Chưa gắn DEPLOYABLE hoặc HARDWARE_TESTED. Giá trị null nghĩa là chưa có số liệu hoặc không áp dụng. Benchmark tham khảo lưu theo nhóm. Kiểm đúng dòng tên model, kích thước và chip.

| Nhóm | Có trên laptop | Candidate |
|---|---|---|
| Face | MSR, MNP, ESPDet-Pico 224/416, MFN, MBF | Nhúng detector 224. Không đăng ký khuôn mặt |
| Person | Pedestrian Pico, ReID và Person Detection TFLite | Pedestrian Pico qua RAM |
| Cat, Dog, Hand | ESPDet-Pico S3 và MobileNetV2 Gesture | 224 qua RAM, gesture 128 qua RAM theo ROI riêng |
| COCO | YOLO11n, pose v1/v2, segmentation, YOLO26n | BLOCKED_STORAGE. Chưa có backend pose/mask |
| Phân loại | MobileNetV2 ImageNet | BLOCKED_STORAGE |
| TinyML | Hello World, Micro Speech, Person Detection | Không thêm runtime thứ hai |
| Custom Pico | Script tạo model riêng | Chờ tập dữ liệu và review |

Nguồn [ESP-DL](https://github.com/espressif/esp-dl/tree/28b6fa8723f207d9c4e25ad2b4944e25fa905049/models) chỉ lấy nhánh models/s3. [ESP-TFLite-Micro](https://github.com/espressif/esp-tflite-micro/tree/131773e66a9860ae88a32bde952676af4615f338/examples) có mảng C được tách và đọc TFL3. ESP-DL công bố license MIT theo component, riêng YOLO26 metadata ghi MIT và README có S3 dù description nhắc P4. Kiểm quyền trọng số và tập dữ liệu gốc riêng trước khi phân phối. Giữ ghi nhận Apache-2.0 trong nguồn TinyML. Không coi đây là danh sách toàn bộ model bên thứ ba. [ESP-WHO](https://github.com/espressif/esp-who) cung cấp ví dụ, [ESP-Detection](https://github.com/espressif/esp-detection) và [ESP-PPQ](https://github.com/espressif/esp-ppq) dành cho huấn luyện và lượng tử hóa.
