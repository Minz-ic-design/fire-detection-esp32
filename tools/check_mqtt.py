"""Real loopback MQTT and HTTP integration test, including broker restart."""
from contextlib import ExitStack
import json
from pathlib import Path
import socket
import subprocess
import sys
from tempfile import TemporaryDirectory
import time
from urllib.request import urlopen
import paho.mqtt.client as mqtt
from analyze_captures import demo_inputs, build_replay
from lab import PREFIX, packets

LAB = str(Path(__file__).with_name("lab.py"))


def wait_for(check, timeout=15):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        try:
            result = check()
            if result:
                return result
        except OSError:
            pass
        time.sleep(.04)
    raise TimeoutError(check)


def free_port():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def stop_process(proc):
    if proc.poll() is None:
        proc.terminate()
        proc.wait(timeout=8)


def main():
    port, http = free_port(), free_port()
    while http == port:
        http = free_port()
    address = f"http://127.0.0.1:{http}/api/snapshot"
    def snapshot():
        with urlopen(address, timeout=1) as response:
            return json.load(response)
    def spawn(stack, mode):
        proc = subprocess.Popen([sys.executable, LAB, mode, "--port", str(port),
                                 "--http-port", str(http)], stdout=subprocess.DEVNULL)
        stack.callback(stop_process, proc)
        return proc
    with TemporaryDirectory() as tmp, ExitStack() as stack:
        root = Path(tmp)
        paths = demo_inputs(root)
        broker = spawn(stack, "broker")
        spawn(stack, "dashboard")
        wait_for(lambda: snapshot()["online"])
        subprocess.run([sys.executable, LAB, "replay", "--speed", "200", "--port", str(port),
                        *map(str, paths)], check=True, timeout=25)
        wait_for(lambda: any(r["state"] == 3 for r in snapshot()["records"]))
        events = snapshot()["events"]
        assert [(e["source"], e["state"]) for e in events] == [
            (paths[i].stem, state) for i, states in enumerate([[], [1], [1, 0], [1, 2], [1, 3]])
            for state in states]
        assert all(e["curr_ma"] is None for e in events)
        stop_process(broker)
        wait_for(lambda: not snapshot()["online"])
        binary = root / "replay"
        build_replay(binary)
        offline = list(packets(binary, paths[-1]))
        assert any(topic == "alert" and row["state"] == 3 for topic, row in offline)
        spawn(stack, "broker")
        wait_for(lambda: snapshot()["online"])
        pub = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
        pub.connect("127.0.0.1", port)
        pub.loop_start()
        try:
            pub.publish(PREFIX + "alert", b'{"state":99}', qos=1).wait_for_publish(3)
            wait_for(lambda: snapshot()["rejected"] == 1)
            invalid = dict(offline[-1][1], extra=[float("nan")])
            pub.publish(PREFIX + "alert", json.dumps(invalid), qos=1).wait_for_publish(3)
            wait_for(lambda: snapshot()["rejected"] == 2)
            latest = dict(offline[-1][1], source="reconnect-test")
            pub.publish(PREFIX + "telemetry", json.dumps(latest), qos=1).wait_for_publish(3)
            wait_for(lambda: snapshot()["records"][-1]["source"] == "reconnect-test")
            delivery_ms = []
            for i in range(20):
                payload = dict(latest, ts=latest["ts"]+i+1)
                start = time.perf_counter()
                info = pub.publish(PREFIX+"alert", json.dumps(payload), qos=0)
                info.wait_for_publish(2)
                while snapshot()["records"][-1]["ts"] != payload["ts"]:
                    if time.perf_counter()-start > 2:
                        raise TimeoutError("alert delivery")
                    time.sleep(.002)
                delivery_ms.append(1000*(time.perf_counter()-start))
            print(f"Loopback publish → HTTP data available: max {max(delivery_ms):.1f} ms over 20 messages")
            assert max(delivery_ms) < 100
        finally:
            pub.disconnect()
            pub.loop_stop()
        print("PASS: five C replays → MQTT → HTTP, seven transitions; malformed input rejected; "
              "disconnect, offline C classification and resubscription verified.")


if __name__ == "__main__":
    main()
