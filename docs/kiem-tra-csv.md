# Kiểm tra dữ liệu và chạy lại bộ phân loại trên Ubuntu

Đối với kết quả mô phỏng hoặc dữ liệu đã thu trên kit, xem [quy ước lưu và gửi kết quả thực nghiệm](../data/README.md).

Tại thư mục gốc, chạy hai lệnh sau. Máy cần Python 3.9 trở lên, NumPy, Matplotlib và trình biên dịch C11. Trên Ubuntu có thể cài các gói bằng `sudo apt install build-essential python3-numpy python3-matplotlib`.

```bash
sh tools/test-host.sh
python3 tools/analyze_captures.py --demo
```

Lệnh thứ hai tạo 5 CSV tổng hợp trong `build/demo/synthetic/`, chạy từng file qua thư viện C của firmware và kiểm tra chuỗi trạng thái theo kịch bản. Mỗi bản ghi dài 30 giây. Tín hiệu nền ổn định trong 5 giây đầu. Các kịch bản lần lượt mô phỏng môi trường nền, ánh sáng ổn định, MQ-2 tăng đơn lẻ, MQ-2 tăng kèm thay đổi nhiệt/ẩm, và hồng ngoại dao động 5 Hz kèm nhiệt độ tăng.

Trong bộ demo, tác động bắt đầu tại 5,00 s. Trạng thái FLAMING xuất hiện ở 7,83 s (trễ 2,83 s), SMOLDERING ở 14,07 s (trễ 9,07 s). Nhánh FLAMING đạt mục tiêu phân loại trong 3 s trên trục thời gian bản ghi. Khi rà soát, đối chiếu thời điểm đặc trưng nhiệt và IR cùng vượt ngưỡng, nhịp đánh giá 80 ms, thời gian xác nhận 2 s và thời điểm còi thực sự tác động.

## Thu Serial từ ESP32

Công cụ `tools/capture_serial.py` dùng pySerial, 115200 baud và nhận diện đầu bản ghi qua dòng header CSV. Trên Ubuntu cài bằng `sudo apt install python3-serial`. Trên Windows dùng `py -m pip install pyserial` và thay tên cổng bằng `COM3` hoặc cổng thực tế.

Firmware dùng để thu phải phát header và dữ liệu theo định dạng bên dưới. Firmware tích hợp hỗ trợ lệnh Serial `C` để bắt đầu bản ghi cảm biến và `P` để ghi điện áp, dòng điện. Công cụ thu gửi lệnh tương ứng khi mở cổng.

Đóng Serial Monitor để giải phóng cổng. Chạy lệnh sau. Công cụ yêu cầu lại chế độ thu trong tối đa 15 giây để xử lý trường hợp board tự reset khi mở cổng. Mặc định công cụ thu 3000 mẫu, tương ứng khoảng 30 giây ở 100 Hz. Có thể chọn 6000 mẫu bằng `--samples 6000`.

```bash
python3 tools/capture_serial.py /dev/ttyUSB0 data/2026-12-21-kit01/captures/nen_01.csv
```

## Phân tích CSV từ mạch

Lưu các bản ghi từ thiết bị vào thư mục riêng, ví dụ `data/2026-12-21-kit01/captures/`. Chạy từ một đến nhiều bản ghi để kiểm tra nhịp lấy mẫu và vẽ chung phổ của chúng.

```bash
python3 tools/analyze_captures.py data/2026-12-21-kit01/captures/*.csv --out build/captures
```

Bản ghi dùng các cột sau theo đúng thứ tự.

```csv
timestamp_ms,temp_c,humid_rh,mq2_mv,flame_raw_mv
```

Mỗi hàng mang một mẫu IR mới và giá trị gần nhất của các kênh chậm. Công cụ kiểm tra tên cột, giá trị số và khoảng cách giữa **từng cặp mẫu**. Với timestamp nguyên tính bằng ms, sai lệch dưới 2% so với 10 ms chỉ chấp nhận được giá trị 10 ms. Nếu khoảng cách là 20 ms, công cụ báo file và số dòng để đối chiếu log gốc. File dưới 128 mẫu chưa đủ cho một cửa sổ FFT. Qua được bước này chỉ xác nhận nhịp theo timestamp đã ghi; phép đo jitter dưới 1 ms cần log có độ phân giải cao hơn.

## Đọc đầu ra

- `*_features.csv` ghi timestamp cuối từng cửa sổ, các tốc độ biến thiên, mức IR, năng lượng trong dải và mã trạng thái 0–3. Bộ chạy lại dùng chính `dsp_logic.c` và cập nhật kênh môi trường cách nhau 500 ms tính từ hàng đầu, theo giả định các lần cập nhật này đồng bộ với đầu bản ghi.
- `<tên-bản-ghi>.png` hiển thị 4 kênh đầu vào, năng lượng dải 1–15 Hz và trạng thái theo thời gian.
- `spectra.png` so sánh phổ trung bình của các bản ghi theo cùng thang mV²/bin. Mỗi cửa sổ dài 1,28 s, bước trượt 0,08 s. Phổ dùng cửa sổ Hann tuần hoàn và có bù năng lượng cửa sổ.

## Hiệu chỉnh và kiểm tra kết quả

Đối chiếu thời điểm xuất hiện tác động do người đo đánh dấu với thời điểm chuyển trạng thái. Xem đặc trưng của cả năm kịch bản trước khi chỉnh các ngưỡng ở đầu `lib/dsp_logic/dsp_logic.c`. Kiểm tra riêng các lần đo dùng để chọn ngưỡng và các lần đo dùng để báo cáo kết quả. Với mỗi lần báo giả hoặc bỏ sót, lưu tên file, khoảng thời gian và đặc trưng liên quan. CSV này mô tả tín hiệu cảm biến; đo độ trễ đến còi hoặc dashboard cần thêm timestamp quan sát tại các đầu ra đó.

Kênh môi trường dùng EMA rồi lấy chênh lệch trên lịch sử tối đa 5 s. Trong lúc khởi động, thuật toán dùng độ dài lịch sử hiện có; gián đoạn môi trường trên 1,5 s sẽ khởi tạo lại bộ lọc. Xác nhận cháy âm ỉ cần 5 s liên tục, cháy có ngọn cần 2 s liên tục, tính từ lần đầu các điều kiện cùng thỏa. Thời gian xác nhận khác độ trễ toàn hệ thống.

Nhánh lửa dùng EMA độ dốc nhiệt với hằng số thời gian 1 s. Lịch sử 5 s vẫn dùng cho nhánh cháy âm ỉ. Trong 180 s đầu sau khi bật nguồn, firmware khóa xác nhận từ MQ-2 để chờ bộ gia nhiệt. Các file phân tích giả định cảm biến đã ổn định trước khi thu.

Để xác minh INA219, đối chiếu thêm log I²C và số đo dòng/áp. Năm cột CSV theo quy ước chỉ chứa các tín hiệu phân loại.

## Kiểm định với nhiều lượt đo độc lập

Nếu log dùng đồng hồ mili giây của ESP32, tùy chọn `--device-clock` cho phép khoảng cách 9–11 ms khi sai lệch tích lũy so với lưới 100 Hz vẫn trong ±1 ms. Công cụ giữ nguyên timestamp thực và từ chối mẫu bị mất. Dùng bộ đếm chẩn đoán µs của lệnh Serial D để đối chiếu chỉ tiêu jitter ở thiết bị. Cùng tùy chọn áp dụng cho phân tích, phát lại và chấm các lượt đo.

Tạo `data/2026-12-21-kit01/trials.csv` với header `csv,expected,onset_ms`. Đường dẫn file tính từ thư mục manifest. Gán `negative`, `smoldering` hoặc `flaming` và đánh dấu thời điểm bắt đầu tác động theo ms kể từ mẫu đầu tiên. Dùng mỗi bản ghi một lần, tách khỏi tập đã dùng để hiệu chỉnh ngưỡng. Ví dụ một dòng có dạng `captures/run07.csv,flaming,5000`.

```bash
python tools/evaluate_trials.py data/2026-12-21-kit01/trials.csv build/results-v1.csv --device-clock
```

Mỗi dòng kết quả ghi trạng thái cháy đầu tiên sau tác động, cờ báo sớm, báo giả và độ trễ đến đúng phân loại. Ô độ trễ trống khi không đạt trạng thái mong đợi hoặc khi lượt thử là âm tính. Đối chiếu `first_alarm` để nhận biết trường hợp cháy âm ỉ chuyển thành cháy có ngọn. Dùng quan sát GPIO/còi riêng khi chấm độ trễ vật lý.
