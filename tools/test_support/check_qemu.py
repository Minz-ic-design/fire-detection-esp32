"""Run the bring-up UART and Xtensa Unity suite on the Espressif ESP32 model."""
import argparse
import os
from pathlib import Path
import re
import selectors
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]


def exercise(machine, boot_app, profile, steps):
    folder = ROOT / ".pio/build" / profile
    with tempfile.TemporaryDirectory() as tmp:
        flash = Path(tmp) / "flash.bin"
        with flash.open("wb") as out:
            out.write(b"\xff" * (4 * 1024 * 1024))
            for addr, path in [(0x1000, folder/"bootloader.bin"), (0x8000, folder/"partitions.bin"),
                               (0xe000, boot_app), (0x10000, folder/"firmware.bin")]:
                out.seek(addr)
                out.write(path.read_bytes())
        command = [machine, "-machine", "esp32", "-nographic", "-monitor", "none",
                   "-smp", "2", "-global", "driver=timer.esp32.timg,property=wdt_disable,value=true", "-serial", "stdio", "-nic", "none", "-drive", f"file={flash},if=mtd,format=raw"]
        with subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, bufsize=0) as proc, selectors.DefaultSelector() as poll:
            poll.register(proc.stdout, selectors.EVENT_READ)
            log = bytearray()
            try:
                for send, match in steps:
                    if send:
                        proc.stdin.write(send)
                    start = len(log)
                    end = time.monotonic() + 25
                    while time.monotonic() < end:
                        if not poll.select(.25):
                            continue
                        chunk = os.read(proc.stdout.fileno(), 16384)
                        if not chunk:
                            raise RuntimeError(f"{profile}: QEMU stopped")
                        log.extend(chunk)
                        if re.search(match, log[start:]):
                            break
                    else:
                        raise RuntimeError(f"{profile}: UART did not match {match!r}, see build/{profile}-qemu.log")
            finally:
                proc.terminate()
                proc.wait(timeout=5)
                (ROOT / "build").mkdir(exist_ok=True)
                (ROOT / "build" / f"{profile}-qemu.log").write_bytes(log)
    print(f"PASS QEMU boot + UART: {profile}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", default="qemu-system-xtensa")
    parser.add_argument("--boot-app", type=Path,
                        default=Path.home()/".platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin")
    args = parser.parse_args()
    exercise(args.qemu, args.boot_app, "esp32-bringup",
             [(None, b"Bench commands:"),
              (b"L", b"Pulse complete"), (b"B", b"Pulse complete")])
    exercise(args.qemu, args.boot_app, "esp32-unit", [(None, b"13 Tests 0 Failures 0 Ignored")])
    exercise(args.qemu, args.boot_app, "esp32-sim",
             [(None, b"timestamp_ms,temp_c,humid_rh"), (b"D", rb",-1,0\r?\n"),
              (None, rb",-1,3\r?\n")])
