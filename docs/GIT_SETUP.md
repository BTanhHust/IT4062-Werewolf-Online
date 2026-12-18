# Khởi tạo GitHub và mở project trong WSL

Tên repository đề xuất: `IT4062-Werewolf-Online` (Public).

1. Trên GitHub, đăng nhập tài khoản BTanhHust, mở https://github.com/new và tạo repository rỗng. Không chọn Add a README, .gitignore hay license vì bộ khung đã có README/.gitignore.
2. Giải nén bộ khung vào thư mục làm việc trên máy.
3. Mở Ubuntu/WSL và cd tới thư mục project. Ví dụ với ổ D: `cd /mnt/d/IT4062-Werewolf-Online`. Hoặc lưu project trong thư mục home Ubuntu để làm việc.
4. Kiểm tra danh tính và khởi tạo Git:

```bash
git config user.name
git config user.email
git init -b main
git status
git add .
git diff --cached --stat
git commit -m "chore: initialize IT4062 werewolf project structure"
```

Nếu Git chưa có tên/email, cấu hình bằng tên tài khoản và email GitHub thực của bạn (có thể dùng địa chỉ noreply từ Settings > Emails).

5. Chỉ sau khi repo rỗng được tạo thành công, nối remote và đẩy commit:

```bash
git remote add origin https://github.com/BTanhHust/IT4062-Werewolf-Online.git
git push -u origin main
```

Nếu dùng HTTPS, xác thực qua Git Credential Manager hoặc quy trình đăng nhập GitHub hiện có; không chèn token vào URL, source hay file cấu hình.

6. Mở VS Code từ WSL:

```bash
code .
```

7. Sau mỗi phần hoàn thành có ý nghĩa:

```bash
git status
git add <cac-file-duoc-thay-doi>
git commit -m "feat: describe the actual change"
git push
```

Giữ mỗi commit phản ánh công việc thật, cách nhau ít nhất 30 phút theo yêu cầu học phần. Không tự ý commit credential, database người dùng, log nhạy cảm hoặc dữ liệu cá nhân.

Từ M2 cần cài `libsqlite3-dev` và `libssl-dev` theo README. Makefile: chạy `make`, `make test`, `make coverage` theo README.
