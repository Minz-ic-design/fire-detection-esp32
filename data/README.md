# Bản ghi thực nghiệm trên ESP32

Mỗi buổi thử dùng một thư mục riêng trong `data/`, ví dụ `data/2026-12-21-kit01/`. Nếu đã chạy thử, có thể nộp ngay các file gốc hiện có. Ghi rõ phần chưa thu được trong `notes.md`.

| Nội dung | Cách lưu trong thư mục buổi thử |
| --- | --- |
| Tín hiệu cảm biến | Mỗi lượt một CSV gốc trong `captures/`, ví dụ `captures/nen_01.csv`. Giữ nguyên header và timestamp do công cụ thu ghi ra. |
| Điều kiện và kết quả quan sát | Trong `notes.md`, ghi mã firmware đã nạp (nếu biết), cấu hình PlatformIO, tên file, tình huống thực tế, còi/LED phản ứng thế nào, có reset hoặc mất mạng không. Với sự kiện có mốc thời gian, ghi rõ mốc tính từ đầu CSV hay đầu video. |
| Nhãn để chấm thuật toán | Khi biết tình huống và thời điểm tác động, tạo `trials.csv` với header `csv,expected,onset_ms`. Ví dụ về định dạng một dòng là `captures/lua_01.csv,flaming,5000`. Nhãn hợp lệ gồm `negative`, `smoldering`, `flaming`; mốc tính bằng ms kể từ mẫu đầu của chính CSV đó. Gán nhãn theo tình huống quan sát được. |
| Dữ liệu bổ sung | Log chẩn đoán Serial `D` và ảnh mạch có thể đặt cạnh `notes.md`. Video có thể đính kèm bằng liên kết trong ghi chú. Nếu đã đo năng lượng, lưu `power/sleep.csv`, `power/local.csv`, `power/modem.csv`, `power/continuous.csv` và ghi trạng thái jumper MQ-2. |

Nếu buổi thử chỉ có video hoặc ảnh dashboard, nộp các bằng chứng đó và ghi “chưa thu CSV”. Nếu thiếu mốc tác động, giữ nguyên bản ghi và đánh dấu “chưa biết” trong ghi chú. Loại lượt đó khỏi phép tính độ trễ đến khi xác định được mốc.

Để gửi bằng giao diện GitHub, mở thư mục `data/`, chọn **Add file → Upload files**, kéo cả thư mục buổi thử vào rồi chọn tạo nhánh mới và mở pull request về `main`. Nếu dùng fork, chọn `main` của repo dự án làm nhánh đích khi mở pull request.

[Hướng dẫn thu CSV qua Serial](../docs/kiem-tra-csv.md) · [Đo năng lượng trên kit](../docs/van-hanh.md)
