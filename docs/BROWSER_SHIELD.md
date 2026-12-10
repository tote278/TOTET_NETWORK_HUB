# TOTET Browser Shield cho Chromium

Giải nén [gói unpacked](../artifacts/release/totet-browser-shield-0.3.0-unpacked.zip), hoặc chọn trực tiếp thư mục `browser_extension` trong dự án. Mở một profile riêng. Chrome dùng `chrome://extensions/`, Edge dùng `edge://extensions/`, Cốc Cốc dùng `chrome://extensions/` hoặc trang **Extensions**. Bật **Developer mode**, chọn **Load unpacked**, rồi trỏ tới thư mục có `manifest.json`. [Hướng dẫn Chrome](https://developer.chrome.com/docs/extensions/get-started/tutorial/hello-world).

Popup điều khiển từng site, có pause như whitelist, Reading Shield, chọn phần tử cần ẩn và hủy các mục đã chọn. Mở **Rule ABPVN và rule riêng** để dán hoặc nhập TXT, sau đó chọn **Áp dụng rule**. Parser `filters.mjs` nhận tập con `||host^`, URL prefix có host, `@@`, `domain=`, `third-party`, một số loại tài nguyên, `##` và `#@#`. Báo số dòng bỏ qua. Scriptlet, redirect, CSS tùy ý và các chế độ nâng cao ngoài tập con này chưa hỗ trợ. DNR và cosmetic chỉ có phạm vi hai site, dữ liệu giữ trong profile hiện dùng. [Chrome DNR API](https://developer.chrome.com/docs/extensions/reference/api/declarativeNetRequest).

Reading Shield ẩn dấu hiệu quảng cáo đã định danh. Bộ chọn bảo vệ ảnh, video, nội dung bài đọc và vùng điều hướng. Rule mạng mặc định chặn GIF từ `assets.yougetwhatyoupayfor.net` và script/frame/popup tới `mplmncb.com` trong trang đọc được hỗ trợ. Nếu gặp URL phụ thuộc chưa có bằng chứng, giữ rule ở chế độ thử trước khi dùng rộng.

```powershell
node --test tests/browser_shield.test.mjs
node tests/browser_shield_smoke.mjs
node tests/browser_shield_smoke.mjs --live-readers
node tests/browser_shield_smoke.mjs --live-readers --without-shield
```

Fixture Edge cô lập xác minh DNR, chuyển chương và ảnh lazy trên cả hai host mô phỏng. Hai chương thực của `truyenqqko.com` tải thêm ảnh khi cuộn. Hai chương `goctruyentranhvui41.com` mở được nhưng ảnh nội dung chưa qua phép thử khách vãng lai, kể cả ở đối chứng tắt extension. Audit thực dùng giới hạn hostname và không đăng nhập. Phiên kiểm thử chưa cài vào profile chính của người dùng.

## Thêm website trong 0.3.1

Mở site rồi chọn **Bật bộ lọc cho website này**. Chromium xin quyền đúng domain và các subdomain. Website bổ sung nhận rules người dùng đã nhập, có cosmetic, ngoại lệ và nút tạm dừng. Các rule tích hợp dành cho hai trang truyện và Reading Shield vẫn dùng đúng phạm vi cũ. Có thể thu hồi quyền site trong trình quản lý extension. Phiên bản 0.3.1 đã chạy Edge và Cốc Cốc trên profile riêng. Với Chrome branded dùng **Load unpacked** trong giao diện vì switch tự động đã bị gỡ. [Gói 0.3.1](../artifacts/release/totet-browser-shield-0.3.1-unpacked.zip) · [Thay đổi Chrome](https://groups.google.com/a/chromium.org/g/chromium-extensions/c/1-g8EFx2BBY/m/S0ET5wPjCAAJ).
