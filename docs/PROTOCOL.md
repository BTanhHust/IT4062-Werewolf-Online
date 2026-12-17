# Giao thức ứng dụng v0.1 – lớp truyền tải

## Kiến trúc
Client CLI C ↔ TCP ↔ server C. Trong mốc giao diện, browser giao tiếp với Python WebSocket gateway; gateway cấp một kết nối TCP riêng cho mỗi phiên trình duyệt. Server là nguồn trạng thái duy nhất.

## Framing
- TCP là luồng byte, không có sẵn ranh giới bản tin; mỗi yêu cầu là một dòng kết thúc bằng LF, chấp nhận CRLF.
- Tối đa 1024 byte payload mỗi yêu cầu, không tính ký tự kết thúc. Dữ liệu văn bản dự kiến mã hóa UTF-8; framing không xác thực Unicode.
- Cấm NUL, DEL, ký tự điều khiển ASCII (ngoại trừ TAB và CR ngay trước LF). Không dùng LF trong payload.
- Bộ đệm riêng mỗi kết nối xử lý dữ liệu chia nhỏ và nhiều dòng đến trong một recv. Yêu cầu lỗi framing nhận ERR BAD_FRAME và đóng kết nối sau phản hồi nếu có thể.
- Server phản hồi một dòng, tối đa 1056 byte kể cả ký tự kết thúc trong v0.1. Các phiên sau sẽ quy định giới hạn phù hợp cho snapshot và event.
- Ghép lệnh: chữ hoa, phân biệt chữ hoa/thường; cách đối số bằng dấu cách. Nội dung ECHO giữ nguyên phần sau dấu cách đầu tiên.
- Không dùng password thật ở giai đoạn này. TCP thuần chưa có mã hóa; demo trên localhost/LAN được phép, không đưa cổng ra Internet.

## Các lệnh đã triển khai

| Yêu cầu | Phản hồi | Ý nghĩa |
|---|---|---|
| PING | OK PONG | Kiểm tra kết nối |
| ECHO hello | OK ECHO hello | Kiểm tra truyền/nhận |
| ECHO | OK ECHO | Echo trống |
| HELP | OK COMMANDS PING ECHO HELP QUIT | Liệt kê |
| QUIT | OK BYE | Đóng sau khi gửi phản hồi |
| Dòng trống | ERR EMPTY_COMMAND | Giữ kết nối |
| Lệnh không hỗ trợ | ERR UNKNOWN_COMMAND | Giữ kết nối |
| Frame không hợp lệ | ERR BAD_FRAME | Đóng kết nối |
| Hết slot | ERR SERVER_FULL | Best-effort rồi đóng |

## Server I/O
- IPv4, mặc định 127.0.0.1:5555; port 0 dùng cho test tự động.
- Socket không chặn, poll(), tối đa 128 kết nối TCP sống; một slot riêng cho từng client.
- Hàng đợi gửi tối đa 32 KiB mỗi client, xử lý gửi thiếu byte. Client quá chậm khiến hàng đợi vượt giới hạn bị đóng thay vì cản các client khác.
- Không có nhiều thread ở mốc này. Client CLI tự poll cả stdin và socket.

## Dự kiến mở rộng (chưa triển khai)
Các lệnh nghiệp vụ sẽ được bổ sung ở mốc tương ứng: REGISTER, LOGIN, LOGOUT, ROOM_CREATE, ROOM_JOIN, ROOM_LEAVE, ROOM_LIST, READY, START, CHAT, WOLF_CHAT, SKILL, VOTE, STATE, HISTORY. Server kiểm tra phiên, phòng, pha, vai trò và mục tiêu; sự kiện bất đồng bộ dùng tiền tố EVENT. Định dạng, mã lỗi, giới hạn và quyền từng lệnh sẽ được cập nhật trước khi bổ sung code.
