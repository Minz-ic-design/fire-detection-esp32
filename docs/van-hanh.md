# Chạy thử trên Ubuntu và vận hành trên ESP32

Sau mỗi lần chạy cần lưu kết quả, xem [quy ước bản ghi thử nghiệm](../data/README.md).

## Demo trên máy tính

Tại thư mục gốc của repo trên máy đã thiết lập, mở Terminal và chạy hai lệnh sau.

```bash
source .venv/bin/activate
python tools/lab.py demo --speed 4
```

Mở **http://127.0.0.1:8080**. Dòng nguồn cho biết tên bản ghi và thời điểm đang phát. Sau năm tình huống, bộ phát tự lặp lại. Nút **Bật âm báo** cho phép trình duyệt phát âm khi chuyển sang cảnh báo cháy. Trường dòng điện để trống khi bản ghi thiếu số đo. `--speed 4` tăng tốc xem lại gấp bốn lần và giữ timestamp gốc. Dừng bằng Ctrl+C. Nếu cổng đang được dùng bởi chính demo, mở địa chỉ trên. Để chạy phiên thứ hai, thêm `--port 1884 --http-port 8081`.

Trên một máy Ubuntu mới, cài `build-essential` và gói `venv` tương ứng với Python 3.11 hoặc 3.12. Từ thư mục repo, tạo môi trường một lần.

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r tools/requirements-lab.txt platformio==6.2.0
PYTHON=python sh tools/verify-local.sh
pio test -e native
pio run -e esp32dev -e esp32-local -e esp32-continuous -e esp32-sleep -e esp32-bringup -e esp32-mqtt-check
```

Trên Windows, có thể chạy nguyên bộ mô phỏng bằng Ubuntu trong WSL. Để biên dịch và nạp qua cổng COM, mở thư mục repo trong VS Code với PlatformIO, chọn môi trường tương ứng ở **Project Tasks → Build** hoặc **Upload**. Môi trường Python, sản phẩm biên dịch và thông tin Wi-Fi được tạo riêng trên từng máy.

## Thiết lập khi nhận kit

Dùng [sơ đồ KiCad và số đo thiết kế](../hardware/kicad/README.md) để đối chiếu tên chân trên module thực. Với firmware kiểm tra phần cứng, nối USB và dùng Serial Monitor ở 115200 baud. Gõ `I` để kiểm tra ACK tại 0x44 và 0x40, `L` để bật LED 300 ms, `B` để thử còi 300 ms. Ghi lại đúng model module, cực tính còi và DO. Nếu module còi kích mức thấp, đặt `#define BUZZER_ACTIVE_HIGH 0` trong `include/node_local.h` trước khi build.

```bash
pio run -e esp32-bringup -t upload
pio device monitor -b 115200
```

Sau bước kiểm tra, đóng monitor rồi nạp một trong bốn cấu hình vận hành.

| Môi trường PlatformIO | Dùng cho |
| --- | --- |
| `esp32-local` | Lấy mẫu, phân loại, bật còi/LED và ghi Serial, radio tắt. |
| `esp32dev` | Wi-Fi modem sleep. Khi có kết nối, gửi định kỳ 10 s ở NORMAL, 1 s ở các trạng thái còn lại. Phát sự kiện riêng khi trạng thái thay đổi. |
| `esp32-continuous` | Wi-Fi bật liên tục, telemetry mỗi 1 s. Dùng cùng tải cảm biến khi so sánh năng lượng. |
| `esp32-sleep` | Phép đo trên bàn. Sau lúc bật nguồn, ngủ sâu tối đa 60 s, thức sớm nếu GPIO33 ở mức thấp. Sau khi thức, chạy xử lý tại chỗ. Khi ngủ, thuật toán đa cảm biến dừng. |

Ví dụ nạp cấu hình xử lý tại chỗ bằng `pio run -e esp32-local -t upload`. Thu CSV theo [hướng dẫn phân tích](kiem-tra-csv.md). Qua Serial, `C` chọn log cảm biến, `P` chọn log công suất và `D` chọn chẩn đoán mỗi giây. Trong log `D`, `missed` đếm lần mất mẫu ước tính, `jitter_violations` đếm số khoảng lấy mẫu lệch từ 200 µs trở lên, `max_jitter_us` lưu sai lệch lớn nhất so với 10 000 µs. `dropped_csv` đếm mẫu bị bỏ khi hàng đợi Serial đầy. Cuối dòng có heap, phần stack trống tối thiểu của các tác vụ và mã trạng thái 0–3, `stack_mqtt=-1` khi tác vụ mạng tắt.

## Kết nối ESP32 tới dashboard

Đặt một broker MQTT cho phép thiết bị kết nối trong mạng LAN thí nghiệm. Broker tích hợp của lệnh `demo` chỉ lắng nghe trên loopback. Sao chép `examples/node_lan.example.h` thành `include/node_local.h` trên máy dùng để nạp. Môi trường `esp32-mqtt-check` dùng cấu hình ví dụ để kiểm tra liên kết đầy đủ thư viện radio trong CI. Thay ba giá trị ví dụ dưới đây bằng thông tin mạng thật và địa chỉ LAN của broker.

```cpp
#define NODE_SSID "ten-wifi"
#define NODE_PASSWORD "mat-khau-wifi"
#define NODE_BROKER_URI "mqtt://192.168.1.20:1883"
```

Nạp `esp32dev`, sau đó trên laptop chạy `python tools/lab.py dashboard --host 192.168.1.20`. Trang web vẫn ở `http://127.0.0.1:8080`. Cấu hình mặc định thiếu thông tin mạng sẽ chạy xử lý tại chỗ. Cấu hình LAN này dùng MQTT không mã hóa. Nguồn `esp32` phân biệt dữ liệu thiết bị với tên các bộ phát lại.

Thiết bị phát JSON lên `htn/fire_node/telemetry` và `htn/fire_node/alert`. Hàng đợi thông tin mới nhất dài một phần tử. Hàng đợi sự kiện có 16 phần tử, hoạt động độc lập với tác vụ lấy mẫu. QoS 0 có thể mất sự kiện khi mạng gián đoạn. Khi nối lại, thiết bị phát trạng thái hiện hành. Dashboard cập nhật mỗi 500 ms. Muốn xác minh độ trễ qua Wi-Fi, ghi timestamp tại chuyển trạng thái và tại subscriber với mốc thời gian đã đồng bộ.

## Đo năng lượng ở đầu nguồn 5 V

Ghi cấu hình tải, vị trí shunt, điện áp nguồn và thời lượng từng phép đo. Giữ nguyên tải khi so sánh hai chế độ Wi-Fi. Với deep sleep, ghi rõ jumper MQ-2 mở hay đóng và trạng thái GPIO33. Đo thêm một cặp cùng chế độ với jumper MQ-2 đóng/mở để ước lượng phần công suất của module. Khi dùng nguồn ngoài, rút USB cấp điện của board. Có thể dùng UART ngoài mức logic 3,3 V, chung GND, chỉ nối TX/RX/GND cho log.

Khi ESP32 đang chạy, có thể thu 80 mẫu INA219 ở 2 Hz bằng lệnh dưới. Đối chiếu điện áp và dòng trung bình với dụng cụ chuẩn. Log firmware làm tròn dòng đến mA. Các đỉnh Wi-Fi ngắn hơn chu kỳ thu cần dụng cụ có tốc độ lấy mẫu phù hợp. Khi ESP32 ngủ, dùng thiết bị đo độc lập có độ phân giải phù hợp để ghi `sleep.csv`.

```bash
python tools/capture_serial.py /dev/ttyUSB0 data/2026-12-21-kit01/power/local.csv --power --samples 80
```

Chuẩn bị `sleep.csv`, `local.csv`, `modem.csv` và `continuous.csv`, mỗi file có header `timestamp_ms,bus_mv,current_ma` và ít nhất 30 s số đo. Lệnh sau minh họa cú pháp. Thay tỷ lệ thời gian, dung lượng, điện áp cell và hiệu suất bằng giá trị của cấu hình khảo sát.

```bash
python tools/energy.py data/2026-12-21-kit01/power --duty 0.80 0.10 0.08 0.02 \
  --capacity-mah 2000 --cell-v 3.7 --efficiency 0.85 --plot build/power.png
```

Công cụ tích phân công suất tức thời theo thời gian bằng quy tắc hình thang. Thời lượng ước tính bằng năng lượng pin khả dụng (Wh) chia cho công suất trung bình theo tỷ lệ thời gian (W).

## Chạy firmware Xtensa bằng QEMU

Sau khi đã cài [QEMU Xtensa của Espressif](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/tools/qemu.html) và đưa `qemu-system-xtensa` vào PATH, thực hiện các lệnh sau tại thư mục repo. Có thể chỉ định đường dẫn tuyệt đối bằng `--qemu`. Công cụ kiểm tra tự ghép ROM nạp, bảng phân vùng và từng ảnh firmware vào flash tạm 4 MiB.

```bash
pio test -e esp32-unit --without-uploading --without-testing
pio run -e esp32-bringup -e esp32-sim
python tools/test_support/check_qemu.py
```

`esp32-unit` chạy Unity trên CPU Xtensa ảo. `esp32-bringup` nhận lệnh thử LED/còi qua UART và xác nhận đã thực hiện nhịp xung. `esp32-sim` dùng tác vụ FreeRTOS, timer và logic phân loại của firmware, liên kết bộ sinh tín hiệu vào vị trí driver cảm biến. Ảnh này dành riêng cho mô phỏng. Bài thử QEMU tắt timer watchdog của mô hình ảo vì thời gian chạy phụ thuộc máy chủ. Phép thử watchdog của sản phẩm dùng firmware thường trên kit.
