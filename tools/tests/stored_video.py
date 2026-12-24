"""Plays the stored videos named as arguments and measures their frame rate on the badge."""
import os, struct, sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from rwbulk import BulkBadge
from rwlib import Library

addr = next(int(l.split()[0], 16) for l in open(os.environ["BADGE_SYM"]) if l.split()[-1:] == ["video_tick.frame_idx"])
b = BulkBadge()
b.cmd(0x45)
names = [i["name"] for i in Library(b).items()]


def index():
    return struct.unpack("<I", b.cmd(0x20, struct.pack("<IH", addr, 4)))[0]


for name in sys.argv[1:]:
    b.cmd(0x34, bytes([names.index(name)]))
    time.sleep(0.5)
    last, shown, start = index(), 0, time.time()
    while time.time() - start < 5:
        now = index()
        if now != last:
            shown += 1
            last = now
        time.sleep(0.005)
    print(name, "frames per second", round(shown / (time.time() - start), 1), "mode", b.cmd(2)[26])
b.cmd(0x44, b"\0")
