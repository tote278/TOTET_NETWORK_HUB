# Rollback firmware và policy

1. Trước lần cập nhật được duyệt, ghi lại version, profile, COM/chip/MAC, layout và digest. Lưu bản firmware cũ, TXT/TCI1 hiện hành và bản chụp rule, trạng thái AdBlock, upstream. Với policy API, phần `built_in` có thể chỉ là preview. Giữ artifact nhập gốc để khôi phục đủ danh sách.
2. Nếu thử compact thất bại, rollback compact về TXT trước đó trong dashboard trong phiên được duyệt. Muốn trở lại một compact cũ, nhập chính `.tci` đã lưu sau khi kiểm SHA-256. So sánh counts, policy và query đối chứng trước/sau.
3. Nếu dev build không đạt LIVE, dùng artifact RC.4 đúng profile và quy trình app-only được duyệt nếu bảng phân vùng khớp. Xác minh lại boot, STA, HTTP, DNS và NVS. [RC.4 N16R8](../artifacts/release/totet-0.2.2-rc.4-n16r8.zip) · [RC.4 base](../artifacts/release/totet-0.2.2-rc.4-base.zip).
4. Bản backup Flash gốc 16 MiB là đường khôi phục cuối cho đúng board. Bản này có thể chứa credential. Giữ dưới `.local`, xác minh SHA cục bộ, không đưa vào ZIP, Git, GitHub hoặc báo cáo chi tiết. Restore toàn Flash và đổi partition cần phê duyệt riêng. [Bằng chứng phần cứng](../reports/HARDWARE_VALIDATION.md).
