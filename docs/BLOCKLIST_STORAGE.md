# Lưu trữ blocklist trên ESP32-S3

## Ngân sách TAB1 và OTA trên Flash 16 MiB

Ba layout đã qua `gen_esp32part.py --flash-size 16MB` của ESP-IDF 5.5.0 trên máy. Cả ba giữ NVS `0x9000` / 24 KiB, PHY `0xF000` / 4 KiB, factory `0x10000` / 3 MiB và DNS NVS `0x310000` / 256 KiB. Factory hiện hữu có thể là đường rollback/recovery sau khi kiểm tra chính sách boot. Thêm OTA metadata `0x350000` / 8 KiB, coredump tùy chọn `0x352000` / 64 KiB và hai sector commit TAB1 tại `0x362000` / 8 KiB. Giữ phần đệm đến `0x370000` để căn 64 KiB. [Partition tables](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-guides/partition-tables.html) · [ESP-IDF OTA và rollback](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/system/ota.html).

| Layout | Hai OTA slot | Hai TAB1 slot | Vị trí OTA 0 / OTA 1 / A / B | Flash cuối còn lại | Dư mỗi slot TAB1 tại 200k |
| --- | ---: | ---: | --- | ---: | ---: |
| Cân bằng | 2,5 MiB × 2 | 3 MiB × 2 | `0x370000` / `0x5F0000` / `0x870000` / `0xB70000` | 1.638.400 B | 447.509 B |
| Ưu tiên OTA | 3 MiB × 2 | 3 MiB × 2 | `0x370000` / `0x670000` / `0x970000` / `0xC70000` | 589.824 B | 447.509 B |
| Ưu tiên blocklist | 2 MiB × 2 | 4 MiB × 2 | `0x370000` / `0x570000` / `0x770000` / `0xB70000` | 589.824 B | 1.496.085 B |

Đề xuất layout cân bằng để dành thêm vùng dự trữ và vẫn fit cả bốn bộ mẫu 20k–200k. Với firmware khoảng 0,9 MB, mỗi OTA slot 2,5 MiB có khoảng 1,7 MB trống. Yêu cầu bản build Network Tools, MQTT, HTTPS và OTA dưới 80% slot gồm cả header và signature. Dung lượng hỗn hợp thực cần đo khi có các module. Với TAB1, 200k của bộ mẫu vừa 3 MiB, còn khoảng 14,2%. Cap phải theo kích thước artifact được xác thực, vì độ nén danh sách khác có thể khác. Prototype lookup nên dùng mapping Flash và directory nhỏ, import theo chunk, có backpressure cho DNS trong lúc erase. Usable PSRAM đo trên V0.2.1 là 8.388.608 B; không dùng con số này làm ngân sách hữu dụng cho hai ảnh, Wi-Fi, cache và dashboard cùng lúc.

Migration cần một lần nạp bảng phân vùng đã duyệt bằng công cụ có dây, sau sao lưu Flash, xác minh vùng tail và xác nhận factory vẫn boot. Lần khởi tạo dữ liệu nhỏ tiếp tục đọc NVS cũ. Sau khi xác minh digest và kiểm tra TAB1 từ slot inactive mới ghi metadata A/B; giữ NVS cũ để quay về. Theo ESP-IDF, OTA chỉ cập nhật app slot sau khi layout đã cài. Đặt ảnh OTA ở trạng thái chờ xác nhận, thử boot, cấu hình, HTTP và DNS, sau đó mới mark valid; giữ OTA trước và factory. Nếu bảng hoặc migration dữ liệu thất bại, khôi phục snapshot cục bộ tương ứng với board. Coredump có thể chứa dữ liệu quản trị và chỉ sử dụng nội bộ theo quyền debug. Giữ layout hiện tại cho V0.2.2, không dùng ba file đề xuất để nạp.

### Prototype journal trên adapter NOR

Adapter host `Nor` mô hình hóa đọc, erase theo sector và program một chiều từ bit 1 xuống 0. Giữ dữ liệu và sector commit tách biệt cho từng slot. Xác minh shard TAB1, program slot inactive, đọc lại SHA-256, ghi header `TABM` có generation/length/digest/CRC, rồi mới ghi marker commit. Reader chọn generation cao nhất có marker và digest hợp lệ. Tests cắt điện sau erase metadata, erase data, program data, verify dữ liệu, ghi header và khi marker chỉ ghi một phần. Corrupt payload slot mới quay về slot trước.

| Mẫu domain | Dữ liệu TAB1 | Chỗ trống mỗi slot 3 MiB | Số sector 4 KiB erase trong một lần cài |
| ---: | ---: | ---: | ---: |
| 50.000 | 719.202 B | 2.426.526 B | 177 |
| 100.000 | 1.392.667 B | 1.753.061 B | 342 |
| 200.000 | 2.698.219 B | 447.509 B | 660 |

Ngày 10/12, mẫu 25.000 cùng nguồn và seed chiếm 371.132 B, còn 2.774.596 B mỗi slot 3 MiB, xóa 92 sector trong mô hình NOR. Mẫu hỗn hợp 300.000 hostname thực cho 4.244.685 B; ảnh vượt cả slot 3 MiB lẫn 4 MiB, và decoder TAB1 hiện giới hạn 200.000. Vì vậy giữ đề xuất hai slot 3 MiB cùng hai slot OTA 2,5 MiB. Đo thực tế về Flash, MMU, CPU và import trong lúc DNS cần firmware riêng sau khi duyệt. [Mẫu và timing host](../artifacts/benchmarks/blocklist-v030-host-2026-12-10.json).

Trong mô hình, mỗi lần cài chỉ erase khoảng dữ liệu cần và một sector commit của slot inactive. Với hai slot luân phiên và một lần cập nhật mỗi ngày, mỗi sector commit chịu xấp xỉ 183 lần erase mỗi năm. Độ bền Flash vật lý, mất nguồn giữa một erase sector và ảnh hưởng cache đến DNS chưa đo. Firmware cần áp vào offset OTA/TAB1 đã đề xuất, xác nhận timeline ngắt điện và giới hạn ghi theo kết quả thực trên chip. [Kết quả host NOR](../artifacts/benchmarks/tab1-nor-host-2026-12-09.json) · [Prototype](../scripts/tab1_nor.py).

V0.2.1 giữ TCI1 trong NVS với cap 32 KiB trên base và 64 KiB trên N16R8. NVS DNS có 256 KiB, dùng chung cho rule, rollback về TXT và cấu hình upstream. Dữ liệu StevenBlack trước đây cần 233.545 byte cho 20.000 domain và 571.356 byte cho 50.000 domain. NVS cần giữ đủ trang cho cả dữ liệu cũ, dữ liệu mới và thu gom khi thay blob. [Hướng dẫn NVS ESP-IDF 5.5](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/storage/nvs_flash.html).

| Hướng | Kết quả nghiên cứu |
| --- | --- |
| NVS blob | Giữ cho các danh sách nhỏ hiện tại và cấu hình. Mở cap sẽ tăng chi phí lưu blob và thu gom trang. |
| Dedicated raw A/B | Hai slot độc lập và manifest có generation, chiều dài, phiên bản format, CRC và SHA-256. Cần xác minh sau ghi và đo thời gian erase theo lô. Mô hình đã thử trên host. |
| LittleFS | Có tên file, tách thư viện lưu trữ và ghi theo file tạm. Cần đo kích thước làm việc, mount/check, latency đọc và write amplification với hai bản danh sách. |
| Flash mmap | Dùng phân vùng riêng căn 64 KiB để đọc chỉ mục theo sát biên. Cần đo số page MMU, ảnh hưởng flash cache, khả năng đọc trong lúc ghi và giải phóng mapping sau khi reader cuối kết thúc. [Partitions API ESP-IDF 5.5](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/storage/partition.html). |
| PSRAM | Giữ trọn một chỉ mục nếu đo được headroom sau Wi-Fi, DNS và dashboard. Với 200.000 domain, giữ đồng thời hai ảnh theo mẫu thực nghiệm cần khoảng 5,15 MiB, chưa tính cấu trúc runtime và import. |
| Hybrid | Ưu tiên nguyên mẫu raw A/B trong Flash, directory nhỏ ở RAM hoặc PSRAM và cache block giới hạn nếu đo được lợi ích. |
| Bloom + exact | Có thể thêm sau khi đo tỷ lệ miss và chi phí đọc Flash. Với 200.000 domain, 10 bit/domain cần khoảng 244 KiB và khoảng bảy hàm băm cho tỷ lệ dương tính giả lý thuyết gần 0,82%. Kết quả Bloom dương phải được xác nhận bằng lookup exact trên tên hoặc suffix tương ứng. |

## Kết quả thực nghiệm trên host

Dữ liệu là HaGeZi Multi PRO++ định dạng wildcard, 245.857 domain hợp lệ, lấy mẫu ngẫu nhiên tái lập với seed 20261209. Nguồn chỉ dùng cho benchmark cục bộ. [Nguồn ghim theo commit](https://github.com/hagezi/dns-blocklists/blob/86662c9ec1d8a3e271639e0a0b0bfa7067dd9a2b/wildcard/pro.plus.txt) · [Điều khoản nguồn](https://github.com/hagezi/dns-blocklists/blob/main/LICENSE).

Prototype TAB1 ghép các TCI1 shard tối đa 50.000 domain, dùng lookup theo tên đảo byte qua directory và exact/suffix. Mỗi kích cỡ giải mã và đối chiếu toàn bộ quy tắc, thêm 15.000 lookup có kiểm tra kết quả. Thử ngắt giữa ghi dữ liệu, trước commit metadata và sửa byte slot đang active, cả ba trường hợp đều quay về slot hợp lệ. Hai ảnh có thể đọc trong lúc cài ứng viên. Phép thử host dùng `mmap`, `fsync` và rename của hệ điều hành. Mất điện, brownout, độ bền erase và thời gian ghi trên chip cần thử riêng.

| Domain | Ảnh TAB1 | Chỗ trống trong slot 4 MiB | Lookup p50 / p95 / p99 trên host |
| ---: | ---: | ---: | ---: |
| 20.000 | 299.441 B | 3.894.863 B | 14,4 / 25,5 / 38,0 µs |
| 50.000 | 719.202 B | 3.475.102 B | 13,4 / 22,7 / 35,2 µs |
| 100.000 | 1.392.667 B | 2.801.637 B | 11,2 / 19,9 / 31,6 µs |
| 200.000 | 2.698.219 B | 1.496.085 B | 15,1 / 29,8 / 42,9 µs |

[JSON đo trên host](../artifacts/benchmarks/blocklist-ab-host-2026-12-09.json). Peak Python phía tạo ảnh nằm trong JSON. Mục tiêu firmware là nhận theo chunk, xác minh từ phân vùng inactive và đổi mapping. Dung lượng heap khả dụng, import peak, DNS P99, số page MMU và write amplification trên board đều **UNKNOWN**.

## Đề xuất layout và migration cho một bản sau

| Vùng proposed | Offset đầu | Kích thước | Offset cuối không bao gồm |
| --- | ---: | ---: | ---: |
| Vùng hiện có đến hết `dns_rules` | 0x000000 | 0x350000 | 0x350000 |
| Hai sector commit metadata độc lập | 0x350000 | 0x002000 | 0x352000 |
| Căn chỉnh trước slot A | 0x352000 | 0x00E000 | 0x360000 |
| Slot A | 0x360000 | 0x400000 | 0x760000 |
| Slot B | 0x760000 | 0x400000 | 0xB60000 |
| Dự trữ | 0xB60000 | 0x4A0000 | 0x1000000 |

1. Giữ nguyên địa chỉ và kích thước NVS, PHY, app và DNS V0.2.1. Cài đặt tương lai cần kiểm tra độc lập vùng dự kiến chứa dữ liệu cũ hay còn trống. Thao tác đổi bảng cần phê duyệt riêng.
2. Khi thiếu slot hoặc chưa có record hợp lệ, đọc TCI1/TXT cũ. Khi migration được thực hiện, sao chép dữ liệu sang slot inactive, xác minh toàn bộ rồi ghi commit record mới ở sector metadata còn lại. Reserve một buffer giới hạn và ngưỡng heap trước khi nhận dữ liệu.
3. Đọc boot chọn generation mới nhất có header và digest hợp lệ. Nếu hỏng, về generation trước hoặc NVS cũ. Giữ cấu hình nhỏ trong NVS. Erase theo lô ở task thấp ưu tiên. Không tái sử dụng slot còn reader hoặc chưa có commit mới được xác minh.
4. Trước khi áp dụng phải thử power cut trong lúc erase/write từng sector, metadata, chuyển reader và reboot lặp. Kiểm tra wear và đo board trong cùng tải DNS idle/import. Dùng full Flash backup để quay về ảnh cũ khi cần.

## Chọn và nhập danh sách hiện tại

`python -m scripts.blocklist_workflow build docs/blocklist-sources.json .local/curated.tci --profile psram` tải bản ghim bằng HTTPS, xác minh chứng chỉ và SHA-256, giới hạn mỗi nguồn 8 MiB và không đi theo redirect. Có thể dùng `--profile base` và `--allow danh-sach-can-giu.txt`. Hỗ trợ hosts, domain thuần, `*.domain` và tập con ABP `||domain^`/`@@||domain^`. Rule hosts và domain thuần dùng exact. Ưu tiên nguồn hẹp AdAway, rồi mức xác nhận từ nhiều nguồn, exact và độ dài để vừa ngân sách. Đây là phép xếp hạng theo nguồn và sức chứa. Hiệu quả chặn và false positive trên mạng thật chưa đo. [AdAway CC BY 3.0](https://github.com/AdAway/adaway.github.io/blob/7b5368f03b35ec74e3984a8958494c6b88aa256b/hosts.txt) · [StevenBlack và license từng nguồn](https://github.com/StevenBlack/hosts/blob/30ecf3ecd9396174674aaa968135c6168864ebf6/readme.md).

| Profile kiểm tra HTTPS | Rule đã chọn | Dung lượng | Cap |
| --- | ---: | ---: | ---: |
| Base | 3.404 | 32.756 B | 32.768 B |
| N16R8 | 6.005 | 65.503 B | 65.536 B |

Xem preview và checksum trong file `.tci.json`. Trên LAN tin cậy, `python -m scripts.blocklist_workflow upload IP_HUB .local/curated.tci` hỏi mật khẩu ẩn trong terminal, xác minh LIVE mode, CSRF, cap và số rule sau khi import. Đây là thao tác thay danh sách trên Hub. Công cụ không đổi DNS của router hay hệ thống. Nếu một ứng dụng gặp lỗi sau import, tìm đúng host trong Query Log, thêm whitelist exact trước, kiểm tra lại trực tiếp qua Hub rồi mới cân nhắc suffix. Có thể pause tạm hoặc rollback về TXT trước đó bằng dashboard. Các bản release giữ nguyên và không đóng gói dữ liệu nguồn này.

