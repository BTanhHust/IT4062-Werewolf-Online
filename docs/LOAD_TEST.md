# M9 · Kiểm thử tải Ma Sói Online

## Chạy lại trên Ubuntu hoặc WSL

Từ gốc dự án đã cài trình biên dịch C, SQLite, OpenSSL và python3-aiohttp, chạy
lệnh sau. Không cần bật server hoặc gateway trước.

~~~bash
make load-test
~~~

Để thử nhanh, dùng lệnh sau.

~~~bash
make load-test LOAD_REQUESTS=100
~~~

Mặc định có 1.000 yêu cầu cho mỗi client. Có thể chọn từ 4 tới 1.000.
Chạy riêng kiểm thử công thức đo và cách ghi nhận lỗi bằng lệnh make load-unit.

Mỗi lần chạy ghi đè ba tệp trong reports/load. Mở index.html trong trình duyệt,
dùng results.csv cho bảng số liệu và results.json để xem thông tin môi trường,
chi tiết lỗi và kiểm tra giới hạn. Sao chép kết quả muốn nộp sang thư mục riêng
sau khi chạy. Thư mục kết quả tự sinh được Git bỏ qua.

## Thiết kế phép đo

Mỗi lượt khởi tạo một server C mới ở 127.0.0.1, cổng do hệ điều hành chọn,
với SQLite và log riêng trong thư mục tạm. Chương trình dọn các phiên,
dừng server và kiểm tra sự kiện SERVER_STOP. Không truy cập database demo.
Chỉ dùng những kết nối do bài kiểm thử tạo, không cần bot hoặc trình duyệt.

| Kịch bản | Tải | Dữ liệu được xác minh |
|---|---|---|
| TCP | 10, 50, 100 kết nối đồng thời, ba lượt độc lập | PING và ECHO luân phiên, đối chiếu phản hồi với dữ liệu từng client |
| WebSocket | 12 người, hai phòng, 6 người mỗi phòng | Đăng ký, đăng nhập, vào phòng, sẵn sàng và bắt đầu. Sau đó đo STATE, ROSTER, WHOAMI và CHAT_READ |
| Giới hạn | 128 kết nối giữ mở, thử thêm kết nối thứ 129 | Máy chủ từ chối bằng ERR SERVER_FULL, phiên cũ vẫn hoạt động, giải phóng một chỗ và kết nối mới thành công |

Kịch bản WebSocket dùng chính gateway aiohttp của dự án. Giao tiếp với server
C qua TCP. Mỗi tài khoản tạo một phiên thật. Kiểm tra đúng danh sách ID
của từng phòng, không lẫn phản hồi. Máy sinh tải và gateway cùng dùng vòng lặp
asyncio trong tiến trình kiểm thử. Server C chạy ở tiến trình khác.

## Cách tính

- Đăng nhập, lập phòng, làm nóng và thu dọn nằm ngoài thời gian đo.
  Các kết nối giữ mở trước khi cùng bắt đầu. Mỗi client chờ phản hồi trước
  khi gửi lệnh tiếp. Thời gian tính bằng đồng hồ đơn điệu perf_counter.
- Tổng dự kiến mặc định là (10 + 50 + 100 + 12) × 1.000 = 172.000.
  Không cộng lệnh làm nóng hay kiểm tra giới hạn vào con số này.
- Thông lượng là số phản hồi đúng chia cho thời gian của cả lượt đo.
  Độ trễ đo từ trước khi gửi đến lúc đọc, đối chiếu xong phản hồi.
  Với n mẫu thành công sắp xếp tăng dần, p95 lấy mẫu thứ ceil(0,95 × n),
  đếm từ 1. p50, p99 tương tự. Báo cáo riêng theo từng kịch bản.
- Tỷ lệ lỗi là số yêu cầu lỗi chia cho số đã thử. Hết 8 giây, mất kết nối
  hoặc sai phản hồi sẽ dừng riêng client đó. Số yêu cầu còn lại của client
  được ghi vào skipped. Giá trị trống có nghĩa không có mẫu.
- Mã thoát 0 chỉ khi các kịch bản đủ phản hồi đúng và kiểm tra giới hạn
  thành công. Các giá trị độ trễ và thông lượng để quan sát, không áp
  ngưỡng tự đặt của giảng viên.

## Phạm vi kết luận

Đây là phép đo tải ngắn trên một máy, bật ghi log. Thông lượng chịu ảnh hưởng
của Python, hệ điều hành và nơi lưu thư mục tạm. Hai kênh dùng tập lệnh khác
nhau nên không thể quy mọi chênh lệch cho WebSocket. 128 là giới hạn phiên TCP
trong mã nguồn. Chỉ có kịch bản 12 người mới đăng nhập và chạy qua phòng chơi.
Chưa đo tác động mạng Internet, giao diện trình duyệt, đợt đăng nhập đồng loạt
hoặc vận hành dài hạn. Bài kiểm thử luật chơi riêng vẫn cần chạy qua make test.
