import asyncio, struct, sys, time
from bleak import BleakScanner, BleakClient

RX = "0000ae01-0000-1000-8000-00805f9b34fb"
TX = "0000ae02-0000-1000-8000-00805f9b34fb"
T0 = time.time()


def log(*a):
    print(f"{time.time() - T0:7.2f}", *a, flush=True)


class Badge:
    def __init__(self, client):
        self.c, self.buf, self.q = client, b"", asyncio.Queue()

    def on(self, _, d):
        self.buf += bytes(d)
        while len(self.buf) >= 4:
            if self.buf[0] != 0xB5:
                self.buf = self.buf[1:]
                continue
            n = self.buf[2] | self.buf[3] << 8
            if len(self.buf) < 4 + n:
                return
            f = self.buf[1], self.buf[4:4 + n]
            self.buf = self.buf[4 + n:]
            if f[0] in (0x80, 0x81, 0x90, 0x91):
                log("event", hex(f[0]), f[1].hex())
            else:
                self.q.put_nowait(f)

    async def write(self, data):
        """macOS drops writes when its queue is full. Its ready flag can also stick until the next write."""
        port = self.c._backend._peripheral
        step = self.c.services.get_characteristic(RX).max_write_without_response_size
        for i in range(0, len(data), step):
            late = time.time() + 0.1
            while not port.canSendWriteWithoutResponse() and time.time() < late:
                await asyncio.sleep(0.001)
            await self.c.write_gatt_char(RX, data[i:i + step], response=False)

    async def cmd(self, cmd, p=b"", timeout=5):
        await self.write(struct.pack("<BBH", 0xB5, cmd, len(p)) + p)
        try:
            return (await asyncio.wait_for(self.q.get(), timeout))[1]
        except asyncio.TimeoutError:
            log("no reply to", hex(cmd))
            return b""

    async def ram(self, a, n):
        out = b""
        while len(out) < n:
            k = min(512, n - len(out))
            r = await self.cmd(0x20, struct.pack("<IH", a + len(out), k))
            if not r:
                break
            out += r
        return out


async def connect():
    dev = await BleakScanner.find_device_by_filter(
        lambda d, ad: "QZ001" in (ad.local_name or d.name or "") or "Badge" == (ad.local_name or ""), timeout=60)
    if not dev:
        raise OSError("badge not found")
    log("found", dev.name)
    c = BleakClient(dev)
    await c.connect()
    b = Badge(c)
    await c.start_notify(TX, b.on)
    log("connected mtu", c.mtu_size)
    return b


async def main():
    b = await connect()
    log("echo", await b.cmd(1, b"hello"))
    log("info", (await b.cmd(2)).hex())
    for i in range(3):
        log("usb", (await b.ram(0x136564, 64)).hex())
        await asyncio.sleep(0.3)
    t = time.time()
    ring = await b.ram(0x19EB80, 0xE00)
    log("log bytes", len(ring), "in", round(time.time() - t, 2), "s")
    print(ring.decode("latin1"))
    for name, a in (("sie", 0xFD1800), ("phy", 0xFD6000), ("usb", 0xFD4A04), ("sofcnt", 0xFD4A30)):
        log(name, (await b.ram(a, 16)).hex())
    for i, col in enumerate((0xF800, 0x07E0, 0x001F, 0xFFFF)):
        r = await b.cmd(0x10, struct.pack("<HHHHBB", 90 * i, 0, 90, 360, col >> 8, col & 255))
        log("fill", r.hex())
    log("done")
    await b.c.disconnect()


if __name__ == "__main__":
    asyncio.run(main())
