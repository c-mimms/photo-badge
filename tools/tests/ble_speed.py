"""Paced Bluetooth speed: four 3,000-byte messages in flight, each answered by the badge."""
import asyncio, struct, sys, time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from rwble import connect, log


async def main():
    b = await connect()
    await asyncio.sleep(3)
    await b.cmd(0x45)
    msg = struct.pack("<BBHB", 0xB5, 0x16, 3000, 1) + bytes(2999)
    count, sent, got, t = 120, 0, 0, time.time()
    while got < count:
        while sent < count and sent - got < 4:
            await b.write(msg)
            sent += 1
        await asyncio.wait_for(b.q.get(), 6)
        got += 1
    log(round(count * len(msg) / (time.time() - t) / 1000, 1), "kB per second")
    await b.c.disconnect()


asyncio.run(main())
