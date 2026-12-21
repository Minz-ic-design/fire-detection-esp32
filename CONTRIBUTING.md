# Đóng góp kết quả thử nghiệm

Nếu đã chạy thử, bắt đầu từ những file hiện có. [Quy ước bản ghi](data/README.md) chỉ rõ vị trí lưu và bằng chứng tương ứng cho demo trên PC, QEMU, kit thật và phát lại CSV. Các lệnh để tái lập phép thử nằm trong [hướng dẫn vận hành](docs/van-hanh.md).

## Gửi kết quả để review

1. Tạo thư mục cho buổi thử theo quy ước trong `data/`. Lưu ghi chú và các file liên quan. Giữ nguyên CSV gốc để có thể chạy lại phép phân tích.
2. Mở repo trên GitHub, vào `data/`, chọn **Add file → Upload files** rồi kéo thư mục buổi thử vào. Chọn tạo nhánh mới khi lưu thay đổi. Nếu dùng fork, thực hiện bước tải file trong fork.
3. Mở pull request về `main` của repo dự án. Trong mô tả, ghi đường dẫn đến thư mục buổi thử, kết quả quan sát và phần cần kiểm tra nếu có. Kiểm tra danh sách file trước khi gửi vì repo được công khai.

### Gửi từ bản clone bằng Git

Ví dụ dưới đây dùng tên một buổi đo trên kit. Thay đường dẫn và tên nhánh bằng buổi thử thực tế. Chạy từ thư mục gốc của repo, sau khi đã lưu kết quả.

```bash
git switch -c results/2026-12-21-kit01
git add -- data/2026-12-21-kit01/
git diff --cached --stat
git commit -m "Record ESP32 hardware test results"
git push -u origin results/2026-12-21-kit01
```

Sau khi push, chọn **Compare & pull request**. Nếu tài khoản chỉ có quyền đọc repo dự án, push nhánh lên fork của mình rồi mở pull request từ fork về `main` của dự án.
