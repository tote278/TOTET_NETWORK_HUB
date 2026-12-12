# Huấn luyện ESPDet-Pico trên laptop

Tạo models/custom/tomato/images/train, images/val, labels/train và labels/val. Tải JPEG từ Dataset Studio cùng tệp TXT trùng tên. Mỗi dòng ghi ID lớp, tâm x, tâm y, rộng, cao chuẩn hóa trong [0,1]. Duyệt bằng mắt trước khi dùng. Tránh đưa các frame gần như trùng nhau sang hai tập.

```powershell
python scripts/vision_training.py models/custom/tomato --labels green ripe
python scripts/vision_training.py models/custom/parts --labels resistor capacitor
python scripts/vision_training.py models/custom/shapes --labels red_circle blue_square
```

Mặc định chỉ kiểm tra dữ liệu, ghi data.yaml và tạo calibration từ tối đa 128 mẫu train theo thứ tự file. Kiểm tra độ đại diện của ánh sáng, khoảng cách, hình dạng và nền. Không dùng ảnh val để hiệu chuẩn.

Khi có nhu cầu thực sự, dùng môi trường huấn luyện riêng theo [ESP-Detection](https://github.com/espressif/esp-detection/tree/28de5902a357d99dd9a5db0f52905255641c5a78) và [ESP-PPQ](https://github.com/espressif/esp-ppq). Cần esp_ppq và onnxsim, hiện chưa có trên Python được kiểm. Thêm `--train <đường-dẫn-checkout> --epochs 1 --license <giấy-phép>` chỉ khi muốn chạy. Hàm train kiểm revision, cần tối thiểu 32 mẫu, gọi Train CPU, Export ONNX và quant_espdet INT8 target esp32s3 với error_report. Hàm package dùng spec/resolve.py để kiểm toán tử và tạo ZIP gồm model, yêu cầu kernel, manifest và SHA. Kiểm lại độ lệch float/INT8 và độ chính xác theo lớp trên val trước khi tạo adapter. Chưa chạy huấn luyện, so sánh mAP hoặc benchmark model tùy chỉnh. Suy luận sản phẩm chỉ diễn ra trên MASTER.
