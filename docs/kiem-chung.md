# Báo cáo kiểm chứng trước khi lắp mạch

Đối tượng kiểm chứng là mã C dùng chung với firmware, driver qua bus giả lập, đường MQTT trên Ubuntu, firmware biên dịch cho ESP32 và sơ đồ đấu module Rev A. Số liệu thời gian phát hiện bên dưới dùng thời điểm bắt đầu tác động trong bản ghi tổng hợp. Độ trễ cảm biến vật lý, thời gian tới còi và dòng của board cần đo trên mẫu lắp.

## Kết quả thử nghiệm trên Ubuntu

| Phép thử | Điều kiện và kết quả |
| --- | --- |
| Biên dịch | Bốn firmware vận hành và firmware bring-up cho ESP32. Bản build liên kết đầy đủ Wi-Fi/MQTT với cấu hình LAN mẫu chiếm 920 285 byte flash và 45 872 byte RAM tĩnh theo PlatformIO. Biên dịch lõi bằng GCC và PlatformIO native, đạt 9/9 phép thử ở cả hai đường chạy. |
| ESP32 ảo | QEMU chạy bộ Unity Xtensa đạt 9/9, thực hiện lệnh UART L/B trên firmware bring-up và chạy firmware tích hợp với adapter cảm biến tổng hợp qua NORMAL → PRE_ALERT → FLAMING. Có lần trễ nhịp vượt 200 µs trên mô hình. Bài thử này kiểm chứng chức năng, chỉ tiêu jitter trên kit còn mở. Khi thử driver ADC/I²C thật trên mô hình thiếu ngoại vi, quá trình thu dữ liệu không hoàn tất. |
| Lửa có ngọn | 180/180 lần đạt FLAMING trong 3 s. Độ trễ nhỏ nhất 2,810 s, trung vị 2,865 s, lớn nhất 2,910 s. Thay đổi pha, thời điểm bắt đầu và tần số; tập có các trường hợp ở hai biên 1 Hz và 15 Hz. Đầu vào thử có độ dốc nhiệt 0,5 °C/s và IR xấp xỉ 200 mV biên độ đỉnh. |
| Nhiễu và chạy dài | 60/60 trường hợp ánh sáng đều, chỉ tăng nhiệt, IR dao động không tăng nhiệt, xung sáng ngắn, dao động 25 Hz kèm nhiệt hoặc chỉ tăng khí đều tránh được trạng thái cháy. Một bản ghi tổng hợp 30 phút gồm 180 000 mẫu, không báo cháy. PRE_ALERT là trạng thái theo dõi và chưa kích còi. |
| Chạy lại CSV | Năm bản ghi, mỗi bản 3 000 mẫu. Với tác động ở giây thứ 5, trường hợp khói chuyển SMOLDERING sau 9,07 s và trường hợp lửa chuyển FLAMING sau 2,83 s. |
| Driver | Kiểm tra giải mã nhiệt/ẩm, CRC hai từ dữ liệu, thiết bị không ACK, chiều dòng có dấu, dữ liệu INA219 chưa sẵn sàng, tràn thang và khôi phục kết nối. UART ảo xác minh thu CSV cảm biến và công suất sau khi mất lệnh đầu do reset. |
| Mạng | Qua broker MQTT TCP và HTTP thực trên loopback: nhận đủ 7 chuyển trạng thái từ 5 bản ghi, từ chối payload sai, phát hiện broker ngắt, vẫn phân loại tại chỗ trên PC, đăng ký topic và nhận lại trạng thái sau khi broker trở lại. Trong một lần chạy, lâu nhất 40,7 ms từ publish tới khi dữ liệu có ở API, trên 20 gói QoS 0. Ngân sách 100 ms được kiểm tra lại mỗi lần chạy. |
| Sơ đồ và mô phỏng analog | Xuất netlist KiCad và đối chiếu độc lập đủ 15 net, 50 đầu nối. Ngspice cho 2,500 V ở GPIO34 khi MQ-2 AO = 5,000 V. Lọc IR có tần số cắt 33,863 Hz, suy giảm 0,778 dB tại 15 Hz và 9,877 dB tại 100 Hz. Mô hình dùng linh kiện danh định, ngõ vào ADC lý tưởng. |
| Năng lượng | Kiểm tra tích phân mW từ CSV có kết quả biết trước, timestamp quay vòng, phát hiện mất mẫu và phép đổi Wh sang số giờ. Dashboard hiển thị giá trị khuyết khi dữ liệu giả lập không có số đo. |

## Thiết kế gắn với yêu cầu môn học

**Tín hiệu.** SHT30 cung cấp nhiệt độ/độ ẩm ở 2 Hz. Driver gửi lệnh `0x2400`, đọc hai từ 16 bit và xác minh CRC-8. MQ-2 phản ánh đáp ứng khí/khói bằng điện áp sau cầu chia, lấy trung bình 16 lần đọc. YG1006 dùng AO để đo biến thiên IR ở 100 Hz, DO dành cho đánh thức. Hệ thống dùng đặc trưng mV tương đối cho khí, các giá trị ppm cần hiệu chuẩn nồng độ độc lập. [Datasheet SHT3x-DIS](https://sensirion.com/media/documents/213E6A3B/63A5A569/Datasheet_SHT3x_DIS.pdf) · [Thông số MQ-2](https://www.winsen-sensor.com/product/mq-2.html)

**Thuật toán.** Mỗi cửa sổ IR dài 128 mẫu. Loại DC, nhân cửa sổ Hann, tính FFT và tổng năng lượng các bin 1–15 Hz. Cập nhật mỗi 8 mẫu (80 ms). Nhánh lửa dùng độ dốc nhiệt lọc với hằng số thời gian 1 s để bắt kịp cửa sổ xác nhận 2 s. Nhánh âm ỉ sử dụng nhiệt/ẩm/khí lọc EMA và tốc độ biến thiên trong lịch sử đến 5 s. Ngưỡng thử gồm mức sáng 1 600 mV (3 300 trừ IR thô), năng lượng 2 500 mV², tốc độ khí +20 mV/s, nhiệt +0,08 °C/s và ẩm −0,10 %RH/s. Khi thiếu mẫu IR, bộ xử lý thu lại cửa sổ và khởi động lại bộ đếm xác nhận. Khi lỗi nhiệt/ẩm, firmware giữ trạng thái cảnh báo gần nhất và báo lỗi, khả năng nhận ra một đám cháy mới bị hạn chế. Lúc khởi động, firmware chặn nhánh khí 180 s. Với MQ-2 Winsen, nhà sản xuất quy định gia nhiệt ít nhất 48 giờ cho điều kiện thử chuẩn. Phải xác định độ ổn định nền với đúng module sử dụng. [Điều kiện thử MQ-2](https://www.winsen-sensor.com/product/mq-2.html)

**Truyền không dây.** Timer đánh thức tác vụ ADC và DSP trên core 1 mỗi 10 ms. Tác vụ chậm đọc cảm biến, tác vụ mạng và Serial trao đổi dữ liệu bằng hàng đợi có giới hạn. Còi và LED lấy quyết định từ bộ phân loại trên thiết bị. TCP loopback kiểm chứng giao thức và khôi phục giữa các tiến trình PC. Với kit, phép đo tương ứng đi qua ESP32, điểm truy cập và broker.

**Ngân sách năng lượng sơ bộ.** Với riêng chip ESP32 hai nhân ở 3,3 V, 30–68 mA trong modem sleep ở 240 MHz tương ứng khoảng 99–224 mW. Mốc 10 µA trong deep sleep chỉ giữ RTC timer và RTC memory tương ứng khoảng 0,033 mW. RF TX 240 mA trong điều kiện 802.11b của datasheet tương ứng khoảng 792 mW tại thời điểm phát. Bộ gia nhiệt MQ-2 có công suất danh định tối đa 950 mW. Điện áp đo, dòng tĩnh của board, duty cycle radio, tải ngoại vi và trạng thái jumper quyết định công suất thực ở đầu vào 5 V. Cấu hình thức bằng GPIO33 cũng có thể làm thay đổi dòng ngủ. INA219 được cấu hình với giả thiết shunt R100 = 0,10 Ω, CAL = 4096 và 0,1 mA/LSB. Xác nhận trị số shunt trước khi chuyển dữ liệu sang đơn vị vật lý. [Datasheet ESP32, bảng công suất và dòng RF](https://documentation.espressif.com/esp32_datasheet_en.pdf) · [Thông số bộ gia nhiệt MQ-2](https://www.winsen-sensor.com/product/mq-2.html) · [Datasheet INA219](https://www.ti.com/lit/ds/symlink/ina219.pdf)

## Nghiệm thu trên mẫu lắp

| Hạng mục | Bằng chứng cần ghi |
| --- | --- |
| Nguồn, analog và I²C | Ảnh nhãn chân và shunt, điện áp các rail, điện áp điểm giữa R1/R2 khi đầu vào chuẩn 5 V, ACK tại 0x44/0x40, mức nghỉ và cực tính AO/DO/còi. |
| Lấy mẫu và FreeRTOS | Log D trong 30 phút với Wi-Fi hoạt động. Kiểm tra số lần lệch ≥200 µs, mẫu mất, hàng đợi Serial tràn, stack thấp nhất và reset/watchdog. Ghi cả log khi AP mất rồi hoạt động lại. |
| Phát hiện | Thu đủ 5 loại CSV thực. Dùng lượt riêng để chỉnh ngưỡng, rồi làm 5–10 lượt độc lập cho mỗi tình huống kiểm định. Lưu thời điểm kích thích, trạng thái, thời điểm còi tác động, báo giả/bỏ sót và phiên bản firmware. Đối chiếu giới hạn 3 s cho còi báo lửa có ngọn. |
| Wi-Fi và cảnh báo tại chỗ | Đo từ thời điểm chuyển trạng thái tới subscriber trên LAN với đồng hồ đồng bộ. Ngắt AP rồi broker riêng rẽ. Ghi còi/LED khi mất mạng và gói trạng thái đầu tiên sau nối lại. |
| Công suất | CSV sleep/local/modem/continuous và cặp đo riêng tải MQ-2. Ghi thời gian đo, độ phân giải và sai số dụng cụ. Tính mW trung bình, duty cycle, Wh và số giờ theo pin thực. |

Mẫu một dòng nhật ký cho mỗi lượt là `trial_id,firmware,scenario,expected,onset_ms,state,buzzer_ms,subscriber_ms,csv_file,notes`. Đối với lượt âm tính, PRE_ALERT được phép và còi phải tắt. Tỷ lệ phát hiện bằng số lượt cháy có báo chia số lượt cháy. Tỷ lệ báo giả bằng số lượt âm tính có báo chia số lượt âm tính. Tính độ trễ trên các lượt phát hiện thành công và báo riêng số lượt bỏ sót.

Lệnh tái lập, cách nối broker và thu số liệu năng lượng nằm trong [hướng dẫn vận hành](van-hanh.md). Các đánh giá thực địa và chứng nhận cho thiết bị an toàn cháy thuộc phạm vi riêng.
