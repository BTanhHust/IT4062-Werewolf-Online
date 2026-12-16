# Phạm vi đề tài Ma Sói trực tuyến

## Thông tin
- IT4062 – Thực hành Lập trình mạng; lớp 171151, sáng thứ Ba.
- Nhóm 17, 1 thành viên.
- Giảng viên đã đồng ý cho thực hiện đề tài qua email ngày 16/12/2026.
- Các mục dưới đây là đặc tả triển khai dự kiến; không phải thang điểm chính thức của giảng viên.

## Yêu cầu sản phẩm
- Đăng ký, đăng nhập, đăng xuất, quản lý phiên.
- Tạo/tham gia/rời phòng; danh sách phòng và người chơi; sẵn sàng, bắt đầu.
- Phân vai ngẫu nhiên, giữ bí mật vai trò theo quyền.
- Giai đoạn ban đêm và ban ngày; kỹ năng, thảo luận, bỏ phiếu và loại người chơi.
- Xác định phe thắng, thông báo kết quả, lưu lịch sử và ghi log.
- Giao diện web cho người chơi.

## MVP đề xuất
- 6–12 người/phòng, hỗ trợ nhiều phòng đồng thời.
- 4 vai trò: Dân làng, Ma Sói, Tiên tri, Bảo vệ.
- Luật cụ thể về số lượng vai, thời hạn, bỏ phiếu hòa và mất kết nối cần chốt trước khi code engine.
- Server C giữ trạng thái duy nhất; client không được tự quyết định kết quả hay xem dữ liệu vai trò trái phép.
- Giao thức TCP phải tách được thông điệp bị phân mảnh hoặc dính nhiều thông điệp.
- Server xử lý nhiều kết nối bằng poll() (phương án dự kiến).
- CLI để kiểm thử trực tiếp; Python gateway chỉ chuyển tiếp WebSocket–TCP.
- Khuyến nghị có chế độ demo rút ngắn thời gian trong môi trường thử nghiệm.

## Nâng cao nếu còn thời gian
- Phù thủy, Thợ săn.
- Chat riêng phe Sói; bot kiểm thử/demo; kết nối lại; xếp hạng.
- Không ưu tiên hiệu ứng đồ họa trước khi gameplay và kiểm thử ổn định.

## Yêu cầu học phần
- Repository Public, chức năng đúng đề tài.
- Unit Test coverage > 90% và bài Load Test; ghi rõ phạm vi và cách đo.
- Ít nhất 5 commit/tuần, cách nhau ít nhất 30 phút; commit phản ánh công việc thực tế.
- Nộp báo cáo, slide, mã nguồn; link Drive cập nhật vào Google Sheets.
- Bảo vệ 20 phút: 10 phút trình bày, 5 phút demo, 5 phút Q&A.
