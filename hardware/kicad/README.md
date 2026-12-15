# Sơ đồ mạch KiCad

Ánh xạ chân ESP32 được khai báo trong [pinout.h](../../include/pinout.h). Khi dựng mạch, tạo project KiCad tên `fire-detection` ngay trong thư mục này. Lưu `.kicad_pro` và `.kicad_sch` cùng nhau.

Đặt nhãn tín hiệu theo tên trong `pinout.h` (ví dụ `PIN_MQ2_AO` ở phía ADC và `PIN_FLAME_DO` ở đường ngắt). Ghi điện áp nguồn và chiều tín hiệu trên sơ đồ. Nếu dùng thư viện ký hiệu riêng, lưu nó cạnh project và dùng đường dẫn tương đối với `${KIPRJMOD}`. Ghi phiên bản KiCad sử dụng trong tài liệu đi kèm sơ đồ.

Commit sơ đồ cùng thay đổi bảng chân nếu đổi GPIO. Git bỏ qua thiết lập cá nhân, file khóa và bản sao lưu tự động.
