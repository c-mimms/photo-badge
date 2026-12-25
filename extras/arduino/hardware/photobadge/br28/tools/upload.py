"""Stores a sketch on the badge and starts it: upload.py PORT SKETCH.bin"""
import os, struct, sys, time

here = os.path.dirname(os.path.realpath(__file__))
sys.path[:0] = [here, os.path.join(here, "../../../../../../tools")]
from rwlib import PROGRAM, Library
from rwusb import UsbBadge

NAME_LENGTH = 23


def stop_program(b):
    for _ in range(20):
        info = b.cmd(2)
        if info[26] != 3:
            return info
        b.cmd(0x46)
        time.sleep(0.3)
    sys.exit("The program on the badge did not stop. Press both bottom buttons, then upload again.")


def upload(port, path):
    data = open(path, "rb").read()
    name = os.path.basename(path).split(".ino")[0].upper()[:NAME_LENGTH]
    try:
        b = UsbBadge(port)
        b.cmd(0x45)
        info = stop_program(b)
    except (OSError, TimeoutError) as e:
        sys.exit(f"The badge did not answer on {port}: {e}")
    if info[0] | info[1] << 8 < 2:
        sys.exit("This badge has older firmware. Sketches need version 2 or later.")
    b.cmd(0x12, b"\1")
    lib = Library(b)
    old = [i for i in lib.items() if i["kind"] == PROGRAM and i["name"] == name]
    t = time.time()
    try:
        base = lib.add(PROGRAM, name, data)
    except OSError as e:
        sys.exit(f"Could not store the sketch: {e}")
    for item in old:
        lib.remove(item)
    index = [i["addr"] for i in lib.items()].index(base)
    b.send(0x34, bytes([index]))
    print(f"Stored {name} ({len(data)} bytes) in {time.time() - t:.1f} s and started it.")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    upload(*sys.argv[1:])
