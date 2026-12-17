# Werewolf Online – IT4062

Project cuối kỳ môn Thực hành Lập trình mạng (IT4062), nhóm 17.

Mục tiêu: xây dựng trò chơi Ma Sói trực tuyến nhiều người chơi theo mô hình client–server, sử dụng TCP socket tự định nghĩa và server C chạy trên Linux/WSL2.

> Trạng thái M1: Có lớp truyền TCP, CLI, PING/ECHO/HELP/QUIT và kiểm thử mạng. Tài khoản, phòng, game engine, gateway và web chưa được triển khai.

## Kiến trúc dự kiến

- C server: tài khoản, phiên, phòng, bộ máy game, xác thực hành động, kết quả, log.
- C CLI client: kiểm thử giao thức trực tiếp qua TCP.
- Python gateway: cầu nối WebSocket ↔ TCP; không chứa luật game.
- Web client: HTML/CSS/JavaScript, hiển thị và gửi hành động.
- SQLite: lưu dữ liệu tài khoản, lịch sử trận đấu.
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

## Chạy mốc M1

Trên Linux hoặc Ubuntu/WSL:

```bash
make
make test
make coverage
```

Chạy server trong terminal thứ nhất: `./bin/werewolf_server`.
Trong terminal thứ hai: `./bin/werewolf_client 127.0.0.1 5555`.
Thử `PING`, `ECHO hello`, `HELP`, `QUIT`.

Xem [giao thức v0.1](docs/PROTOCOL.md) và [luật game MVP](docs/GAME_RULES.md). Coverage ở mốc này chỉ đo hai module dùng chung (framing và protocol), chưa phải coverage toàn bộ hệ thống cuối kỳ.
