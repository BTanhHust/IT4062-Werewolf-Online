# M5 – WebSocket gateway

Mỗi WebSocket mở một kết nối TCP riêng đến server C. Hai tác vụ asyncio
chuyển dữ liệu theo hai hướng. Nếu một đầu ngắt, gateway dừng tác vụ
còn lại và đóng socket. Server C giữ tài khoản, phiên và toàn bộ luật chơi.

## Chạy trên WSL

Ở thư mục gốc dự án, cài thư viện và chạy kiểm thử:

```bash
sudo apt install -y python3-aiohttp
make gateway-test
```

Nếu dùng Python riêng, có thể tạo môi trường ảo trong thư mục home
bằng `python3 -m venv ~/ww-venv`, chạy `source ~/ww-venv/bin/activate`
rồi `python3 -m pip install -r gateway/requirements.txt`. Khi dùng cách này,
kích hoạt môi trường ở terminal chạy gateway và terminal kiểm thử.

1. Terminal A chạy `make && ./bin/werewolf_server` tại thư mục gốc dự án.
2. Terminal B chạy `make gateway` trong cùng thư mục.
3. Mở http://127.0.0.1:8080/check và đợi `OK PONG`. Nút kiểm tra lại mở
   phiên mới. Mỗi lần kiểm tra tự đóng kết nối sau khi nhận được kết quả.
4. Dừng từng tiến trình bằng Ctrl+C. Khi đổi cổng, ví dụ chạy server
   `./bin/werewolf_server 5556` và `python3 gateway/bridge.py --tcp-port 5556 --port 8081`,
   hãy mở http://127.0.0.1:8081/check.

Trang / hiển thị trang kiểm tra cho đến khi có web/index.html.
Tài nguyên giao diện đặt trong web/assets và truy cập qua /assets/.
Gateway không phục vụ kho mã nguồn, SQLite hay thư mục runtime.

## Giao tiếp

- Dùng WebSocket tại /ws cùng nguồn HTTP với trang. Chỉ hỗ trợ trên máy
  cục bộ qua 127.0.0.1 hoặc localhost. Không mở trực tiếp file HTML.
- Mỗi bản tin WebSocket là một chuỗi UTF-8, tối đa 1024 byte, không
  kèm CR hoặc LF. Gateway thêm LF cho TCP, bỏ LF của dòng phản hồi.
  Không ghép nhiều lệnh thành một bản tin. Lệnh và thứ tự phản hồi
  tuân theo [PROTOCOL.md](PROTOCOL.md).
- Ví dụ gửi `PING` và nhận `OK PONG`. Dùng một socket xuyên suốt phiên.
  Sau đăng nhập, truy vấn ROLE và STATE trên chính socket đó. Không
  tự gửi lại hành động khi mất mạng. Hiện chưa hỗ trợ nối lại trận.
- HTTP 403 khi Origin thiếu hoặc sai. Nếu server C chưa chạy, gateway
  gửi `ERR BACKEND_UNAVAILABLE` rồi đóng. `QUIT` trả `OK BYE` trước khi đóng.
  Các bản tin nhị phân, quá dài hoặc có ký tự điều khiển không hợp lệ
  khiến gateway đóng phiên. Giữ tab mở nếu cần giữ chỗ trong phòng.
- Chỉ dành cho demo cục bộ. Chưa có TLS. Chỉ dùng mật khẩu thử nghiệm.

## Kiểm thử

`make gateway-test` tự chạy server C, gateway trên các cổng trống và
cơ sở dữ liệu tạm. Không cần chạy hai terminal trong lúc test. Bộ test
gồm 5 unit test Python và 6 bài tích hợp WebSocket, trong đó có phiên
độc lập, khôi phục quyền đăng nhập sau khi đóng socket, 6 người cùng
phòng, dữ liệu tiếng Việt và ngắt server. `make test` và `make coverage`
giữ phạm vi cũ. Tỷ lệ gcov chỉ áp dụng cho 7 module C được đo.
