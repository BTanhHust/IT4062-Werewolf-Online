# M7.1 · Chơi một mình

Chạy server C đã biên dịch lại và gateway M5 như trong [hướng dẫn web](WEB.md).
Đăng nhập một lần tại http://127.0.0.1:8080/, chọn chế độ trong mục
**Chơi với bot**, bấm **Chơi với bot** để vào phòng chờ.
Trong **Vai của bạn**, chọn vai muốn tập hoặc để **Ngẫu nhiên**, rồi bấm **Bắt đầu ván**.
Phòng tập luôn riêng tư. Rời phòng, đăng xuất hoặc đóng tab sẽ giải phóng phòng.

| Chế độ | Tổng số ghế | Số bot | Dân làng thường |
|---|---:|---:|---:|
| 1 Sói | 6 | 5 | 1 |
| 2 Sói | 8 | 7 | 2 |
| 3 Sói | 10 | 9 | 3 |

Mỗi ván có một Tiên tri, Phù thủy, Bảo vệ và Thợ săn.
Bạn có thể nhận bất kỳ vai nào trong bộ bài. Nhấn vào lá bài để xem vai.
Bot có tên kết thúc bằng `.bot`. Trong phòng chờ, tất cả ghế đã sẵn sàng.
Đổi chế độ sẽ thay đổi số bot. Chơi lại sẽ chia bài mới khi nhấn Bắt đầu ván.

## Điều khiển

- Ban đêm, chọn tên ở đầu bàn hoặc nhấn vào một ghế, rồi bấm nút hành động
  có tên mục tiêu để xác nhận. Nếu bạn là Sói,
  những Sói máy còn sống sẽ theo mục tiêu hợp lệ cuối cùng bạn chọn.
- Tiên tri bấm **Soi** ở bước đầu của đêm, trước khi sang lượt Phù thủy.
  Kết quả hiện riêng ngay khi server xác nhận. Úp thẻ để ẩn kết quả,
  lật thẻ để xem lại. Mỗi đêm chỉ soi được một lần.
- Bảo vệ không được chọn cùng một người trong hai đêm liên tiếp. Phù thủy
  chờ đến lượt riêng để dùng bình. Thợ săn chỉ được bắn khi luật cho phép.
- Ban ngày, chọn một ghế rồi bấm **Nêu nghi vấn**. Bạn cũng có thể
  gõ tin nhắn có chứa tên như `@An.bot`. Bot tính một lượt nêu tên gần nhất
  cho mỗi người trong vòng thảo luận, tối đa 32 tin gần nhất.
  Nêu nghi vấn chưa được tính là phiếu.
- Bấm **Mở bỏ phiếu** sau thảo luận. Khi còn sống, chọn người rồi bấm
  **Bỏ phiếu loại**. Kiểm tra tên trên phiếu và số người đã bỏ phiếu.
  Chọn người khác và bấm **Đổi phiếu** nếu muốn. Bấm **Chốt phiếu**
  để xem số phiếu theo từng người. Nếu hòa ở vị trí đầu, không ai bị loại.
- Trên web, **Chuyển lượt thủ công** mặc định bật khi chơi với bot. Ván chờ
  bạn bấm nút chuyển bước, kể cả sau khi bạn bị loại. Nếu bỏ chọn trước
  khi bắt đầu, server tự chuyển bước khi hết giờ.
  Giới hạn mặc định của phòng tập là 20 giây hành động, 15 giây Phù thủy,
  15 giây Thợ săn, 25 giây thảo luận và 15 giây bỏ phiếu.
- Sau ván, xem kết quả và các vai, rồi bấm **Chơi lại** để về phòng chờ.
  Không tải lại trang giữa ván vì kết nối sẽ đóng.

## Cách triển khai

Một tab dùng một WebSocket qua gateway tới một phiên TCP. Server C quản lý
ghế ảo trong phòng, không thêm bản ghi bot vào SQLite. `ww_room.count` đếm
phiên thật. Danh sách trong trận còn chứa các ID ảo chỉ có nghĩa trong phòng.
Bộ đếm thời gian và tín hiệu chuyển bước cùng đi qua hàm `advance`.
`ww_bots_enter` xử lý đúng một lần khi bắt đầu từng bước. Bot không cần
luồng riêng và không gửi yêu cầu vòng lặp về chính server.

Bot dùng luật và lựa chọn có trọng số. Các hành động đi qua
`ww_game_skill` và `ww_game_vote`. Bot Sói biết đồng đội, không cắn nhau.
Tiên tri ưu tiên soi người mới và ghi nhớ kết quả. Bảo vệ tránh lặp mục tiêu.
Phù thủy cứu nạn nhân khi còn bình, cân nhắc độc từ đêm thứ hai theo nghi vấn.
Thợ săn được bắn khi luật cho phép. Lời thoại theo mẫu, không phân tích tự do
nội dung chat. Số lượng bot không được tính như số kết nối khi kiểm thử tải.

## Giao thức

| Lệnh | Tác dụng |
|---|---|
| `SOLO 1`, `SOLO 2`, `SOLO 3` | Tạo phòng tập cho tài khoản đã đăng nhập, trả về `OK ROOM id`. |
| `ROOM_MODE n` | Thay chế độ trước khi bắt đầu. |
| `SOLO_ROLE role` | Chọn NONE (ngẫu nhiên), WOLF, SEER, GUARD, WITCH, HUNTER hoặc VILLAGER trước khi bắt đầu phòng tập. |
| `SOLO_CLOCK MANUAL`, `SOLO_CLOCK AUTO` | Chờ lệnh chuyển bước hoặc dùng đồng hồ, chỉ trong phòng chờ solo. |
| `START` | Khởi động ván. |
| `SOLO_NEXT 1-ACTIONS` | Chốt bước hành động đêm 1 và trả về `OK ADVANCED`. |
| `BALLOT` | Xem tiến độ bỏ phiếu và kết quả lần chốt gần nhất trong cả hai loại phòng. |
| `REMATCH` | Sau GAME_OVER, xóa chat, bộ nhớ bot và các vai cũ. |

`OK BALLOT cast eligible mine day out [id:count ...]` trả số người đã bầu,
số người có quyền bỏ phiếu và ID người mình chọn. Ba trường này bằng 0 ngoài lượt
bỏ phiếu. Các trường còn lại ghi ngày đã chốt gần nhất, ID người bị loại
(0 nếu không có) và tổng phiếu cho từng người nhận phiếu. Server không
gửi lựa chọn cá nhân của người khác.

Cú pháp chuyển bước là `SOLO_NEXT round-step`. Lấy vòng từ STATE và bước từ
NIGHT_INFO vào ban đêm, hoặc tên giai đoạn từ STATE ban ngày.
Sai vòng hoặc bước trả về `ERR WRONG_STAGE`. Phòng nhiều người trả về
`ERR SOLO_ONLY`. Phòng tập không xuất hiện trong ROOM_LIST và không thể
tham gia qua ROOM_JOIN.

## Kiểm thử

```bash
make test && make coverage && make gateway-test
python3 tests/web/test_web.py
```

Chạy riêng `python3 tests/web/test_web.py WebTests.test_solo` sau khi build
để thử các chế độ qua gateway với một người chơi và một phiên bên ngoài
kiểm tra tính riêng tư. Bài này tạo cổng và cơ sở dữ liệu tạm.
