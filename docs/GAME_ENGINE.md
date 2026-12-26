# M4.1 – Mô hình dữ liệu trận đấu

Mốc này xây dựng module C độc lập với TCP: cấu hình số lượng vai, danh sách
người tham gia theo account ID ổn định, pha và trạng thái sống/kết nối. Chưa
xáo vai ngẫu nhiên hoặc tích hợp START. Không thay đổi giao thức mạng M3.

## Phân bổ vai

| Chế độ | Số người | Sói | Tiên tri | Phù thủy | Thợ săn | Bảo vệ | Dân làng |
|---|---|---|---|---|---|---|---|
| 1 | 6–8 | 1 | 1 | 1 | 1 | 1 | N-5 |
| 2 | 8–12 | 2 | 1 | 1 | 1 | 1 | N-6 |
| 3 | 10–12 | 3 | 1 | 1 | 1 | 1 | N-7 |

Giới hạn khớp lobby M3. Chế độ 1 theo yêu cầu đã chốt, chế độ 2 và 3 là
cấu hình tạm để kiểm thử, cần cân bằng qua trận thực tế.

## Cấu trúc

- `game.h`: enum vai trò, pha, kết quả và cấu trúc trận/người chơi.
- `game.c`: validate mode, tính phân bổ vai, tạo roster, tìm người theo ID.
- `test_game.c`: kiểm thử số lượng theo tất cả mode; lỗi input; ID trùng;
  độc lập giữa hai trận; mapping enum; dữ liệu cũ không bị đổi nếu tạo lỗi.

M4.2 đã phân vai ngẫu nhiên và tích hợp lệnh START. M4.3 sẽ triển khai
timer và chuyển pha. Các vai có per-role skill được bổ sung ở mốc sau.


## M4.2 – Bắt đầu trận

- Server xáo danh sách vai bằng Fisher–Yates, sử dụng OpenSSL RAND_bytes
  và rejection sampling để không lệch phân bố.
- START chỉ thành công nếu chủ phòng, đủ người và tất cả đã Ready.
- ROLE: trả về OK ROLE <role> cho chính tài khoản yêu cầu.
- STATE: OK STATE <room_id> <phase> <round> <account_id>:<alive>:<connected> ...
  không chứa vai trò.
- Trận khởi đầu ở NIGHT, vòng 1. Chưa có hành động vai, timer, chuyển pha,
  bỏ phiếu hay tính thắng thua. Mất kết nối đánh dấu connected=0, không
  tự động loại khỏi trận. Máy khách hiện lấy trạng thái bằng lệnh truy vấn.
- Test unit kiểm tra phân bổ, lỗi RNG, khởi động lại, ngắt kết nối;
  test TCP kiểm tra sáu người, cách ly vai, người ngoài và mất kết nối.


## M4.3 – Hành động ban đêm và giải quyết đêm

- Trình tự ACTIONS (30 giây) → WITCH (15 giây) → HUNTER (15 giây nếu
  Thợ săn bị Sói loại và còn kết nối) → DAY_DISCUSSION hoặc GAME_OVER.
- Đồng hồ monotonic phía server; poll() kiểm tra định kỳ, kể cả khi không
  có TCP request. Mỗi phòng có deadline riêng. WW_DEMO_FAST=1 là chế độ
  kiểm thử tự động với 2,5/2/2 giây, không phải thời gian chơi thông thường.
- Sói có một phiếu mỗi người; chỉ chọn người sống ngoài phe, hòa không
  tấn công. Đồng đội được truy vấn riêng bằng WOLF_TEAM.
- Tiên tri soi một lần/đêm, riêng tư chỉ nhận WOLF hoặc VILLAGE.
- Bảo vệ có thể chọn bản thân; không bảo vệ một người hai đêm liên tiếp.
- Phù thủy thấy mục tiêu tấn công đã khóa; có thể cứu người đó (kể cả
  bản thân) và dùng độc vào người sống khác mình. Mỗi bình một lần/trận.
  Bảo vệ hoặc cứu đều vô hiệu hóa đòn Sói, không vô hiệu hóa độc.
  Cả hai bình có thể dùng trong cùng một đêm.
- Thợ săn bị Sói loại có lượt bắn một người sống; nếu bị độc hoặc đã
  offline khi bị loại thì không có lượt bắn. Không thắng/thua trước khi
  lượt bắn hoàn thành. Lượt bắn do hết giờ giải quyết.
- Phiếu/hành động đã được chấp nhận không bị xóa khi mất kết nối;
  không có hành động mới từ phiên offline. Hết giờ bỏ qua người không
  hành động. Không có reconnect.
- Khi còn 0 Sói, Dân thắng; khi số Sói >= số Dân còn sống, Sói thắng.
  Nếu chưa thắng/thua, trận chuyển sang DAY_DISCUSSION.

Tham khảo lệnh và phản hồi trong PROTOCOL.md.

## M4.4 – Thảo luận, bỏ phiếu và chơi lại

- Server giữ đồng hồ từng phòng. Hết 90 giây thảo luận, người còn sống
  có 30 giây bỏ phiếu. Mỗi tài khoản giữ một lựa chọn và được đổi trước hạn.
  Hòa phiếu cao nhất hoặc không có phiếu thì không ai bị loại.
- Thợ săn còn kết nối bị treo cổ được bắn trong 15 giây ở DAY_HUNTER.
  Hết giờ không chọn thì bỏ lượt. Sau đó server kiểm tra kết quả.
- Nếu chưa có phe thắng, server xóa phiếu và hành động của vòng cũ,
  tăng số vòng và chuyển sang NIGHT. Bình đã dùng và mục tiêu bảo vệ
  đêm trước được giữ đúng theo luật.
- Mỗi phòng lưu hai hàng đợi chat riêng. Client chủ động đọc tin nhắn.
  Kết quả và vai chỉ được công bố đầy đủ ở GAME_OVER. Chủ phòng có thể
  dùng REMATCH để quay lại lobby với những người còn kết nối.
- Chưa lưu lịch sử trận vào SQLite. Dữ liệu trận và chat chỉ tồn tại
  đến khi phòng bị giải phóng, REMATCH hoặc tắt server.
