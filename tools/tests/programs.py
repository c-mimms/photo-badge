"""Loads programs, runs each one and measures frames per second.
usage: programs.py eye=192bdc sand=192424 ...   (name = address of "frames" from llvm-nm)"""
import struct, sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from rw import Wireless, add, link, show, stop
from rwlib import Library

b = link()
print("link:", "Bluetooth" if isinstance(b, Wireless) else "USB", flush=True)
b.cmd(0x45)
print("hardware display driver", b.cmd(0x12, b"\1").hex())
lib = Library(b)
for arg in sys.argv[1:]:
    name, _, at = arg.partition("=")
    add(lib, str(ROOT / f"programs/{name}.bin"))
    show(lib, name)
    count = lambda: struct.unpack("<I", b.cmd(0x20, struct.pack("<IH", int(at, 16), 4)))[0]
    time.sleep(1)
    n, t = count(), time.time()
    time.sleep(5)
    rate = (count() - n) / (time.time() - t)
    running = b.cmd(2)[26]
    stop(b)
    print(f"{name}: {rate:.1f} frames per second, mode {running} (3 expected), after stop {b.cmd(2)[26]} (1 expected)", flush=True)
