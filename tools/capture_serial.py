"""Capture a fire-node CSV stream from an ESP32 at 115200 baud."""
import argparse
from pathlib import Path
import time

HEADER = b"timestamp_ms,temp_c,humid_rh,mq2_mv,flame_raw_mv"


def capture(stream, samples, header=HEADER, command=b"C"):
    deadline = time.monotonic() + 15
    resend = 0
    while time.monotonic() < deadline:
        if time.monotonic() >= resend:
            stream.write(command)
            resend = time.monotonic() + 3
        if stream.readline().rstrip(b"\r\n") == header:
            break
    else:
        raise ValueError("CSV header not received within 15 s. Verify CSV mode and serial port.")

    rows = []
    for index in range(samples):
        line = stream.readline()
        if not line.endswith(b"\n"):
            raise ValueError(f"Incomplete line at sample {index + 1}.")
        row = line.rstrip(b"\r\n")
        if len(row.split(b",")) != len(header.split(b",")) or row == header:
            raise ValueError(f"Malformed row at sample {index + 1}: {row[:100]!r}")
        rows.append(row)
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="Serial port, e.g. /dev/ttyUSB0 or COM3")
    parser.add_argument("output", type=Path, help="Destination CSV file path")
    parser.add_argument("--samples", type=int, default=3000, help="Sample count (default 3000, ~30 s at 100 Hz)")
    parser.add_argument("--power", action="store_true", help="Capture timestamp_ms,bus_mv,current_ma at 2 Hz")
    args = parser.parse_args()
    if args.samples <= 0:
        parser.error("--samples must be positive.")
    if args.output.exists():
        parser.error(f"Output file already exists: {args.output}")
    try:
        import serial
    except ImportError:
        parser.exit(1, "pyserial is required in the active Python environment.\n")
    try:
        with serial.Serial(args.port, 115200, timeout=2) as port:
            print("Serial port opened; waiting for CSV header.", flush=True)
            header = b"timestamp_ms,bus_mv,current_ma" if args.power else HEADER
            rows = capture(port, args.samples, header, b"P" if args.power else b"C")
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with args.output.open("xb") as output:
            output.write(b"\n".join([header, *rows]) + b"\n")
    except (ValueError, OSError) as error:
        parser.exit(1, f"{error}\n")
    print(f"Wrote {len(rows)} samples to {args.output}")


if __name__ == "__main__":
    main()
