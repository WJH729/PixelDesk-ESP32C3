"""Reset the ESP32-C3 over its USB-Serial/JTAG port and capture the boot log.

Usage: python serial_capture.py [seconds]
Power-cycle alternative: no button press is needed; DTR/RTS emulate EN/GPIO9.
"""
import sys
import time
import pathlib
import serial

PORT = "COM4"
BAUD = 115200
OUT = pathlib.Path(__file__).resolve().parent / "c3-boot-log.txt"
SECONDS = float(sys.argv[1]) if len(sys.argv) > 1 else 18.0


def open_port():
    s = serial.Serial()
    s.port = PORT
    s.baudrate = BAUD
    s.timeout = 0.2
    s.dtr = False
    s.rts = False
    s.open()
    return s


buf = bytearray()
start = time.time()
s = None
try:
    s = open_port()
    # USB-JTAG reset: RTS controls EN. Assert low, release, then run.
    s.rts = True
    time.sleep(0.25)
    s.rts = False
    print("reset pulse sent")
except Exception as exc:  # noqa: BLE001
    print("open/reset failed:", exc)

while time.time() - start < SECONDS:
    try:
        if s is None:
            s = open_port()
            time.sleep(0.05)
        waiting = s.in_waiting
        if waiting:
            data = s.read(waiting)
            buf.extend(data)
            try:
                sys.stdout.write(data.decode("utf-8", "replace"))
                sys.stdout.flush()
            except Exception:  # noqa: BLE001
                pass
        else:
            time.sleep(0.02)
    except Exception:  # noqa: BLE001
        try:
            s.close()
        except Exception:  # noqa: BLE001
            pass
        s = None
        time.sleep(0.1)

try:
    if s is not None:
        s.close()
except Exception:  # noqa: BLE001
    pass

OUT.write_bytes(bytes(buf))
print(f"\n--- captured {len(buf)} bytes -> {OUT}")
