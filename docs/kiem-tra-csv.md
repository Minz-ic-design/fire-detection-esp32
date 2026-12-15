# Kiểm tra dữ liệu và chạy lại bộ phân loại trên Ubuntu

Tại thư mục gốc, chạy hai lệnh sau. Máy cần Python 3.9 trở lên, NumPy, Matplotlib và trình biên dịch C11. Trên Ubuntu có thể cài các gói bằng `sudo apt install build-essential python3-numpy python3-matplotlib`.

```bash
sh tools/test-host.sh
python3 tools/analyze_captures.py --demo
```

Lệnh thứ hai tạo 5 CSV tổng hợp trong `build/demo/synthetic/`, chạy từng file qua thư viện C của firmware và kiểm tra chuỗi trạng thái theo kịch bản. Mỗi bản ghi dài 30 giây. Tín hiệu nền ổn định trong 5 giây đầu. Các kịch bản lần lượt mô phỏng môi trường nền, ánh sáng ổn định, MQ-2 tăng đơn lẻ, MQ-2 tăng kèm thay đổi nhiệt/ẩm, và hồng ngoại dao động 5 Hz kèm nhiệt độ tăng.

Trong bộ demo, tác động bắt đầu tại 5,00 s. Trạng thái FLAMING xuất hiện ở 10,23 s (trễ 5,23 s), SMOLDERING ở 14,71 s (trễ 9,71 s). Với dữ liệu mô phỏng này, thời gian phân loại lửa vượt mục tiêu đáp ứng 3 s của thiết kế. Khi rà soát, đối chiếu thời điểm đặc trưng nhiệt và IR cùng vượt ngưỡng, nhịp đánh giá 640 ms, thời gian xác nhận 2 s và thời điểm còi thực sự tác động.

## Thu Serial từ ESP32

Công cụ `tools/capture_serial.py` dùng pySerial, 115200 baud và nhận diện đầu bản ghi qua dòng header CSV. Trên Ubuntu cài bằng `sudo apt install python3-serial`. Trên Windows dùng `py -m pip install pyserial` và thay tên cổng bằng `COM3` hoặc cổng thực tế.

Firmware dùng để thu phải phát header và dữ liệu theo định dạng bên dưới. Chương trình mẫu trong `src/main.cpp` chỉ in kết quả xử lý một cửa sổ IR tổng hợp.

Đóng Serial Monitor để giải phóng cổng. Chạy lệnh sau rồi kích hoạt chức năng xuất CSV trên thiết bị trong vòng 15 giây. Mặc định công cụ thu 3000 mẫu, tương ứng khoảng 30 giây ở 100 Hz. Có thể chọn 6000 mẫu bằng `--samples 6000`.

```bash
python3 tools/capture_serial.py /dev/ttyUSB0 data/01_normal.csv
```

## Phân tích CSV từ mạch

Lưu các bản ghi từ thiết bị vào thư mục riêng, ví dụ `data/`. Chạy từ một đến nhiều bản ghi để kiểm tra nhịp lấy mẫu và vẽ chung phổ của chúng.

```bash
python3 tools/analyze_captures.py data/*.csv --out build/captures
```

Bản ghi dùng các cột sau theo đúng thứ tự.

```csv
timestamp_ms,temp_c,humid_rh,mq2_mv,flame_raw_mv
```

Mỗi hàng mang một mẫu IR mới và giá trị gần nhất của các kênh chậm. Công cụ kiểm tra tên cột, giá trị số và khoảng cách giữa **từng cặp mẫu**. Với timestamp nguyên tính bằng ms, sai lệch dưới 2% so với 10 ms chỉ chấp nhận được giá trị 10 ms. Nếu khoảng cách là 20 ms, công cụ báo file và số dòng để đối chiếu log gốc. File dưới 128 mẫu chưa đủ cho một cửa sổ FFT. Qua được bước này chỉ xác nhận nhịp theo timestamp đã ghi; phép đo jitter dưới 1 ms cần log có độ phân giải cao hơn.

## Đọc đầu ra

- `*_features.csv` ghi timestamp cuối từng cửa sổ, các tốc độ biến thiên, mức IR, năng lượng trong dải và mã trạng thái 0–3. Bộ chạy lại dùng chính `dsp_logic.c` và cập nhật kênh môi trường cách nhau 500 ms tính từ hàng đầu, theo giả định các lần cập nhật này đồng bộ với đầu bản ghi.
- `<tên-bản-ghi>.png` hiển thị 4 kênh đầu vào, năng lượng dải 1–15 Hz và trạng thái theo thời gian.
- `spectra.png` so sánh phổ trung bình của các bản ghi theo cùng thang mV²/bin. Mỗi cửa sổ dài 1,28 s, bước trượt 0,64 s. Phổ dùng cửa sổ Hann tuần hoàn và có bù năng lượng cửa sổ.

## Hiệu chỉnh và kiểm tra kết quả

Đối chiếu thời điểm xuất hiện tác động do người đo đánh dấu với thời điểm chuyển trạng thái. Xem đặc trưng của cả năm kịch bản trước khi chỉnh các ngưỡng ở đầu `lib/dsp_logic/dsp_logic.c`. Kiểm tra riêng các lần đo dùng để chọn ngưỡng và các lần đo dùng để báo cáo kết quả. Với mỗi lần báo giả hoặc bỏ sót, lưu tên file, khoảng thời gian và đặc trưng liên quan. CSV này mô tả tín hiệu cảm biến; đo độ trễ đến còi hoặc dashboard cần thêm timestamp quan sát tại các đầu ra đó.

Kênh môi trường dùng EMA rồi lấy chênh lệch trên lịch sử tối đa 5 s. Trong lúc khởi động, thuật toán dùng độ dài lịch sử hiện có; gián đoạn môi trường trên 1,5 s sẽ khởi tạo lại bộ lọc. Xác nhận cháy âm ỉ cần 5 s liên tục, cháy có ngọn cần 2 s liên tục, tính từ lần đầu các điều kiện cùng thỏa. Thời gian xác nhận khác độ trễ toàn hệ thống.

Để xác minh INA219, đối chiếu thêm log I²C và số đo dòng/áp. Năm cột CSV theo quy ước chỉ chứa các tín hiệu phân loại.
