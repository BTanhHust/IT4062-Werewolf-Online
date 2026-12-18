# M2 – Tài khoản và phiên

## Sơ đồ

CLI → TCP → framing → auth_command → accounts (SQLite/OpenSSL)
                                  → session (RAM)
Các lệnh PING, ECHO, HELP, QUIT vẫn do common/protocol xử lý.

- accounts.h/.c: quản lý kết nối SQLite, kiểm tra đầu vào, đăng ký và kiểm tra mật khẩu bằng prepared statements.
- session.h/.c: ánh xạ slot TCP đến id/tên tài khoản, từ chối đăng nhập trùng; xóa phiên khi logout hoặc mất kết nối.
- auth_command.h/.c: phân tích lệnh xác thực và ánh xạ kết quả thành phản hồi TCP; không ghi mật khẩu vào phản hồi.
- main.c: tạo database và bảng phiên, quản lý vòng đời socket, chuyển lệnh sang module xác thực.
- tests/unit/test_accounts.c và tests/integration/test_auth.py: xác thực đầu vào, SQL, phiên, giao thức và lưu dữ liệu qua restart.

## SQLite

Bảng accounts có id INTEGER PRIMARY KEY, username TEXT UNIQUE, salt BLOB 16 byte,
password_hash BLOB 32 byte và rounds INTEGER. OpenSSL sinh salt ngẫu nhiên,
băm bằng PBKDF2-HMAC-SHA256 với 600.000 vòng; so sánh bằng CRYPTO_memcmp.
Không lưu mật khẩu bản rõ trong database. Phiên chỉ lưu trên RAM và không sống qua restart.

Server mặc định tạo runtime/accounts.db. Có thể chọn đường dẫn riêng:
```bash
./bin/werewolf_server 5555 127.0.0.1 runtime/accounts.db
```
Nếu chỉ cần demo không lưu sau restart: dùng :memory: làm đối số thứ ba.
Không commit database/lịch sử thử chứa thông tin cá nhân.

## Giới hạn

Đây là project học phần. TCP chưa có TLS; chỉ dùng mật khẩu demo.
PBKDF2 chạy đồng bộ trong vòng lặp poll(), có thể tăng độ trễ cho client khác
khi có nhiều yêu cầu đăng ký/đăng nhập cùng lúc. Chưa có rate limit, TLS hay
worker pool; các giới hạn này cần được nêu trong báo cáo, không deploy công khai.
Load test mốc cuối phải phân biệt tải TCP thông thường và tải xác thực.
Coverage hiện tại đo module độc lập, chưa đo toàn bộ main/client hay phần
game chưa triển khai.
