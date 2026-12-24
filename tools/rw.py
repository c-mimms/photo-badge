"""Manage the badge over USB or Bluetooth. It uses USB when the badge is plugged in.
Photos and videos are always stored compressed.

  rw.py list
  rw.py add FILE [NAME] [fps] [seconds] [tolerance]    a photo, a video, or a program (.bin)
  rw.py open NAME
  rw.py rm NAME ...

Bluetooth needs bleak: uv run --no-project --with bleak python tools/rw.py list"""
import asyncio, os, struct, sys, threading, time
from rwbulk import BulkBadge
from rwlib import PROGRAM, Library

PACKED = 4
KINDS = {1: "program", 2: "photo (uncompressed)", 3: "video (uncompressed)", 4: "photo or video"}


class Wireless:
    """The Bluetooth link with the same calls as the USB one."""

    def __init__(self):
        from rwble import connect
        self.loop = asyncio.new_event_loop()
        threading.Thread(target=self.loop.run_forever, daemon=True).start()
        self.badge = self.run(connect())

    def run(self, work):
        return asyncio.run_coroutine_threadsafe(work, self.loop).result()

    def cmd(self, c, p=b"", timeout=10):
        return self.run(self.badge.cmd(c, p, timeout))

    def write(self, data):
        self.run(self.badge.write(data))

    def resync(self):
        """A lost packet leaves the badge waiting for the rest of a message. Filler ends it."""
        self.write(b"\xff" * 4200)
        time.sleep(0.5)
        self.badge.buf = b""
        while not self.badge.q.empty():
            self.badge.q.get_nowait()

    def close(self):
        self.run(self.badge.c.disconnect())


def link():
    try:
        return BulkBadge()
    except OSError:
        return Wireless()


def add(lib, path, name=None, fps=15, seconds=4, tolerance=8):
    name = (name or os.path.splitext(os.path.basename(path))[0]).upper()
    if path.endswith(".bin"):
        kind, data, args = PROGRAM, open(path, "rb").read(), (0, 0)
    else:
        from rwvideo import load, pack, stored
        packed = pack(load(path, int(fps), float(seconds)), int(tolerance))
        kind, data, args = PACKED, stored(packed), (int(fps), len(packed))
    for it in lib.items():
        if it["name"] == name:
            lib.remove(it)
    t = time.time()
    lib.add(kind, name, data, *args)
    print(f"added {name}: {len(data)} bytes in {time.time() - t:.1f} s")


def show(lib, name):
    stop(lib.b)
    names = [i["name"] for i in lib.items()]
    lib.b.write(struct.pack("<BBHB", 0xB5, 0x34, 1, names.index(name.upper())))
    time.sleep(0.5)


def stop(b):
    """Stops the running program. The badge then also sends its late reply to "open"."""
    b.cmd(0x46)
    for _ in range(10):
        time.sleep(0.3)
        if isinstance(b, Wireless):
            while not b.badge.q.empty():
                b.badge.q.get_nowait()
        info = b.cmd(2)
        if len(info) > 26 and info[26] != 3:
            return
    raise OSError("the program did not stop")


if __name__ == "__main__":
    what, args = (sys.argv[1:2] or ["list"])[0], sys.argv[2:]
    if what not in ("list", "add", "open", "rm"):
        sys.exit(__doc__)
    b = link()
    b.cmd(0x45)
    b.cmd(0x12, b"\1")
    lib = Library(b)
    if what == "add":
        add(lib, *args)
    elif what == "open":
        show(lib, args[0])
    elif what == "rm":
        for it in lib.items():
            if it["name"] in [a.upper() for a in args]:
                lib.remove(it)
    if what != "open":
        for it in lib.items():
            print(f"{it['name']:<12}{KINDS[it['kind']]:<24}{it['size']:>9} bytes")
    if isinstance(b, Wireless):
        b.close()
