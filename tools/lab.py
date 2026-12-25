"""Local MQTT bench, CSV publisher and monitoring/control dashboard."""
import argparse
import asyncio
from collections import deque
import csv
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import math
from pathlib import Path
import threading
import time
import uuid
from urllib.parse import urlsplit
from tempfile import TemporaryDirectory

from amqtt.broker import Broker
import paho.mqtt.client as mqtt
from analyze_captures import ROOT, build_replay, demo_inputs, read_input, replay_csv

PREFIX = "htn/fire_node/"
NUMERIC = ("temp", "rh", "dT", "mq2_mv", "flame_dc", "flicker", "curr_ma")


def validate_sleep_config(data):
    if not isinstance(data, dict) or type(data.get("enabled")) is not bool:
        raise ValueError("enabled must be a boolean")
    limits = {"start_min": (0, 1439), "end_min": (0, 1439),
              "quiet_s": (30, 86400), "utc_offset_min": (-720, 840)}
    result = {"enabled": data["enabled"]}
    for key, (low, high) in limits.items():
        if type(data.get(key)) is not int or not low <= data[key] <= high:
            raise ValueError(f"Invalid value for {key}")
        result[key] = data[key]
    if result["start_min"] == result["end_min"]:
        raise ValueError("Start and end times must differ")
    return result


class Monitor:
    def __init__(self, config_path=None):
        self.lock = threading.Lock()
        self.records = deque(maxlen=360)
        self.events = deque(maxlen=100)
        self.ready = threading.Event()
        self.last = None
        self.last_received_at = None
        self.rejected = 0
        self.client = None
        self.config_path = config_path
        self.sleep_status = None
        self.last_clock = 0
        self.sleep_config = dict(enabled=False, start_min=1320, end_min=360,
                                 quiet_s=60, utc_offset_min=420, id=str(uuid.uuid4()))
        if config_path and config_path.exists():
            saved = json.loads(config_path.read_text())
            self.sleep_config = dict(validate_sleep_config(saved), id=str(uuid.UUID(saved["id"])))

    def send_clock(self):
        # Laptop system time, never a retained timestamp that can be replayed later.
        if self.client and self.ready.is_set() and time.monotonic() - self.last_clock >= 5:
            self.last_clock = time.monotonic()
            self.client.publish(PREFIX + "sleep/clock", json.dumps({"epoch_s": time.time()}), qos=0)

    def send_sleep_config(self):
        if self.client and self.ready.is_set():
            with self.lock:
                payload = json.dumps(self.sleep_config)
            self.client.publish(PREFIX + "sleep/config", payload, qos=1, retain=True)

    def set_sleep_config(self, data):
        config = dict(validate_sleep_config(data), id=str(uuid.uuid4()))
        with self.lock:
            if self.config_path:
                self.config_path.parent.mkdir(parents=True, exist_ok=True)
                temporary = self.config_path.with_suffix(".tmp")
                temporary.write_text(json.dumps(config, indent=2) + "\n")
                temporary.replace(self.config_path)
            self.sleep_config = config
        self.send_sleep_config()
        self.send_clock()
        return config

    def receive(self, client, userdata, message):
        try:
            if len(message.payload) > 4096:
                raise ValueError("size")
            data = json.loads(message.payload)
            if message.topic == PREFIX + "sleep/status":
                if not isinstance(data, dict) or data.get("source") != "esp32" or \
                        data.get("state") not in ("awake", "sleeping") or \
                        type(data.get("supported")) is not bool:
                    raise ValueError("sleep status")
                json.dumps(data, allow_nan=False)
                with self.lock:
                    self.sleep_status = dict(data, received_at=time.time(), retained=bool(message.retain))
                if data["state"] == "awake":
                    self.send_clock()
                return
            if not isinstance(data, dict) or type(data["ts"]) is not int or data["ts"] < 0:
                raise ValueError("timestamp")
            if type(data["state"]) is not int or data["state"] not in range(4):
                raise ValueError("state")
            for key in NUMERIC:
                value = data[key]
                if value is None and key in ("curr_ma", "temp", "rh", "dT"):
                    continue
                if type(value) not in (float, int) or not math.isfinite(value):
                    raise ValueError(key)
            # Check optional fields too before caching an externally supplied payload.
            json.dumps(data, allow_nan=False)
            if not isinstance(data.get("source"), str):
                raise ValueError("source")
        except (KeyError, TypeError, ValueError, OverflowError, RecursionError):
            with self.lock:
                self.rejected += 1
            return
        with self.lock:
            if self.records and (data["source"] != self.records[-1]["source"] or
                                 data["ts"] < self.records[-1]["ts"]):
                self.records.clear()
            self.records.append(data)
            if message.topic == PREFIX + "alert":
                self.events.append(data)
            self.last = time.monotonic()
            self.last_received_at = time.time()

    def snapshot(self):
        with self.lock:
            age = None if self.last is None else time.monotonic() - self.last
            return {"online": self.ready.is_set(), "age_s": age, "rejected": self.rejected,
                    "telemetry_received_at": self.last_received_at,
                    "records": list(self.records), "events": list(self.events),
                    "sleep": {"desired": dict(self.sleep_config), "device": self.sleep_status,
                              "laptop_epoch_s": time.time(),
                              "laptop_utc_offset_min": int(time.localtime().tm_gmtoff / 60)}}

    def subscribe(self, host, port):
        client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
        def connected(c, userdata, flags, reason, properties):
            if not reason.is_failure:
                c.subscribe([(PREFIX + "telemetry", 0), (PREFIX + "alert", 0),
                             (PREFIX + "sleep/status", 1)])
        def subscribed(c, userdata, mid, reasons, properties):
            if all(not reason.is_failure for reason in reasons):
                self.ready.set()
                self.send_sleep_config()
                self.send_clock()
        client.on_connect = connected
        client.on_subscribe = subscribed
        client.on_disconnect = lambda *_: self.ready.clear()
        client.on_message = self.receive
        client.reconnect_delay_set(1, 5)
        self.client = client
        client.connect_async(host, port)
        client.loop_start()
        return client


def handler(monitor):
    class Handler(BaseHTTPRequestHandler):
        def respond_json(self, code, value):
            body = json.dumps(value, allow_nan=False).encode()
            self.send_response(code)
            self.send_header("Content-Type", "application/json")
            self.send_header("Cache-Control", "no-store")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def do_POST(self):
            if self.path != "/api/sleep-config":
                self.send_error(404)
                return
            origin = self.headers.get("Origin")
            if (origin and (urlsplit(origin).netloc != self.headers.get("Host") or
                            urlsplit(origin).scheme != "http")) or \
                    self.headers.get_content_type() != "application/json":
                self.respond_json(403, {"error": "Requests must originate from the local dashboard"})
                return
            try:
                length = int(self.headers.get("Content-Length", "0"))
                if not 0 < length <= 1024:
                    raise ValueError("Invalid request content length")
                config = monitor.set_sleep_config(json.loads(self.rfile.read(length)))
                self.respond_json(202, {"desired": config, "message": "Saved on host; waiting for ESP32 acknowledgement"})
            except (ValueError, TypeError, OverflowError, RecursionError) as error:
                self.respond_json(400, {"error": str(error)})
            except OSError:
                self.respond_json(500, {"error": "Failed to persist configuration on host"})

        def do_GET(self):
            if self.path == "/api/snapshot":
                body = json.dumps(monitor.snapshot(), allow_nan=False).encode()
                kind = "application/json"
            elif self.path == "/":
                body = (ROOT / "dashboard/index.html").read_bytes()
                kind = "text/html; charset=utf-8"
            elif self.path == "/sleep.js":
                body = (ROOT / "dashboard/sleep.js").read_bytes()
                kind = "text/javascript; charset=utf-8"
            else:
                self.send_error(404)
                return
            self.send_response(200)
            self.send_header("Content-Type", kind)
            self.send_header("Cache-Control", "no-store")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, *args):
            pass
    return Handler


def packets(binary, path, device_clock=False):
    rows = read_input(path, device_clock)
    samples = {row[0]:row for row in rows}
    frames = csv.DictReader(replay_csv(binary, rows).splitlines())
    previous = None
    last = None
    for f in frames:
        ts, state = int(f["timestamp_ms"]), int(f["state"])
        _, temp, rh, gas, _ = samples[ts]
        data = dict(ts=ts, temp=temp, rh=rh, mq2_mv=gas, dT=float(f["temp_rate_c_s"]),
                    flame_dc=float(f["flame_dc_mv"]), flicker=float(f["band_mv2"]),
                    curr_ma=None, bus_mv=None, state=state, climate_ok=True, source=path.stem)
        if previous is not None and state != previous:
            yield "alert", data
        if last is None or ts - last >= (1000 if state else 10000):
            yield "telemetry", data
            last = ts
        previous = state


def stream_files(paths, host, port, speed, repeat, stop, device_clock=False):
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / "replay"
        build_replay(binary)
        streams = [list(packets(binary, p, device_clock)) for p in paths]
        client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
        client.connect(host, port)
        client.loop_start()
        try:
            while not stop.is_set():
                for stream in streams:
                    start = time.monotonic()
                    for topic, data in stream:
                        delay = start + data["ts"] / 1000 / speed - stream[0][1]["ts"] / 1000 / speed
                        if stop.wait(max(0, delay - time.monotonic())):
                            return
                        msg = client.publish(PREFIX + topic, json.dumps(data), qos=1)
                        msg.wait_for_publish(timeout=5)
                        if not msg.is_published():
                            raise RuntimeError("MQTT publish timeout")
                if not repeat:
                    break
        finally:
            client.disconnect()
            client.loop_stop()


async def run(args):
    stop = threading.Event()
    broker = None
    if args.mode in ("broker", "demo"):
        broker = Broker({"listeners": {"default": {"type": "tcp", "bind": f"{args.bind}:{args.port}"}},
                         "plugins": {"amqtt.plugins.authentication.AnonymousAuthPlugin":
                                     {"allow_anonymous": True}}})
        await broker.start()
    monitor = Monitor((args.sleep_config or ROOT / "build/lab/sleep-config.json")
                      if args.mode == "dashboard" else None)
    server = subscriber = None
    try:
        if args.mode in ("demo", "dashboard"):
            subscriber = monitor.subscribe(args.host, args.port)
            server = ThreadingHTTPServer(("127.0.0.1", args.http_port), handler(monitor))
            threading.Thread(target=server.serve_forever, daemon=True).start()
            print(f"Dashboard http://127.0.0.1:{args.http_port}", flush=True)
        if args.mode in ("demo", "replay"):
            if args.mode == "demo" and not await asyncio.to_thread(monitor.ready.wait, 10):
                raise RuntimeError("Dashboard subscription timed out")
            paths = args.csv or demo_inputs(ROOT / "build/lab/synthetic")
            await asyncio.to_thread(stream_files, paths, args.host, args.port, args.speed,
                                    args.mode == "demo", stop, args.device_clock)
        else:
            while True:
                await asyncio.sleep(30)
                monitor.send_clock()
    finally:
        stop.set()
        if subscriber:
            subscriber.disconnect()
            subscriber.loop_stop()
        if server:
            server.shutdown()
            server.server_close()
        if broker:
            await broker.shutdown()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=["demo", "broker", "dashboard", "replay"])
    parser.add_argument("csv", nargs="*", type=Path)
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--bind", default="127.0.0.1", help="MQTT broker listener address")
    parser.add_argument("--port", type=int, default=1883)
    parser.add_argument("--http-port", type=int, default=8080)
    parser.add_argument("--sleep-config", type=Path, help="Persist dashboard sleep settings in this file")
    parser.add_argument("--speed", type=float, default=1.0)
    parser.add_argument("--device-clock", action="store_true")
    args = parser.parse_intermixed_args()
    if not math.isfinite(args.speed) or args.speed <= 0:
        parser.error("--speed must be positive")
    try:
        asyncio.run(run(args))
    except KeyboardInterrupt:
        pass
