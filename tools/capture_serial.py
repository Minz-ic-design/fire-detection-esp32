"""Capture a fire-node CSV stream from an ESP32 at 115200 baud."""
import argparse
from pathlib import Path
import time

HEADER = b"timestamp_ms,temp_c,humid_rh,mq2_mv,flame_raw_mv"


def capture(stream, samples):
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline:
        if stream.readline().rstrip(b"\r\n") == HEADER:
            break
    else:
        raise ValueError("Sau 15 s chưa thấy header CSV. Kiểm tra chế độ xuất CSV và cổng Serial.")

    rows = []
    for index in range(samples):
        line = stream.readline()
        if not line.endswith(b"\n"):
            raise ValueError(f"Thiếu dòng dữ liệu hoàn chỉnh ở mẫu {index + 1}.")
        row = line.rstrip(b"\r\n")
        if len(row.split(b",")) != 5 or row == HEADER:
            raise ValueError(f"Sai định dạng ở mẫu {index + 1}: {row[:100]!r}")
        rows.append(row)
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="Ví dụ /dev/ttyUSB0 hoặc COM3")
    parser.add_argument("output", type=Path, help="Tên file CSV mới")
    parser.add_argument("--samples", type=int, default=3000, help="Mặc định 3000 mẫu (~30 s ở 100 Hz)")
    args = parser.parse_args()
    if args.samples <= 0:
        parser.error("--samples phải dương.")
    if args.output.exists():
        parser.error(f"File đã tồn tại: {args.output}")
    try:
        import serial
    except ImportError:
        parser.exit(1, "Cần cài pyserial cho Python đang dùng.\n")
    try:
        with serial.Serial(args.port, 115200, timeout=2) as port:
            print("Đã mở cổng, đang chờ header CSV.", flush=True)
            rows = capture(port, args.samples)
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with args.output.open("xb") as output:
            output.write(b"\n".join([HEADER, *rows]) + b"\n")
    except (ValueError, OSError) as error:
        parser.exit(1, f"{error}\n")
    print(f"Đã ghi {len(rows)} mẫu vào {args.output}")


if __name__ == "__main__":
    main()
