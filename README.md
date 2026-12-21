# Hệ thống báo cháy đa tín hiệu trên ESP32

Dự án sử dụng ESP32 để nghiên cứu khả năng nhận biết nguy cơ cháy từ nhiệt độ, độ ẩm, tín hiệu khí/khói và bức xạ hồng ngoại. Thiết kế hướng đến hai tình huống: cháy âm ỉ khi tín hiệu khí/khói tăng nhưng chưa xuất hiện ngọn lửa, và cháy có ngọn khi tín hiệu hồng ngoại dao động đồng thời với nhiệt độ tăng. Việc kết hợp các tín hiệu nhằm hạn chế báo giả do nguồn sáng mạnh hoặc do biến động riêng lẻ của một cảm biến.

## Tín hiệu đầu vào

| Cảm biến | Đại lượng thu nhận | Đặc trưng dùng để phân loại |
| --- | --- | --- |
| SHT30 | Nhiệt độ và độ ẩm tương đối qua I²C | Tốc độ tăng nhiệt và tốc độ giảm độ ẩm |
| MQ-2 | Điện áp analog biến đổi theo đáp ứng của cảm biến với khí và khói | Tốc độ thay đổi điện áp so với các mẫu trước |
| YG1006/LM393 | Điện áp analog biến đổi theo cường độ hồng ngoại | Mức tín hiệu trung bình và năng lượng dao động trong dải 1–15 Hz |

## Xử lý tín hiệu và phân loại

ESP32 dùng bộ lọc trung bình trượt hàm mũ (EMA) để làm trơn các tín hiệu môi trường trước khi tính tốc độ thay đổi. Đối với tín hiệu hồng ngoại, thuật toán xử lý từng cửa sổ 128 mẫu ở tần số lấy mẫu 100 Hz. Giá trị trung bình của cửa sổ biểu thị mức chiếu sáng. Sau khi loại bỏ thành phần trung bình và áp dụng cửa sổ Hann, thuật toán dùng biến đổi Fourier nhanh (FFT) để tính năng lượng dao động trong dải 1–15 Hz. Ánh sáng mạnh và ổn định có thể làm thay đổi mức trung bình trong khi năng lượng dao động vẫn thấp.

| Trạng thái | Diễn giải |
| --- | --- |
| `STATE_NORMAL` | Các đặc trưng của tín hiệu ở mức nền. |
| `STATE_PRE_ALERT` | Xuất hiện dấu hiệu bất thường, chẳng hạn mức hồng ngoại cao dưới nguồn sáng ổn định. |
| `STATE_SMOLDERING` | Tín hiệu MQ-2 tăng kèm theo nhiệt độ tăng hoặc độ ẩm giảm, duy trì ít nhất 5 giây. |
| `STATE_FLAMING` | Mức hồng ngoại cao, năng lượng trong dải 1–15 Hz vượt ngưỡng và nhiệt độ tăng. Các điều kiện này duy trì ít nhất 2 giây. |

Tài liệu kỹ thuật gồm [sơ đồ đấu nối](hardware/kicad/fire-node.pdf), [vận hành thiết bị và mô phỏng MQTT](docs/van-hanh.md), [định dạng CSV và phân tích tín hiệu](docs/kiem-tra-csv.md), [kết quả kiểm chứng](docs/kiem-chung.md) và [bài trình bày kỹ thuật](docs/trinh-bay.pdf).

## Cảnh báo và truyền dữ liệu

Trong kiến trúc hệ thống, ESP32 xử lý tín hiệu và điều khiển còi, đèn báo tại chỗ. Tác vụ truyền thông gửi dữ liệu cảm biến và sự kiện chuyển trạng thái qua Wi-Fi bằng giao thức MQTT. FreeRTOS tách tác vụ truyền thông khỏi quá trình lấy mẫu và ra quyết định để cảnh báo tại chỗ có thể hoạt động khi mất kết nối mạng.

## Đánh giá năng lượng

Phương pháp đánh giá sử dụng INA219 để đo điện áp và dòng điện của hệ thống ở chế độ ngủ sâu, chế độ xử lý tại chỗ khi tắt Wi-Fi và chế độ truyền MQTT với các chu kỳ gửi khác nhau. Phép đo riêng dòng tiêu thụ của bộ gia nhiệt MQ-2 giúp xác định đóng góp của cảm biến này vào tổng công suất.

Quy trình lưu kết quả chạy thử, mô phỏng và đo trên kit được mô tả trong [hướng dẫn đóng góp](CONTRIBUTING.md).
