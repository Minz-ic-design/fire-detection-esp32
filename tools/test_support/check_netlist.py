"""Validate the exported KiCad module interconnect against the specified nets."""
import re
import sys
from pathlib import Path
import xml.etree.ElementTree as ET

expected = {
    "3V3": "U1.3V3 U2.VCC U3.VCC U5.VCC BZ1.VCC C3.1",
    "GND": "U1.GND U2.GND U3.GND U4.GND U5.GND BZ1.GND C1.2 C2.2 C3.2 J1.- R2.2 D1.K",
    "BUZZ": "U1.D25 BZ1.SIG", "EXT_5V": "J1.+ U3.VIN+",
    "IR_ADC": "U1.D35 C1.1 R3.2", "IR_AO": "U5.AO R3.1", "IR_DO": "U1.D33 U5.DO",
    "LED_A": "D1.A R4.2", "LED_IO": "U1.D26 R4.1",
    "LOAD_5V": "U1.VIN U3.VIN- C2.1 J2.1",
    "MQ_ADC": "U1.D34 R1.2 R2.1", "MQ_AO": "U4.AO R1.1", "MQ_VCC": "J2.2 U4.VCC",
    "SCL": "U1.D22 U2.SCL U3.SCL", "SDA": "U1.D21 U2.SDA U3.SDA"
}
root = ET.parse(sys.argv[1])
passives = {"R1":"10k","R2":"10k","R3":"1k","R4":"1k","C1":"4.7uF","C2":"470uF","C3":"100nF"}
for ref, value in passives.items():
    assert root.findtext(f".//components/comp[@ref='{ref}']/value") == value, ref
actual = {net.get("name").lstrip("/"): {f"{n.get('ref')}.{n.get('pin')}" for n in net.findall("node")}
          for net in root.findall(".//nets/net")}
assert set(actual) == expected.keys(), actual.keys()
for name, pins in expected.items():
    assert actual[name] == set(pins.split()), (name, actual[name], pins)
print(f"PASS: {len(actual)} nets, {sum(map(len,actual.values()))} connected terminals")

header = (Path(__file__).resolve().parents[2] / "include/pinout.h").read_text()
for name, net in {"I2C_SDA":"SDA","I2C_SCL":"SCL","MQ2_AO":"MQ_ADC","FLAME_AO":"IR_ADC",
                  "FLAME_DO":"IR_DO","BUZZER":"BUZZ","ALARM_LED":"LED_IO"}.items():
    pin = re.search(rf"\bPIN_{name}\s*=\s*(\d+)", header)
    assert pin and f"U1.D{pin[1]}" in actual[net], (name, net)
print("PASS: seven passive values and seven firmware GPIO mappings")
