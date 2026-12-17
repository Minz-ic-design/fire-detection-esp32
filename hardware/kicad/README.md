# Sơ đồ nối module · Rev A

[Sơ đồ PDF](fire-node.pdf) · [Nguồn KiCad 7](fire-node.kicad_sch) · [Ánh xạ GPIO](../../include/pinout.h)

Các nhãn cùng tên trên sơ đồ thuộc cùng một net. Số hiệu chân của các khối module là ký hiệu in trên đầu nối. Sơ đồ mô tả kết nối breadboard và dùng ký hiệu module nhúng trong file KiCad.

- R1 và R2 bằng 10 kΩ. MQ-2 AO qua R1 đến GPIO34, R2 nối GPIO34 xuống GND. Với nguồn tín hiệu lý tưởng 5 V, GPIO34 nhận 2,50 V. Khi ghi CSV, `mq2_mv` là điện áp **sau cầu chia**.
- R3 (1 kΩ) và C1 (4,7 µF) lọc Flame AO trước GPIO35. Tần số cắt danh định 33,86 Hz. Ở 100 Hz mức suy giảm gần 9,88 dB. Nguồn tín hiệu, tải ADC, dung sai và nhiễu môi trường cần được kiểm tra trên mẫu lắp.
- J2 tháo được để đo chế độ ngủ khi ngắt tải MQ-2. Nguồn J1 cấp qua INA219 đến `LOAD_5V`. Khi cấp USB để nạp firmware, ngắt nguồn J1. Khi đo điện từ nguồn ngoài, rút cáp USB cấp điện cho board. Để quét I²C, VCC logic của INA219 dùng 3V3.
- Module còi dùng đầu vào điều khiển tương thích 3,3 V. Cấu hình cực tính qua `BUZZER_ACTIVE_HIGH` sau khi đối chiếu với module.
- Trước khi nối MQ-2 AO và GPIO34, kiểm tra riêng cầu chia với đầu vào 5,00 V. Đo điểm giữa so với GND, kỳ vọng khoảng 2,50 V, rồi ngắt nguồn trước khi nối lại ADC. Kiểm tra nhãn VIN/3V3 trên đúng board đang dùng.

Từ thư mục gốc:

```sh
python3 tools/test_support/check_spice.py
mkdir -p build
kicad-cli sch export netlist --format kicadxml -o build/fire-node.xml hardware/kicad/fire-node.kicad_sch
python3 tools/test_support/check_netlist.py build/fire-node.xml
```
