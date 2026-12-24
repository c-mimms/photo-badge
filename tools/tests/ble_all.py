"""Bluetooth checks: video files given as arguments, a small program, and the link through 75 s of sleep."""
import asyncio, struct, sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from rwble import connect, log
from rwlib import PROGRAM, Library
from rwvideo import load, message, pack


async def video(b, path):
    frames = [f for f in pack(load(path, 30, 2)) if f]
    size = sum(len(message(f)) for f in frames)
    t, waiting, bad = time.time(), 0, 0
    for f in frames:
        await b.write(message(f))
        waiting += len(message(f))
        sizes.append(len(message(f)))
        while waiting > 12000 or len(sizes) > 2:
            waiting -= sizes.pop(0)
            bad += (await asyncio.wait_for(b.q.get(), 10)) != (0x16, b"\0")
    while sizes:
        sizes.pop(0)
        bad += (await asyncio.wait_for(b.q.get(), 10)) != (0x16, b"\0")
    t = time.time() - t
    log(Path(path).name, len(frames), "frames,", size // len(frames), "bytes each:", round(len(frames) / t, 1),
        "frames per second,", round(size / t / 1000, 1), "kB per second, bad replies", bad)


sizes = []


class Sync:
    def __init__(self, badge, loop):
        self.badge, self.loop = badge, loop

    def run(self, work):
        return asyncio.run_coroutine_threadsafe(work, self.loop).result()

    def cmd(self, c, p=b"", timeout=10):
        return self.run(self.badge.cmd(c, p, timeout))


def program(badge, loop):
    s = Sync(badge, loop)
    lib = Library(s)
    for item in lib.items():
        if item["name"] == "BTPAINT":
            lib.remove(item)
    lib.add(PROGRAM, "BTPAINT", (ROOT / "programs/paint.bin").read_bytes())
    item = lib.items()[0]
    assert item["name"] == "BTPAINT", "the newest item is not first"
    s.run(badge.write(struct.pack("<BBHB", 0xB5, 0x34, 1, 0)))
    time.sleep(2)
    running = s.cmd(2)[26]
    s.cmd(0x46)
    time.sleep(0.5)
    while not badge.q.empty():
        badge.q.get_nowait()
    log("program mode while running (3 expected)", running, "after stop (1 expected)", s.cmd(2)[26])
    lib.remove(item)


async def main():
    b = await connect()
    await asyncio.sleep(1)
    await b.cmd(0x45)
    await b.cmd(0x12, b"\1")
    for p in sys.argv[1:]:
        await video(b, p)
    await asyncio.to_thread(program, b, asyncio.get_running_loop())
    info = await b.cmd(2)
    log("mode", info[26], "sleep", info[27])
    await b.cmd(0x44, b"\0")
    await b.cmd(0x43, b"\1")
    t = time.time()
    while time.time() - t < 75:
        await asyncio.sleep(5)
        if not b.c.is_connected:
            log("link lost after", round(time.time() - t))
            return
    t = time.time()
    log("after 75 s quiet: reply", await b.cmd(1, b"awake"), round(1000 * (time.time() - t)), "ms")
    await b.cmd(0x43, b"\0")
    await b.cmd(0x44, b"\1")
    await b.c.disconnect()


asyncio.run(main())
