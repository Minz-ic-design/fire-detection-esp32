# Bản ghi thử nghiệm

Mỗi buổi thử dùng một thư mục mới, ví dụ `data/2026-12-21-kit01/` cho kit thật hoặc `data/2026-12-21-sim01/` cho mô phỏng. Khi một tên đã có, dùng số tiếp theo. Kết quả của một lần chạy gồm `notes.md` và các bằng chứng thực tế đã thu được, kể cả khi phép thử lỗi.

## Ghi nguồn dữ liệu

| Đã chạy gì | Bằng chứng phù hợp |
| --- | --- |
| Demo trên PC với dữ liệu tổng hợp | Ghi lệnh, tên kịch bản, kết quả mong đợi và quan sát. Có thể sao chép đồ thị hoặc file đặc trưng liên quan từ `build/demo/` nếu đã chạy `tools/analyze_captures.py --demo`. |
| Firmware trên ESP32 ảo (QEMU) | Ghi môi trường PlatformIO, kết quả từng ảnh đã chạy và sao chép log UART tương ứng từ `build/*-qemu.log`. |
| Firmware trên kit thật | Lưu CSV, log Serial, ảnh hoặc video theo quy ước bên dưới. |
| Phát lại CSV đã thu trên kit | Ghi rõ “phát lại”, đường dẫn đến CSV gốc và phiên bản mã xử lý. Thuật toán được chạy trên máy tính, tín hiệu đầu vào có nguồn từ kit thật. |

Trong `notes.md`, ghi nguồn dữ liệu, lệnh hoặc cấu hình đã chạy, phiên bản đã thử, kết quả mong đợi, quan sát thực tế và tên các file đi kèm. Dùng `git rev-parse --short HEAD` nếu checkout hiện tại đúng với bản đã chạy. Với thông tin còn thiếu, ghi “chưa biết” hoặc “chưa đo”. Git bỏ qua `build/`; chỉ sao chép các kết quả cần lưu sang thư mục buổi thử.

## Bản ghi từ kit thật

| Nội dung | Cách lưu trong thư mục buổi thử |
| --- | --- |
| Tín hiệu cảm biến | Mỗi lượt một CSV gốc trong `captures/`, ví dụ `captures/nen_01.csv`. Giữ nguyên header và timestamp do công cụ thu ghi ra. |
| Điều kiện và kết quả quan sát | Trong `notes.md`, ghi mã firmware đã nạp (nếu biết), cấu hình PlatformIO, tên file, tình huống thực tế, còi/LED phản ứng thế nào, có reset hoặc mất mạng không. Với sự kiện có mốc thời gian, ghi rõ mốc tính từ đầu CSV hay đầu video. |
| Nhãn để chấm thuật toán | Khi biết tình huống và thời điểm tác động, tạo `trials.csv` với header `csv,expected,onset_ms`. Ví dụ về định dạng một dòng là `captures/lua_01.csv,flaming,5000`. Nhãn hợp lệ gồm `negative`, `smoldering`, `flaming`; mốc tính bằng ms kể từ mẫu đầu của chính CSV đó. Gán nhãn theo tình huống quan sát được. |
| Dữ liệu bổ sung | Log chẩn đoán Serial `D` và ảnh mạch có thể đặt cạnh `notes.md`. Video có thể đính kèm bằng liên kết trong ghi chú. Nếu đã đo năng lượng, lưu `power/sleep.csv`, `power/local.csv`, `power/modem.csv`, `power/continuous.csv` và ghi trạng thái jumper MQ-2. |

Nếu buổi thử chỉ có video hoặc ảnh dashboard, nộp các bằng chứng đó và ghi “chưa thu CSV”. Nếu thiếu mốc tác động, giữ nguyên bản ghi và đánh dấu “chưa biết” trong ghi chú. Loại lượt đó khỏi phép tính độ trễ đến khi xác định được mốc.

[Hướng dẫn thu CSV qua Serial](../docs/kiem-tra-csv.md) · [Đo năng lượng trên kit](../docs/van-hanh.md)

[Gửi bản ghi qua pull request](../CONTRIBUTING.md)
