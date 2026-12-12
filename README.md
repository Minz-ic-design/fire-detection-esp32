# Hệ thống báo cháy đa tín hiệu · Stage 0

Bộ khung cho ESP32 DevKit 30 chân, SHT30, MQ-2, cảm biến lửa analog và INA219. Mục tiêu của Stage 0 là kiểm tra cùng một thuật toán trên Ubuntu và biên dịch được cho ESP32. Các phép thử dùng tín hiệu tổng hợp. Kết quả đo dòng, thời gian đáp ứng và ngưỡng dùng cho mạch thật sẽ được bổ sung sau khi thu dữ liệu.

## 1. Chạy ngay trên Ubuntu

Mở Terminal bằng **Ctrl + Alt + T**, dán hai dòng sau rồi nhấn Enter.

```bash
cd /workspace/embedded_system/fire-detection-esp32
sh tools/test-host.sh
```

Dòng cuối mong đợi là **6/6 tests passed**. Lệnh này chỉ cần trình biên dịch C và thư viện toán chuẩn. Nếu một máy Ubuntu khác báo thiếu `cc`, cài bằng `sudo apt install build-essential` rồi chạy lại. Có thể chạy lại sau mỗi lần sửa mã.

| Ca thử | Điều được kiểm tra |
| --- | --- |
| normal_background | Các kênh ổn định cho trạng thái NORMAL |
| steady_bright_light | Ánh sáng mạnh và phẳng cho PRE_ALERT |
| band_selectivity | Sóng 7,8125 Hz có năng lượng trong dải, sóng 25 Hz có năng lượng trong dải gần 0 |
| smoldering_ramp | MQ-2 tăng cùng nhiệt độ cho SMOLDERING |
| flaming_requires_persistence | IR mạnh, có nhấp nháy và nhiệt tăng phải duy trì đủ 2 giây mới cho FLAMING |
| missing_window_restarts_timer | Gián đoạn lấy mẫu làm bắt đầu lại bộ đếm thời gian xác nhận |

## 2. Các file cần biết

| Đường dẫn | Dùng để làm gì |
| --- | --- |
| `include/pinout.h` | GPIO, địa chỉ I²C để đối chiếu với người giữ kit |
| `include/system_types.h` | 4 trạng thái và cấu trúc dữ liệu cho FreeRTOS Queue |
| `lib/dsp_logic/dsp_logic.c` và `.h` | Thuật toán C dùng chung, API cho người viết firmware |
| `test/test_dsp/test_main.c` | Tạo tín hiệu mẫu và kiểm tra kết quả |
| `src/main.cpp` | Firmware Stage 0 in một kết quả mô phỏng qua Serial |
| `hardware/kicad/` | Hướng dẫn lưu sơ đồ và thư viện EDA theo đường dẫn tương đối |
| `platformio.ini` | Cấu hình biên dịch cho PC và ESP32 |
| `.gitattributes` và `.gitignore` | Quy ước xuống dòng và danh sách file cục bộ Git bỏ qua |

## 3. Kiểm tra bằng PlatformIO trên Ubuntu hoặc Windows

1. Cài VS Code. Trong **Extensions**, tìm **PlatformIO IDE** của PlatformIO, bấm **Install** và đợi cài đặt xong.
2. Chọn **File → Open Folder** và mở thư mục **fire-detection-esp32** có `platformio.ini` ngay bên trong.
3. Ở thanh bên có biểu tượng PlatformIO, vào **Project Tasks → esp32dev → General → Build**. Máy tải toolchain lần đầu nên cần Internet. Bước Build chạy được khi chưa cắm kit. Dòng **SUCCESS** xác nhận firmware biên dịch được.
4. Để gõ lệnh, mở Command Palette (**Ctrl + Shift + P**), tìm **PlatformIO: New Terminal**. Chạy các lệnh bên dưới, mỗi lần một dòng.

```text
pio run -e esp32dev
pio test -e native
```

Lệnh thứ hai chạy 6 ca thử bằng Unity và cần trình biên dịch C/C++ cho máy tính. Ubuntu dùng `build-essential`. Trên Windows, nếu thiếu `gcc` hoặc `g++`, cài bộ GCC MinGW-w64 (chẳng hạn qua MSYS2 UCRT64), thêm thư mục `bin` tương ứng vào PATH rồi mở lại VS Code. Có thể kiểm tra bằng `gcc --version` và `g++ --version`. Riêng bước Build ESP32 dùng toolchain do PlatformIO tải.

Khi bạn giữ kit muốn thử firmware Stage 0 trên board phù hợp, chọn **Upload** rồi **Monitor** ở tốc độ 115200. Nhấn EN/Reset sau khi mở Monitor để thấy dòng `Stage 0 synthetic: IR=300 mV, band=0 mV^2`. Đây là kết quả từ cửa sổ dữ liệu hằng trong firmware. Driver đọc cảm biến thuộc giai đoạn tiếp theo.

## 4. Đưa dự án lên GitHub lần đầu (nhóm trưởng)

**Repo** là thư mục có lịch sử phiên bản, **commit** là một mốc lưu cục bộ, **push** gửi các mốc đó lên máy chủ. Bản bàn giao đã có commit Stage 0 trên nhánh `main`.

1. Trong thư mục dự án chạy `git status` và `git log -1 --oneline`. Bạn sẽ thấy nhánh `main` và commit đầu tiên.
2. Đăng nhập GitHub, chọn **New repository**, đặt tên **fire-detection-esp32**. Chọn **Private** nếu chỉ chia sẻ trong nhóm. Để trống các tùy chọn README, .gitignore và license vì máy bạn đã có lịch sử Git.
3. Trong Terminal, thay `TEN_TAI_KHOAN` bằng tài khoản hoặc tên tổ chức sở hữu repo rồi chạy:

```bash
git remote add origin https://github.com/TEN_TAI_KHOAN/fire-detection-esp32.git
git remote -v
git push -u origin main
```

`origin` là tên ngắn của repo trên GitHub. Kiểm tra URL ở dòng thứ hai trước khi push. Nếu đã đặt sai URL, sửa bằng `git remote set-url origin URL_DUNG`. Nếu Git yêu cầu xác thực, dùng trình quản lý thông tin đăng nhập hoặc token GitHub ở lời nhắc mật khẩu cho HTTPS. Giữ token ngoài code và nhóm chat.

4. Tải lại trang repo để thấy `platformio.ini`, `include/`, `lib/` và các file khác. Trong **Settings → Collaborators**, mời từng bạn vào repo và gửi họ URL.

## 5. Các bạn Windows lấy bản đầu tiên và cập nhật

Cài **Git for Windows** rồi mở PowerShell tại thư mục muốn chứa đồ án. Thay `TEN_TAI_KHOAN` trong lệnh dưới bằng tên thật trên URL nhóm trưởng gửi.

```powershell
git clone https://github.com/TEN_TAI_KHOAN/fire-detection-esp32.git
cd fire-detection-esp32
git status
```

**Clone** dùng một lần để tải cả dự án và lịch sử. Các lần sau, khi đã lưu xong phần việc hiện tại và thư mục làm việc sạch, cập nhật bằng:

```text
git switch main
git pull --ff-only
```

Mở thư mục vừa clone trong VS Code và làm theo mục 3. Git tự xử lý quy ước xuống dòng cho các file đã khai báo.

## 6. Gửi một thay đổi để nhóm trưởng duyệt

Ví dụ bạn phụ trách DSP vừa nhận việc chỉnh thuật toán. Bắt đầu từ nhánh main đã cập nhật, chạy:

```text
git switch -c feat/dsp
```

Sửa file, chạy lại test rồi xem chính xác những gì sẽ gửi. Ví dụ dưới áp dụng khi bạn đã sửa `dsp_logic.c`.

```text
git diff
git add lib/dsp_logic/dsp_logic.c
git diff --staged
git commit -m "Dieu chinh bo loc DSP"
git push -u origin feat/dsp
```

Nếu Git yêu cầu danh tính ở lần commit đầu tiên trên máy của bạn, đặt `git config user.name "Ten cua ban"` và `git config user.email "Email GitHub cua ban"` trong repo rồi chạy lại lệnh commit. Trên GitHub, chọn **Compare & pull request**, chọn nhánh đích **main** và mô tả ca thử đã chạy. Nhóm trưởng xem thay đổi, kiểm tra kết quả rồi merge. Sau đó các bạn cập nhật bằng hai lệnh ở mục 5.

## 7. Bàn giao cho nhóm phần cứng và firmware

Khởi tạo cấu trúc `EnvFilter` và `FireDetector` bằng zero. Gọi `dsp_update_env` khi có mẫu môi trường mới. Với kênh lửa, gom đủ 128 mẫu mV liên tiếp ở 100 Hz, gọi `dsp_flame_features`, sau đó gọi `dsp_classify` với thời điểm cuối cửa sổ. Bộ FFT chiếm khoảng 1 KiB mảng tạm trên stack ngoài dữ liệu của bên gọi. Cần kiểm tra stack và nhịp lấy mẫu khi tích hợp FreeRTOS.

Nhóm trưởng có thể yêu cầu TV2 gửi một CSV nền trước, dùng đúng header của kế hoạch:

```csv
timestamp_ms,temp_c,humid_rh,mq2_mv,flame_raw_mv
```

Dùng timestamp để kiểm tra khoảng cách mẫu khoảng 10 ms. Các hằng số ở đầu `dsp_logic.c` là giá trị khởi đầu cho thử nghiệm trên PC. Chốt chúng từ log có nhãn rồi đánh giá bằng các lần đo riêng. Trạng thái NORMAL trong Stage 0 chỉ mô tả kết quả của quy tắc phân loại. Việc phát hiện lỗi cảm biến và kiểm chứng độ tin cậy trên mạch thuộc giai đoạn tích hợp.
