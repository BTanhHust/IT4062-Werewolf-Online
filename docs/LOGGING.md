# M8 · Nhật ký máy chủ

Từ thư mục dự án, chạy máy chủ bằng lệnh sau.

~~~bash
make && ./bin/werewolf_server
~~~

Trong terminal khác, chạy lệnh sau để theo dõi trực tiếp.

~~~bash
tail -n 15 -F runtime/server.log
~~~

Mở web qua gateway, đăng nhập, tạo phòng, bắt đầu chơi rồi đóng tab.
Tìm dòng DISCONNECT của cùng mã kết nối. Khi mở tab khác và đăng nhập lại,
máy chủ cấp mã kết nối mới. Việc đăng nhập lại chưa khôi phục ghế cũ trong trận.

## Ý nghĩa

- Mốc thời gian ISO 8601 theo UTC. Cộng 7 giờ để quy đổi sang giờ Việt Nam.
- pid phân biệt các tiến trình. conn tăng dần trong mỗi lần chạy server.
  uid và room là mã tài khoản và phòng. Giá trị 0 biểu thị chưa có hoặc không áp dụng.
- SERVER_START, CONNECT, COMMAND, REJECT, PHASE, GAME_OVER, DISCONNECT và SERVER_STOP
  mô tả vòng đời server và trận đấu. PHASE bao gồm cả lượt tự chuyển khi hết giờ.
- COMMAND ghép lệnh nhận và trạng thái phản hồi vào một dòng, trước khi đưa vào hàng đợi TCP.
  OK nghĩa là server đã xử lý, không đảm bảo trình duyệt đã nhận.
- EOF là đầu bên kia đóng chiều gửi, QUIT là rời theo giao thức, SHUTDOWN là dừng server.
  READ_ERROR, WRITE_ERROR, POLL_ERROR, HANGUP, BAD_FRAME và TX_FULL giúp phân loại lỗi.
  Khi đi qua gateway, server chỉ quan sát trực tiếp kết nối TCP với gateway.
- Kỹ năng và kênh riêng được ghi chung là PRIVATE. Không lưu đối số, tên đăng nhập,
  mật khẩu, nội dung chat, mục tiêu bỏ phiếu, lá bài hoặc nội dung phản hồi.
  Không đưa log thật lên GitHub vì mã tài khoản và thời điểm chơi vẫn có thể nhận diện người chơi.

## Lưu trữ và kiểm thử

Log được ghi nối tiếp và flush sau mỗi dòng. Mặc định dùng runtime/server.log với
database chuẩn. Khi truyền đường dẫn database riêng, đặt WW_LOG_FILE để bật log.
Đặt WW_LOG_FILE thành chuỗi rỗng để tắt. Chọn một tệp log riêng, khác database.
Nếu không mở được tệp thì khởi động thất bại. Nếu ghi lỗi giữa ván, server cảnh báo
một lần trên stderr, tắt ghi log và vẫn phục vụ người chơi. Log chưa tự xoay vòng.
Dừng server trước khi lưu trữ log cũ. Thư mục runtime và tệp .log được Git bỏ qua.

~~~bash
make test && make coverage
python3 tests/integration/test_audit.py
~~~

Kiểm thử bao gồm đăng nhập lại sau EOF, dòng lỗi, xử lý ghi thất bại trên Linux
và kiểm tra dữ liệu riêng tư không xuất hiện trong log.
