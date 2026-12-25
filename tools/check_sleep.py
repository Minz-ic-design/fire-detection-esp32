"""Exercise schedule boundaries and real HTTP/MQTT configuration handoff.

The MQTT client below stands in for a device. This is not a hardware sleep test.
"""
from contextlib import ExitStack
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import threading
import time
from urllib.error import HTTPError
from urllib.request import Request, urlopen

import paho.mqtt.client as mqtt
from check_mqtt import LAB, free_port, stop_process, wait_for
from lab import Monitor, PREFIX, validate_sleep_config

ROOT = Path(__file__).resolve().parents[1]


def main():
    with TemporaryDirectory() as temporary, ExitStack() as stack:
        root = Path(temporary)
        binary = root / "policy"
        subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-Isrc",
                        "tools/test_support/check_sleep_policy.cpp", "-o", str(binary)], cwd=ROOT, check=True)
        subprocess.run([str(binary)], check=True)
        config_file = root / "sleep-config.json"
        config = dict(enabled=True, start_min=1320, end_min=360, quiet_s=60, utc_offset_min=420)
        for key, value in [("quiet_s", 0), ("start_min", 1440), ("end_min", 1320),
                           ("enabled", 1), ("quiet_s", 60.5), ("utc_offset_min", 900)]:
            try:
                validate_sleep_config(dict(config, **{key: value}))
            except ValueError:
                pass
            else:
                raise AssertionError((key, value))
        port, http = free_port(), free_port()
        while port == http:
            http = free_port()
        base = f"http://127.0.0.1:{http}"

        def spawn(mode):
            process = subprocess.Popen([sys.executable, LAB, mode, "--port", str(port),
                                        "--http-port", str(http), "--sleep-config", str(config_file)],
                                       stdout=subprocess.DEVNULL)
            stack.callback(stop_process, process)
            return process

        def snapshot():
            with urlopen(base + "/api/snapshot", timeout=1) as response:
                return json.load(response)

        def post(body, origin=base, expected=202):
            request = Request(base + "/api/sleep-config", data=json.dumps(body).encode(),
                              headers={"Content-Type": "application/json", "Origin": origin})
            try:
                response = urlopen(request, timeout=2)
            except HTTPError as error:
                response = error
            with response:
                assert response.status == expected, response.read()
                return json.load(response)

        broker = spawn("broker")
        dashboard = spawn("dashboard")
        wait_for(lambda: snapshot()["online"])
        assert snapshot()["sleep"]["desired"]["enabled"] is False
        with urlopen(base + "/sleep.js") as response:
            assert b"config_id" in response.read()
        post(config, origin="http://other.example", expected=403)
        post(dict(config, quiet_s=29), expected=400)
        desired = post(config)["desired"]
        assert snapshot()["sleep"]["device"] is None  # Saving is not an acknowledgement.
        assert Monitor(config_file).sleep_config == desired
        messages, lock = [], threading.Lock()

        def received(client, userdata, message):
            with lock:
                messages.append((message.topic, json.loads(message.payload), message.retain))

        def retained_config():
            with lock:
                return any(topic == PREFIX + "sleep/config" and data["id"] == desired["id"] and retained
                           for topic, data, retained in messages)

        device = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
        device.on_message = received
        device.on_connect = lambda client, *_: client.subscribe(PREFIX + "sleep/#", qos=1)
        device.connect("127.0.0.1", port)
        device.loop_start()
        stack.callback(device.loop_stop)
        stack.callback(device.disconnect)
        def delivered_config():
            with lock:
                return any(topic.endswith("/config") and data["id"] == desired["id"]
                           for topic, data, _ in messages)
        wait_for(delivered_config)
        # HTTP 202 means queued, not broker PUBACK. Resubscribe after the live
        # delivery before asserting retention, independent of publish timing.
        device.subscribe(PREFIX + "sleep/#", qos=1)
        try:
            wait_for(retained_config)  # Device can receive saved config after connecting later.
        except TimeoutError:
            raise AssertionError(messages)
        status = dict(supported=True, state="awake", config_id=desired["id"],
                      clock_synced=True, source="esp32", gas_wake=False, wake_cause=2)
        device.publish(PREFIX + "sleep/status", json.dumps(status), qos=1, retain=True).wait_for_publish(2)
        wait_for(lambda: snapshot()["sleep"]["device"])
        assert snapshot()["sleep"]["device"]["config_id"] == desired["id"]
        def clock_delivered():
            with lock:
                return any(topic.endswith("/clock") and abs(data["epoch_s"] - time.time()) < 3
                           for topic, data, _ in messages)
        try:
            wait_for(clock_delivered, timeout=35)
        except TimeoutError:
            raise AssertionError({"messages": messages, "snapshot": snapshot(), "now": time.time()})
        # A clock value must not be retained for a device to consume hours later.
        with lock:
            assert not any(topic.endswith("/clock") and retained for topic, _, retained in messages)
        device.publish(PREFIX + "sleep/status", json.dumps(dict(status, state="sleeping")),
                       qos=1, retain=True).wait_for_publish(2)
        wait_for(lambda: snapshot()["sleep"]["device"]["state"] == "sleeping")
        stop_process(dashboard)
        dashboard = spawn("dashboard")
        wait_for(lambda: snapshot()["online"])
        assert snapshot()["sleep"]["desired"] == desired
        stop_process(broker)
        wait_for(lambda: not snapshot()["online"])
        changed = post(dict(config, enabled=False))["desired"]
        assert changed["id"] != desired["id"]
        assert Monitor(config_file).sleep_config == changed
        spawn("broker")
        wait_for(lambda: snapshot()["online"])

        def config_delivered():
            with lock:
                return any(topic.endswith("/config") and data["id"] == changed["id"]
                           for topic, data, _ in messages)

        wait_for(config_delivered)
        print("PASS: real HTTP/MQTT saved config, pending vs acknowledged state, retained config, "
              "non-retained clock, broker/dashboard restart, validation and cross-origin rejection")
        print("Hardware sensor wake, RTC output levels and physical alarm/sleep cycle remain unverified.")


if __name__ == "__main__":
    main()
