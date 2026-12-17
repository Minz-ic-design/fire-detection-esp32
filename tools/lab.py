"""Local MQTT bench, CSV publisher and read-only monitoring dashboard."""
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
from tempfile import TemporaryDirectory

from amqtt.broker import Broker
import paho.mqtt.client as mqtt
from analyze_captures import ROOT, build_replay, demo_inputs, read_input, replay_csv

PREFIX = "htn/fire_node/"
NUMERIC = ("temp", "rh", "dT", "mq2_mv", "flame_dc", "flicker", "curr_ma")


class Monitor:
    def __init__(self):
        self.lock = threading.Lock()
        self.records = deque(maxlen=360)
        self.events = deque(maxlen=100)
        self.ready = threading.Event()
        self.last = None
        self.rejected = 0

    def receive(self, client, userdata, message):
        try:
            if len(message.payload) > 4096:
                raise ValueError("size")
            data = json.loads(message.payload)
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

    def snapshot(self):
        with self.lock:
            age = None if self.last is None else time.monotonic() - self.last
            return {"online": self.ready.is_set(), "age_s": age, "rejected": self.rejected,
                    "records": list(self.records), "events": list(self.events)}

    def subscribe(self, host, port):
        client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
        def connected(c, userdata, flags, reason, properties):
            if not reason.is_failure:
                c.subscribe([(PREFIX + "telemetry", 0), (PREFIX + "alert", 0)])
        def subscribed(c, userdata, mid, reasons, properties):
            if all(not reason.is_failure for reason in reasons):
                self.ready.set()
        client.on_connect = connected
        client.on_subscribe = subscribed
        client.on_disconnect = lambda *_: self.ready.clear()
        client.on_message = self.receive
        client.reconnect_delay_set(1, 5)
        client.connect_async(host, port)
        client.loop_start()
        return client


def handler(monitor):
    class Handler(BaseHTTPRequestHandler):
        def do_GET(self):
            if self.path == "/api/snapshot":
                body = json.dumps(monitor.snapshot(), allow_nan=False).encode()
                kind = "application/json"
            elif self.path == "/":
                body = (ROOT / "dashboard/index.html").read_bytes()
                kind = "text/html; charset=utf-8"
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
        broker = Broker({"listeners": {"default": {"type": "tcp", "bind": f"127.0.0.1:{args.port}"}},
                         "plugins": {"amqtt.plugins.authentication.AnonymousAuthPlugin":
                                     {"allow_anonymous": True}}})
        await broker.start()
    monitor = Monitor()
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
            await asyncio.Event().wait()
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
    parser.add_argument("--port", type=int, default=1883)
    parser.add_argument("--http-port", type=int, default=8080)
    parser.add_argument("--speed", type=float, default=1.0)
    parser.add_argument("--device-clock", action="store_true")
    args = parser.parse_intermixed_args()
    if not math.isfinite(args.speed) or args.speed <= 0:
        parser.error("--speed must be positive")
    try:
        asyncio.run(run(args))
    except KeyboardInterrupt:
        pass
