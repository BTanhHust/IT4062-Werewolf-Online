# Giao thức ứng dụng v0.2 – TCP và xác thực

## Kiến trúc
Client CLI C ↔ TCP ↔ server C. Trong mốc giao diện, browser giao tiếp với Python WebSocket gateway; gateway cấp một kết nối TCP riêng cho mỗi phiên trình duyệt. Server là nguồn trạng thái duy nhất.

## Framing
- TCP là luồng byte, không có sẵn ranh giới bản tin; mỗi yêu cầu là một dòng kết thúc bằng LF, chấp nhận CRLF.
- Tối đa 1024 byte payload mỗi yêu cầu, không tính ký tự kết thúc. Dữ liệu văn bản dự kiến mã hóa UTF-8; framing không xác thực Unicode.
- Cấm NUL, DEL, ký tự điều khiển ASCII (ngoại trừ TAB và CR ngay trước LF). Không dùng LF trong payload.
- Bộ đệm riêng mỗi kết nối xử lý dữ liệu chia nhỏ và nhiều dòng đến trong một recv. Yêu cầu lỗi framing nhận ERR BAD_FRAME và đóng kết nối sau phản hồi nếu có thể.
- Server phản hồi một dòng, tối đa 1056 byte kể cả ký tự kết thúc trong v0.2. Các phiên sau sẽ quy định giới hạn phù hợp cho snapshot và event.
- Ghép lệnh: chữ hoa, phân biệt chữ hoa/thường; cách đối số bằng dấu cách. Nội dung ECHO giữ nguyên phần sau dấu cách đầu tiên.
- Chỉ dùng mật khẩu thử nghiệm. TCP thuần chưa có mã hóa: hãy chạy trên localhost hoặc mạng demo riêng, không đưa cổng ra Internet.

## Các lệnh đã triển khai

| Yêu cầu | Phản hồi | Ý nghĩa |
|---|---|---|
| PING | OK PONG | Kiểm tra kết nối |
| ECHO hello | OK ECHO hello | Kiểm tra truyền/nhận |
| ECHO | OK ECHO | Echo trống |
| HELP | OK COMMANDS PING ECHO HELP QUIT REGISTER LOGIN LOGOUT WHOAMI ROOM_CREATE ROOM_JOIN ROOM_LEAVE ROOM_LIST ROOM_INFO ROOM_MODE READY UNREADY START ROLE STATE NIGHT_INFO RESULT WOLF_TARGET SEER_CHECK GUARD_TARGET WITCH_SAVE WITCH_POISON HUNTER_SHOT WITCH_INFO WOLF_TEAM VOTE CHAT CHAT_READ WOLF_CHAT WOLF_READ TIMER ROSTER REVEAL REMATCH | Liệt kê |
| QUIT | OK BYE | Đóng sau khi gửi phản hồi |
| Dòng trống | ERR EMPTY_COMMAND | Giữ kết nối |
| Lệnh không hỗ trợ | ERR UNKNOWN_COMMAND | Giữ kết nối |
| Frame không hợp lệ | ERR BAD_FRAME | Đóng kết nối |
| Hết slot | ERR SERVER_FULL | Best-effort rồi đóng |

## Xác thực (M2)

| Yêu cầu | Phản hồi thành công |
|---|---|
| REGISTER Alice DemoPass123! | OK REGISTERED Alice |
| LOGIN Alice DemoPass123! | OK LOGGED_IN Alice |
| WHOAMI | OK USER Alice |
| LOGOUT | OK LOGGED_OUT |

Tên tài khoản phân biệt hoa/thường, 3–24 ký tự ASCII gồm chữ, số, gạch dưới.
Mật khẩu 8–64 ký tự ASCII in được, không chứa khoảng trắng. REGISTER và LOGIN dùng đúng một dấu cách giữa các token. REGISTER không tự đăng nhập.
Chỉ một kết nối đăng nhập cùng tài khoản tại một thời điểm. LOGOUT hoặc đóng TCP sẽ giải phóng phiên; đăng xuất không xóa tài khoản.

| Lỗi | Ý nghĩa |
|---|---|
| ERR INVALID_ARGUMENTS | Sai số lượng đối số hoặc dấu cách |
| ERR INVALID_USERNAME | Tên tài khoản đăng ký không hợp lệ |
| ERR INVALID_PASSWORD | Mật khẩu đăng ký không hợp lệ |
| ERR USER_EXISTS | Tên đã đăng ký |
| ERR INVALID_CREDENTIALS | Đăng nhập sai hoặc không có tài khoản |
| ERR ALREADY_AUTHENTICATED | Kết nối đã đăng nhập |
| ERR ACCOUNT_IN_USE | Tài khoản có phiên đang hoạt động |
| ERR NOT_AUTHENTICATED | Chưa đăng nhập |
| ERR INTERNAL | Lỗi lưu trữ/xác thực nội bộ |

## Server I/O
- IPv4, mặc định 127.0.0.1:5555; port 0 dùng cho test tự động.
- Socket không chặn, poll(), tối đa 128 kết nối TCP sống; một slot riêng cho từng client.
- Hàng đợi gửi tối đa 32 KiB mỗi client, xử lý gửi thiếu byte. Client quá chậm khiến hàng đợi vượt giới hạn bị đóng thay vì cản các client khác.
- Không có nhiều thread ở mốc này. Client CLI tự poll cả stdin và socket.

## Lobby (M3)

Xem [ROOMS.md](ROOMS.md) cho định dạng lệnh, giới hạn phòng và phản hồi. START khởi động trận; ROLE và STATE xem thông tin riêng và công khai.

## Dự kiến mở rộng (chưa triển khai)
Lệnh HISTORY dự kiến bổ sung khi có lưu lịch sử trận. Server kiểm tra phiên, phòng, pha, vai trò và mục tiêu; sự kiện bất đồng bộ dùng tiền tố EVENT. Định dạng, mã lỗi, giới hạn và quyền từng lệnh sẽ được cập nhật trước khi bổ sung code.


## Ban đêm (M4.3)

Các mục tiêu là account ID trong STATE, không phải socket slot. Tất cả
lệnh dưới đây yêu cầu đăng nhập và đang ở phòng có trận.

| Lệnh | Phản hồi thành công |
|---|---|
| NIGHT_INFO | OK NIGHT_INFO ACTIONS/WITCH/HUNTER remaining_ms |
| RESULT | OK RESULT NONE/VILLAGE/WOLVES |
| WOLF_TEAM | OK WOLF_TEAM id ... (riêng Sói sống) |
| WOLF_TARGET id | OK SKILL_ACCEPTED |
| SEER_CHECK id | OK SEER WOLF hoặc OK SEER VILLAGE |
| GUARD_TARGET id | OK SKILL_ACCEPTED |
| WITCH_INFO | OK WITCH_INFO attack_id heal_available poison_available |
| WITCH_SAVE | OK SKILL_ACCEPTED |
| WITCH_POISON id | OK SKILL_ACCEPTED |
| HUNTER_SHOT id | OK SKILL_ACCEPTED |

attack_id=0 nghĩa là Sói không chọn được mục tiêu. Các bình available là
0/1 theo việc đã tiêu thụ từ các đêm trước; lựa chọn hiện tại giải quyết ở
hạn đêm. Trước hạn có thể thay đổi mục tiêu Sói, Bảo vệ, độc, Thợ săn;
Tiên tri chỉ được một lần soi, bình cứu không thể hủy. Server không phát
kết quả hành động riêng tư cho người khác. Các lỗi: WRONG_PHASE,
WRONG_STAGE, WRONG_ROLE, NOT_ALIVE, INVALID_TARGET, ALREADY_USED,
REPEAT_GUARD, OFFLINE, INVALID_ARGUMENTS. WOLF_TEAM và RESULT không
tiết lộ vai của người khác ngoài phe Sói.

## Thảo luận và kết quả (M4.4)

Tất cả lệnh yêu cầu phiên hợp lệ và tư cách thành viên phòng đang có trận.

| Lệnh | Phản hồi thành công |
|---|---|
| ROSTER | OK ROSTER id:username ... (kể cả người đã mất kết nối) |
| TIMER | OK TIMER phase remaining_ms |
| CHAT text | OK SENT seq |
| CHAT_READ after | OK MESSAGE seq round sender_id text hoặc OK EMPTY |
| WOLF_CHAT text | OK SENT seq |
| WOLF_READ after | OK MESSAGE seq round sender_id text hoặc OK EMPTY |
| VOTE id | OK VOTED |
| HUNTER_SHOT id | OK SKILL_ACCEPTED trong lượt bắn ban ngày hoặc ban đêm |
| REVEAL | OK REVEAL id:role ... khi GAME_OVER |
| REMATCH | OK LOBBY khi chủ phòng yêu cầu sau GAME_OVER |

Chat công khai chỉ gửi khi đang thảo luận, người chết vẫn đọc được.
Chỉ Sói còn sống đọc được kênh Sói và chỉ gửi được trong NIGHT.
Mỗi kênh mỗi phòng giữ 32 tin gần nhất, tối đa 240 byte mỗi tin.
Đọc từ 0, sau đó truyền số thứ tự của tin vừa nhận để lấy tin kế.
Nếu tin cũ bị ghi đè, server trả tin sớm nhất còn lại. Tách phản hồi
MESSAGE ở năm dấu cách đầu để giữ nguyên nội dung. REMATCH xóa tin,
vai và trạng thái sẵn sàng, client đặt lại cả hai con trỏ về 0.

VOTE yêu cầu người bỏ phiếu còn sống, chọn người khác còn sống trong trận.
Phiếu hợp lệ cuối cùng trước hạn được tính, kể cả khi người gửi rớt mạng.
TIMER báo thời gian còn lại của bước hiện tại. Trong NIGHT, dùng thêm
NIGHT_INFO để biết bước. Chế độ WW_DEMO_FAST=1 rút ngắn mỗi bước ban
ngày xuống 2 giây cho kiểm thử tự động.
