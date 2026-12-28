# Werewolf Online – IT4062

Project cuối kỳ môn Thực hành Lập trình mạng (IT4062), nhóm 17.

Mục tiêu: xây dựng trò chơi Ma Sói trực tuyến nhiều người chơi theo mô hình client–server, sử dụng TCP socket tự định nghĩa và server C chạy trên Linux/WSL2.

## Chạy và kiểm thử

Trên Ubuntu/WSL, cài phụ thuộc một lần rồi biên dịch.

~~~bash
sudo apt install -y build-essential python3 python3-aiohttp libsqlite3-dev libssl-dev
make
~~~

- Terminal 1 chạy `./bin/werewolf_server`.
- Terminal 2 chạy `make gateway`.
- Mở http://127.0.0.1:8080/ để tạo phòng hoặc [tập với bot](docs/SOLO.md).
- Xem [log server](docs/LOGGING.md) qua `tail -F runtime/server.log`.
- Chạy [kiểm thử tải](docs/LOAD_TEST.md) bằng `make load-test` và mở reports/load/index.html.

~~~bash
make test && make coverage && make gateway-test
python3 tests/web/test_web.py
~~~

Nếu đã có Node.js, chạy thêm `node --test tests/web/client.test.mjs`.
Coverage của gcov đo các module C được liệt kê trong Makefile.
Phần main của server và CLI, Python, JavaScript được kiểm thử riêng.

## Kiểm tra gateway

Trên Ubuntu/WSL, cài `sudo apt install -y python3-aiohttp` rồi chạy
`make gateway-test`. Chạy `./bin/werewolf_server` và `make gateway`
trong hai terminal riêng. Mở http://127.0.0.1:8080/check để thử PING.
Xem [hướng dẫn gateway](docs/GATEWAY.md) để đổi cổng và xử lý lỗi.

Để chạy riêng kịch bản 6 client tự chơi hai vòng sau khi biên dịch, dùng
`python3 tests/integration/test_room.py RoomTests.test_day_cycle_and_rematch`.
Kịch bản khởi động server riêng với cơ sở dữ liệu tạm, kiểm tra hòa phiếu,
Thợ săn bắn Sói, phe Dân thắng và chủ phòng cho chơi lại. Xem lệnh TCP
trong [PROTOCOL.md](docs/PROTOCOL.md).

## Kiến trúc

- C server: tài khoản, phiên, phòng, bộ máy game, xác thực hành động, kết quả, log.
- C CLI client: kiểm thử giao thức trực tiếp qua TCP.
- Python gateway: cầu nối WebSocket ↔ TCP; không chứa luật game.
- Web client: HTML/CSS/JavaScript, hiển thị và gửi hành động.
- SQLite lưu tài khoản. Nhật ký máy chủ ghi sự kiện kết thúc trận và phe thắng.
- Unit test (mục tiêu coverage > 90%), integration test và load test.

## Cấu trúc

| Thư mục | Chức năng |
|---|---|
| src/common/ | Giao thức, framing TCP, cấu trúc dùng chung |
| src/server/ | Server và logic trò chơi |
| src/client_cli/ | Client dòng lệnh |
| gateway/ | Cầu nối Python |
| web/ | Giao diện web |
| tests/unit/ | Unit test |
| tests/integration/ | Kiểm thử luồng mạng và gameplay |
| tests/load/ | Kiểm thử chịu tải |
| scripts/ | Công cụ build, test và demo |
| config/ | Cấu hình mẫu không chứa bí mật |
| docs/ | Đặc tả, kế hoạch và hướng dẫn |
| deliverables/ | Báo cáo, slide (khi sẵn sàng) |

## Kế hoạch

- Hoàn thành sản phẩm và tài liệu: 25/12/2026.
- Dự phòng sửa lỗi và luyện demo: 26–28/12/2026.
- Bảo vệ dự kiến: 29/12/2026.

Xem [yêu cầu dự kiến](docs/PROJECT_SPEC.md), [lộ trình](docs/ROADMAP.md) và [khởi tạo Git](docs/GIT_SETUP.md).

## Chạy mốc M2

Trên Ubuntu/WSL, cài công cụ và thư viện phát triển một lần:

```bash
sudo apt update
sudo apt install -y build-essential python3 libsqlite3-dev libssl-dev
```

Sau đó build và kiểm thử:

```bash
make
make test
make coverage
```

Chạy server trong terminal thứ nhất: `./bin/werewolf_server`.
Trong terminal thứ hai: `./bin/werewolf_client 127.0.0.1 5555`.
Thử `PING`, `REGISTER Alice DemoPass123!`, `LOGIN Alice DemoPass123!`, `WHOAMI`, `LOGOUT`, `QUIT`. Dùng mật khẩu thử nghiệm, không dùng mật khẩu thật. Tài khoản lưu mặc định tại `runtime/accounts.db` (Git bỏ qua).

Xem [giao thức v0.2](docs/PROTOCOL.md), [tài khoản và phiên](docs/ACCOUNTS.md) và [luật game MVP](docs/GAME_RULES.md). Coverage mốc M2 đo các module framing, protocol, accounts, session và auth_command; chưa phải coverage toàn bộ hệ thống cuối kỳ.
