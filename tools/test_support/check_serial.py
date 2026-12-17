"""Ubuntu virtual UART regression for both supported acquisition commands."""
import os
from pathlib import Path
import pty
import subprocess
import sys
from tempfile import TemporaryDirectory

capture = Path(__file__).resolve().parents[1] / "capture_serial.py"
with TemporaryDirectory() as tmp:
    for cmd, header, row in [
        (b"C", "timestamp_ms,temp_c,humid_rh,mq2_mv,flame_raw_mv", "120,26,60,600,2400"),
        (b"P", "timestamp_ms,bus_mv,current_ma", "500,5000,150")
    ]:
        master, slave = pty.openpty()
        path = Path(tmp) / cmd.decode()
        args = [sys.executable, str(capture), os.ttyname(slave), str(path), "--samples", "1"]
        if cmd == b"P":
            args.append("--power")
        with subprocess.Popen(args, stdout=subprocess.PIPE) as proc:
            assert proc.stdout.readline()
            assert os.read(master, 1) == cmd
            if cmd == b"P":
                # USB-UART can reset the ESP32 on open and lose the first command.
                assert os.read(master, 1) == cmd
            os.write(master, ("boot\r\n" + header + "\r\n" + row + "\r\n").encode())
            assert proc.wait(timeout=5) == 0
        os.close(master)
        os.close(slave)
        assert path.read_text().splitlines() == [header, row]
        assert subprocess.run(args, capture_output=True).returncode != 0
print("PASS: virtual serial acquisition, climate and power formats, overwrite protection")
