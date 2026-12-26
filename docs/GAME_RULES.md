# Luật Ma Sói Online – đặc tả MVP

Đây là lựa chọn thiết kế đề xuất cho nhóm 17, chưa phải lời khẳng định mọi tính năng đã hoàn thiện. Mục tiêu là game có thể chơi, dễ kiểm thử, không thêm vai phức tạp trước hạn.

## Phòng chơi
- Chế độ 1 sói: 6–8 người; chế độ 2 sói: 8–12 người; chế độ 3 sói: 10–12 người. Hai chế độ sau là cấu hình tạm, cần cân bằng qua chơi thử. Một tài khoản chỉ tham gia một phòng tại cùng thời điểm.
- Có chủ phòng. Chỉ chủ phòng bắt đầu khi đủ người và tất cả đều Ready.
- Khi chủ phòng rời trước khi bắt đầu, chuyển quyền cho thành viên vào sớm nhất còn lại; phòng rỗng bị xóa.
- Mỗi trận dùng ID người chơi ổn định. Khi đang chơi, không cho người mới tham gia.
- Phiên đầu: mất kết nối giữa trận đánh dấu người đó offline, bỏ lượt khi quá hạn; không cho đổi sang người chơi khác. Sau trận giải phóng slot. Tái kết nối là mở rộng.

## Vai trò
| Người chơi | Sói | Tiên tri | Phù thủy | Thợ săn | Bảo vệ | Dân làng |
|---|---:|---:|---:|---:|---:|---:|
| 6–8 (mode 1) | 1 | 1 | 1 | 1 | 1 | N-5 |
| 8–12 (mode 2) | 2 | 1 | 1 | 1 | 1 | N-6 |
| 10–12 (mode 3) | 3 | 1 | 1 | 1 | 1 | N-7 |

Server trộn và chia vai ngẫu nhiên. Mỗi người chỉ được nhận vai của mình; Sói biết danh sách đồng đội. Không broadcast vai trò bí mật, hành động đêm hay kết quả Tiên tri cho người ngoài phe/đối tượng tương ứng.

## Máy trạng thái
LOBBY → NIGHT → DAY_DISCUSSION → DAY_VOTE → [DAY_HUNTER nếu cần] → NIGHT (lặp) hoặc GAME_OVER.

### NIGHT
- Sói sống bỏ phiếu chọn một người còn sống bên ngoài phe Sói. Mục tiêu duy nhất có số phiếu cao nhất bị tấn công; hòa hoặc không có phiếu hợp lệ thì không tấn công.
- Tiên tri sống chọn một người còn sống khác mình, được nhận thông tin có thuộc phe Sói hay không. Kết quả riêng tư.
- Bảo vệ sống chọn một người còn sống, được phép bảo vệ bản thân; không bảo vệ cùng mục tiêu hai đêm liên tiếp.
- Tất cả hành động lưu theo account ID, hợp lệ trong giai đoạn tương ứng; Sói, Bảo vệ, bình độc và Thợ săn có thể đổi mục tiêu trước hạn. Tiên tri chỉ soi một lần mỗi đêm.
- Server khóa phiếu Sói trước khi Phù thủy thao tác; áp dụng cứu, bảo vệ, tấn công và độc đồng thời. Cứu hoặc bảo vệ chặn đòn Sói, không chặn độc. Thợ săn bị Sói loại (không trúng độc) và còn kết nối có lượt bắn trước khi tính kết quả.
- Kiểm tra thắng/thua ngay sau giải quyết đêm. Nếu chưa kết thúc mới sang ngày.

### DAY_DISCUSSION
- Người còn sống nhắn tin công khai trong phạm vi phòng. Người đã chết chỉ được quan sát (không chat với người sống và không hành động).
- Khi hết giờ, server chuyển sang DAY_VOTE.

### DAY_VOTE
- Mỗi người còn sống có một phiếu chọn người còn sống khác mình; được đổi phiếu cho tới hạn.
- Người duy nhất có số phiếu cao nhất bị loại. Hòa hoặc không có phiếu hợp lệ thì không loại ai.
- Kiểm tra thắng/thua, nếu chưa kết thúc thì sang Night tiếp theo.
- Cân nhắc giới hạn số vòng sau khi thử gameplay; không đưa vào bản MVP nếu chưa cần.

## Điều kiện kết thúc
- Dân làng thắng khi không còn Sói sống.
- Sói thắng khi số Sói sống lớn hơn hoặc bằng số người sống thuộc phe Dân.
- Server quyết định kết quả. Thành viên lấy kết quả bằng RESULT.
- Sau GAME_OVER mới công khai đầy đủ vai trò bằng REVEAL. Lưu lịch sử là mốc sau.

## Đồng hồ
Night mặc định gồm 30s hành động, 15s Phù thủy, thêm 15s nếu Thợ săn có lượt. Discussion 90s, Vote 30s, DAY_HUNTER 15s khi cần. WW_DEMO_FAST=1 dùng thời gian 2,5/2/2s cho kiểm thử tự động. Hạn và chuyển pha do server kiểm soát, không phụ thuộc đồng hồ của trình duyệt.

## Kiểm thử bắt buộc khi viết engine
- Phân vai đúng số lượng cho 6–12 người.
- Chặn người chết, sai vai, sai pha, mục tiêu không hợp lệ và người ngoài phòng.
- Đổi phiếu, hòa phiếu, hết giờ, bảo vệ thành công/thất bại, hạn chế bảo vệ liên tiếp.
- Kiểm tra chiến thắng sau đêm và ngày, không lộ dữ liệu bí mật.
- Hai phòng đồng thời không trộn lẫn tài khoản, phiếu hoặc sự kiện.

Phù thủy và Thợ săn đã có kỹ năng ban đêm. Phù thủy có thể dùng cả bình cứu và bình độc trong cùng một đêm, mỗi bình chỉ dùng một lần mỗi trận. Thợ săn bị độc không được bắn; khi bị treo cổ và còn kết nối được bắn trước lúc xác định phe thắng. Xếp hạng, reconnect và bot là mở rộng.
