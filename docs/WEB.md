# M6 · Làng Trăng Đỏ

Máy chủ C giữ luật, kiểm tra quyền và tính thời gian. Mỗi tab mở một
WebSocket riêng qua gateway M5. Giao diện hỏi trạng thái mỗi giây, dùng
mã tài khoản dạng chuỗi và chỉ yêu cầu REVEAL khi STATE báo GAME_OVER.
Hình nền và sáu chân dung được tạo riêng cho dự án, lưu trong web/assets/images.
Không cần máy chủ ảnh, CDN hoặc bước build JavaScript.

## Chạy trên WSL

1. Mở hai terminal tại thư mục gốc của dự án.
2. Terminal thứ nhất chạy `make && ./bin/werewolf_server`.
3. Terminal thứ hai chạy `make gateway`.
4. Trên Windows, mở http://127.0.0.1:8080/ để chơi.
   http://127.0.0.1:8080/check chỉ dùng để kiểm tra kết nối.
   Nếu hai tiến trình đã chạy, chỉ cần mở trang chủ và nhấn Ctrl+Shift+R.

Gateway M5 dùng HTTP trên máy cục bộ. Chỉ dùng mật khẩu thử nghiệm.
Giữ tab mở trong suốt ván. Tải lại trang hoặc mất kết nối làm mất phiên.
Bản này chưa hỗ trợ quay lại trận đang chơi.

## Chạy thử với sáu tab

- Đăng ký sáu tài khoản khác nhau. Tên dài 3–24 ký tự chữ ASCII, số hoặc
  dấu gạch dưới. Mật khẩu dài 8–64 ký tự ASCII in được, không có khoảng trắng.
- Tài khoản đầu tạo phòng 1 Sói. Năm tài khoản còn lại tham gia.
  Chọn Sẵn sàng ở cả sáu tab sau khi mọi người đã vào phòng.
  Thay đổi thành viên hay chế độ sẽ đặt lại trạng thái sẵn sàng.
- Chủ phòng chọn Bắt đầu ván. Bấm thẻ úp để xem vai. Khi có lượt,
  chọn người trên bàn rồi bấm nút hành động để xác nhận. Kênh Bầy Sói
  chỉ dành cho Sói còn sống. Phù thủy có thể dùng cả hai bình cùng đêm.
- Ban ngày, nhắn tin khi thảo luận. Đến lượt bỏ phiếu, chọn một người
  rồi xác nhận. Phiếu gửi thành công cuối cùng trước hạn có hiệu lực.
- Hết ván, xem vai từng người. Chủ phòng chọn Chơi lại để cả nhóm
  trở về phòng chờ và sẵn sàng lại.
- Có thể chọn phòng 2 Sói cho 8–12 người hoặc 3 Sói cho 10–12 người.

## Kiểm tra

```bash
make gateway-test
python3 tests/web/test_web.py
```

Bài kiểm thử Python chạy server C với cơ sở dữ liệu tạm, cổng ngẫu nhiên
và đồng hồ nhanh. Nó kiểm tra tài nguyên web và một ván qua sáu WebSocket.
Để kiểm tra thêm các hàm JavaScript, nếu có Node.js 22.7+ chạy
`node --test tests/web/client.test.mjs`. Không cần Node.js để chơi.
Các bài này không đo độ phủ của giao diện và không thay cho bài kiểm thử tải.
