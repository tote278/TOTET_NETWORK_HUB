# Hiệu năng board V0.2.1 và blocklist · 09/12/2026

Đo trên COM20 N16R8 tại `192.0.2.109`. Cold cache 5 mẫu p50/p95 15,844/22,460 ms. Lượt warm ban đầu dừng khi có lỗi UDP. Trong lượt đo cặp nhẹ tiếp theo, Hub và upstream trực tiếp đều 12/12. Hub p50/p95 52,431/249,639 ms, upstream trực tiếp 4,552/18,734 ms. Mẫu nhỏ và Wi-Fi có biến động giữa các cửa sổ đo. DNS 8/8 trong lúc import, 12/12 ở hai socket lúc scan. PSRAM free 8.208.196 → 8.142.656 B khi giữ TCI1 65.503 B. Peak RAM định khoảng trong V0.2.1 vẫn UNKNOWN. [Phép đo Reliability Update](V022_RELIABILITY.md).

## So sánh index V0.2.1

## Prototype A/B theo dữ liệu thực

Đã đo host mmap với 20.000, 50.000, 100.000 và 200.000 domain ghim từ HaGeZi. Ảnh lớn nhất 2.698.219 B trong slot 4 MiB, p50/p95/p99 lookup 15,1/29,8/42,9 µs trên máy. Bốn kích cỡ khớp toàn bộ rule và phục hồi khi gián đoạn dữ liệu, metadata hoặc lỗi slot active. Baseline ESP32 vẫn UNKNOWN cho heap/stack, latency TCP/UDP, cache, QPS, loss, Wi-Fi scan và import peak; boot serial xác nhận 16 MB Flash. [JSON](../artifacts/benchmarks/blocklist-ab-host-2026-12-09.json) · [Thiết kế và migration](../docs/BLOCKLIST_STORAGE.md) · [Hardware](HARDWARE_VALIDATION.md).

Cùng checksum dữ liệu StevenBlack đã ghim, cùng các bộ hit/miss, 20.000 truy vấn mỗi profile, GCC `-O2` trên WSL. Compact lưu dữ liệu đã xác minh thay vì tạo lại sorted table khi nhập. Đo latency gồm đồng hồ monotonic trên từng query.

| Profile / 20.000 query mỗi index | Domains | RAM baseline → compact | Bytes/domain baseline → compact | p50/p95/p99 baseline → compact | Import baseline → compact |
| --- | ---: | ---: | ---: | --- | --- |
| Base | 2.536 | 100.898 → 32.766 B | 39,79 → 12,92 | 312/602/808 ns → 827/2.356/3.085 ns | 0,60 → 0,56 ms |
| PSRAM | 5.424 | 213.130 → 65.536 B | 39,29 → 12,08 | 346/660/838 ns → 877/2.257/2.949 ns | 1,45 → 1,19 ms |

False positive/negative quan sát được đều 0. Compact chậm hơn khi lookup nhưng giảm footprint khoảng 67,5% và 69,3%. Throughput host theo fixture lần lượt khoảng 870k và 897k lookup/s, không phải QPS DNS mạng. Peak hai image compact cùng kích thước theo cap là 64 KiB RAM nội hoặc 128 KiB PSRAM, chưa gồm NVS, HTTP, task stack và allocator. Firmware giữ ngưỡng 64 KiB heap nội trước khi nhận buffer, trả lỗi nếu thiếu khối liền đủ lớn. Số vòng ghi/xóa Flash thực, phân mảnh heap, độ trễ trên board, timeout và trực tiếp 24–72 giờ đều UNKNOWN.

[Kết quả JSON](../artifacts/benchmarks/dns-compact-0.2.1.json) · [Đánh giá an toàn và dung lượng](V021_REVIEW.md).

# Hiệu năng DNS

PASS benchmark native C trên WSL Ubuntu 24.04 với GCC. Dữ liệu là 80.609 hostname duy nhất trích từ commit StevenBlack hosts, SHA-256 `cc5dc3789a79e52e5db1e4c961d2c90688d9814f78a8635e77e967b637908e84`. Đọc tên miền từ file và chạy lookup cục bộ. Không gửi truy vấn mạng tới các hostname. Mỗi profile chạy 5 lượt, 50.000 truy vấn/lượt, trộn tên trong index với tên thật ngoài phần đã nhập. [Nguồn tại commit đã đọc](https://github.com/StevenBlack/hosts/blob/30ecf3ecd9396174674aaa968135c6168864ebf6/hosts).

| Giới hạn profile | Domain | Input | Peak vùng index đã cấp phát trên host | Trung vị lookup |
| --- | ---: | ---: | ---: | ---: |
| base, 8 KiB / 256 dòng | 256 | 5.531 byte | 9.628 byte | 319 ns |
| có PSRAM, 64 KiB / 2.048 dòng | 2.048 | 48.129 byte | 80.898 byte | 343 ns |

Các số trên đo sorted index C, không gồm chi phí DNS socket, TLS, Wi‑Fi hoặc Flash. Con trỏ ở host 64 bit; kích thước API trên firmware lấy từ vùng đã cấp phát thật. Cấu hình có PSRAM cấp index nhập và cache từ PSRAM; base đặt ngân sách nhỏ ở RAM nội. Chỉ phân phối kết quả, không đóng gói file upstream. [Số liệu JSON](../artifacts/benchmarks/dns-real-host.json).

Benchmark V0.1 bằng CPython trên tên miền tổng hợp vẫn được giữ trong [lookup-host.json](../artifacts/benchmarks/lookup-host.json).

UNKNOWN độ trễ/throughput trên ESP32-S3, peak heap khi upload blocklist lớn, Wi‑Fi trong tải thực và soak test. Độ trễ runtime đo theo lượt forward bằng đồng hồ monotonic; lần chạy board cần thu số đo trên mạng thử nghiệm.

## Đo bổ sung ngày 10/12/2026

RC.4 N16R8 ở `192.0.2.108` đã qua 96 query A luân phiên với router, gồm warm cache tự nhiên và domain đã chặn, cả UDP lẫn TCP. PASS cho phản hồi và mã rcode trong mẫu. Độ trễ đuôi dao động mạnh, cần fixture riêng để tách Wi-Fi, lịch socket và lookup firmware. [Mẫu LIVE và điều kiện](ADBLOCK_RELIABILITY_DIAGNOSIS.md).

Host TAB1 với 25.000 domain có image 371.132 B. Mẫu 15.000 lookup p50/p95/p99 là 12,1/21,6/34,0 µs trong Python mmap. NOR mô phỏng cần 92 sector erase. Mẫu 300k vượt cap parser và slot. Những số này không đại diện tốc độ ESP32. [JSON host](../artifacts/benchmarks/blocklist-v030-host-2026-12-10.json).
