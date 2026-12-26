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

M4.2 sẽ phân vai ngẫu nhiên và tích hợp lệnh START. M4.3 sẽ triển khai
timer và chuyển pha. Các vai có per-role skill được bổ sung ở mốc sau.
