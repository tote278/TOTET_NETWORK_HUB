# Quản lý blocklist

## Build và kiểm tra ở laptop

```powershell
python -m scripts.blocklist_workflow build docs/blocklist-sources.json .local/review.tci --profile psram
python -m scripts.build_blocklist filters/custom/comic-staged.txt .local/comic-staged.tci --profile psram
```

`build` nhận danh sách nguồn ưu tiên. Mỗi nguồn phải có URL HTTPS, SHA-256 và thông tin giấy phép. Với `--snapshot-dir`, lưu snapshot dưới tên `<sha256>.txt`, sau đó compiler vẫn kiểm digest. URL release cuốn chiếu có thể đổi nội dung sau thời điểm khảo sát. Chỉ cập nhật pin sau khi đã kiểm tra nguồn mới. `--allow` bổ sung hostname chính xác ngoài danh sách [bảo vệ mặc định](../filters/custom/protected.txt) của workflow nhiều nguồn. Công cụ TCI1 đơn giản dùng cho TXT do quản trị viên tự chuẩn bị.

Workflow giữ exact, wildcard/suffix, dạng `||host^`, host file và ngoại lệ toàn hostname `@@||host^`. URL, cosmetic, resource type, bên thứ ba, restriction theo site và modifier khác được phân loại trong `stats.classes`. Anchor khớp `||host^$badfilter` bị loại. Khi rule suffix bao trùm hostname được bảo vệ, compiler hạ về exact nếu cũng có exact rule độc lập, hoặc bỏ suffix. IDN Unicode được đổi punycode nếu round-trip bảo toàn hostname. Các mapping mơ hồ cần nhập hostname punycode chính xác. `sources` và `stats.selected_by_first_source` trong JSON lần theo nguồn gốc ở mức batch, còn `sha256` xác nhận artifact.

Các snapshot khảo sát được kiểm độc lập ngày 10/12. Chúng chưa được chọn làm policy hằng ngày. Tuân thủ license, attribution và yêu cầu chia sẻ khi tái phân phối dữ liệu biên dịch. [Manifest snapshot](blocklist-research-sources.json) · [ABPVN GPLv3](https://github.com/abpvn/abpvn/blob/master/LICENSE) · [EasyList/EasyPrivacy](https://easylist.to/pages/licence.html) · [AdGuard DNS Filter](https://github.com/AdguardTeam/AdGuardSDNSFilter) · [HaGeZi](https://github.com/hagezi/dns-blocklists) · [OISD](https://oisd.nl/faq).

| Snapshot, thử riêng trên host | TCI1 PSRAM trong 64 KiB | Ghi nhận |
| --- | ---: | --- |
| ABPVN AdGuard | 59 | Loại 787 cosmetic, 203 URL và các rule scoped/mở rộng. |
| EasyList | 7.013 | Loại 24.907 cosmetic và 3.643 URL. |
| EasyPrivacy | 6.143 | Giữ riêng bốn ngoại lệ DNS để tính loại trừ. |
| AdGuard DNS Filter | 8.078 | 201.843 rule suffix trước dedupe và giới hạn byte, sau khi loại một anchor bị `badfilter` hủy. |
| OISD Small | 7.348 | Dùng định dạng AdGuard để giữ nghĩa suffix. |
| HaGeZi PRO++ | 9.579 | Snapshot wildcard ở commit ghim. Mẫu mạnh dùng để khảo sát, cần rà false positive trước khi kích hoạt. |

## Bộ thử trang truyện và triển khai

`--preset light`, `balanced`, `aggressive` hoặc `vietnam-reading` chọn nguồn và ưu tiên trong [blocklist-presets.json](blocklist-presets.json). Balanced ưu tiên hai rule Việt Nam đã có bằng chứng, sau đó dùng đồng thuận giữa OISD, AdGuard DNS và ABPVN trong dung lượng TCI1. Aggressive dùng HaGeZi Pro++ và các nguồn khác theo thứ tự cấu hình. Các preset đều chịu cùng giới hạn byte và danh sách hostname bảo vệ.

```powershell
python -m scripts.blocklist_workflow build docs/blocklist-research-sources.json .local/balanced.tci --profile psram --preset balanced
```

Lần build dùng snapshot cục bộ có thể tái lập với `--snapshot-dir <thư-mục-SHA>`. Balanced 7.119 domain đã qua import, so query và reboot trên MASTER `0.3.0-dev.1`. Board sau phép thử chạy lại policy 6.005 domain đã lưu. [Thử nghiệm trên board](../reports/V030_LIVE_IMPLEMENTATION.md).

- Hai hostname trong [comic-staged.txt](../filters/custom/comic-staged.txt) có bằng chứng từ phiên trước. Một hostname phục vụ năm GIF quảng cáo, hostname kia phục vụ script popup/popunder. Việc chặn script không loại được overlay HTML. Bốn hostname còn lại không được thêm vào fixture. Trong LIVE RC.4, `bundlemoviepumice.com` cũng trả NXDOMAIN qua Hub trong khi router trả A dương. Vai trò tài nguyên của nó chưa xác minh. `gp.allooparmack.com` có NXDOMAIN ở Hub, NODATA ở router. `vinnyvower.cfd` có A ở cả hai, còn `heroes.kenningbuskinhaikun.cfd` có NODATA ở cả hai. [Kiểm tra LIVE](../reports/ADBLOCK_RELIABILITY_DIAGNOSIS.md).
- Test bằng profile trình duyệt riêng trên hai trang, giữ ảnh truyện, tìm kiếm, chuyển chương, CSS/JS và lazy-loading. Ghi nhận loại tài nguyên và hostname. Chưa có regression trình duyệt trên hai site trong phiên này.
- Tuỳ profile firmware, `.tci` giới hạn 32/64 KiB. Trong một phiên được duyệt, lưu policy và bản nhập TXT hiện hữu, kiểm `mode=firmware`, nhập trong dashboard **Danh sách chặn**, đối chiếu import count và truy vấn trước/sau, rồi rollback hoặc khôi phục policy theo kế hoạch. Nút rollback compact trỏ về TXT đã lưu. Khôi phục một TCI1 cũ cần chính artifact cũ. [Hướng dẫn rollback](ROLLBACK.md) · [Đo storage và OTA](BLOCKLIST_STORAGE.md).
