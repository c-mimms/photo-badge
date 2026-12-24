import glob, os, select, struct, sys, termios, time, tty


class UsbBadge:
    def __init__(self, path=None):
        path = path or sorted(glob.glob("/dev/cu.usbmodem*"))[0]
        self.fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        tty.setraw(self.fd)
        a = termios.tcgetattr(self.fd)
        a[2] |= termios.CLOCAL
        termios.tcsetattr(self.fd, termios.TCSANOW, a)
        self.buf = b""
        self.events = []

    sent = 0

    def write(self, data):
        self.sent += len(data)
        view, end = memoryview(data), time.time() + 10
        while view:
            if time.time() > end:
                raise TimeoutError("badge stopped accepting data")
            if select.select([], [self.fd], [], 1)[1]:
                try:
                    view = view[os.write(self.fd, view[:4096]):]
                except BlockingIOError:
                    pass

    def read(self, timeout):
        return os.read(self.fd, 4096) if select.select([self.fd], [], [], timeout)[0] else b""

    def frame(self, timeout):
        end = time.time() + timeout
        while True:
            while self.buf and self.buf[0] != 0xB5:
                self.buf = self.buf[1:]
            if len(self.buf) >= 4:
                n = self.buf[2] | self.buf[3] << 8
                if len(self.buf) >= 4 + n:
                    f = self.buf[1], self.buf[4:4 + n]
                    self.buf = self.buf[4 + n:]
                    return f
            left = end - time.time()
            if left <= 0:
                raise TimeoutError("no reply")
            self.buf += self.read(left)

    def send(self, cmd, p=b""):
        self.write(struct.pack("<BBH", 0xB5, cmd, len(p)) + p)

    def wait(self, cmd, timeout=5):
        while True:
            c, p = self.frame(timeout)
            if c == cmd:
                return p
            self.events.append((c, p))

    def cmd(self, cmd, p=b"", timeout=5):
        self.send(cmd, p)
        return self.wait(cmd, timeout)

    def ram(self, a, n):
        out = b""
        while len(out) < n:
            out += self.cmd(0x20, struct.pack("<IH", a + len(out), min(512, n - len(out))))
        return out

    def blit(self, x, y, w, h, pix, chunk=2048):
        self.send(0x11, struct.pack("<4H", x, y, w, h) + pix[:chunk])
        for i in range(chunk, len(pix), chunk):
            self.send(0x15, pix[i:i + chunk])
        r = self.wait(0x11)
        if r != b"\0":
            raise RuntimeError(f"blit failed: {r.hex()}")


def rainbow(phase):
    row = bytearray()
    for x in range(360):
        v = (x + phase) % 360
        r, g, b = [(31, v * 63 // 120, 0), (31 - (v - 120) * 31 // 120, 63, 0), (0, 63 - (v - 240) * 63 // 120, (v - 240) * 31 // 120)][v // 120]
        row += struct.pack(">H", r << 11 | g << 5 | b)
    return bytes(row) * 360


if __name__ == "__main__":
    bulk = "bulk" in sys.argv
    if bulk:
        from rwbulk import BulkBadge
        b = BulkBadge()
    else:
        b = UsbBadge()
    source, ring_size = (2, 8192) if bulk else (0, 4096)
    print("echo", b.cmd(1, b"hello"))
    print("info", b.cmd(2).hex())
    print("keep 30 min", b.cmd(0x45, bytes([30])).hex())
    addr = {f[2]: int(f[0], 16) for f in (l.split() for l in open(os.environ["BADGE_SYM"])) if len(f) == 3}

    def head():
        return struct.unpack("<I", b.ram(addr["rings"] + 16 * source, 4))[0]

    def speed(n):
        h0, s0 = head(), b.sent
        frames = [rainbow(i * 18) for i in range(n)]
        t = time.time()
        try:
            for f in frames:
                b.blit(0, 0, 360, 360, f)
        except TimeoutError as e:
            print("FAILED:", e)
        else:
            d = time.time() - t
            print(f"{n} frames of {len(f)} bytes in {d:.2f} s = {n * len(f) / d / 1000:.0f} kB per second, {n / d:.1f} frames per second")
        h1 = head()
        print("bytes lost, modulo the ring size:", (b.sent - s0 - (h1 - h0)) % ring_size, "blit_left", b.ram(addr["blit_left"], 4).hex())
        print("packets, empty:", struct.unpack("<2I", b.ram(addr["usb_packets"] + 8 * source, 8)))

    def intact():
        base = struct.unpack("<I", b.ram(addr["rings"] + 16 * source + 12, 4))[0]
        frame = rainbow(0)
        b.blit(0, 0, 360, 360, frame)
        h, ring = head(), b.ram(base, ring_size)
        stream = b"".join(struct.pack("<BBH", 0xB5, 0x15, len(frame[i:i + 2048])) + frame[i:i + 2048] for i in range(2048, len(frame), 2048))
        got = (ring[h:] + ring[:h])[2048:-64]
        print("received bytes match what was sent:", got in stream)

    def fill():
        t = time.time()
        r = b.cmd(0x10, struct.pack("<HHHHBB", 0, 0, 360, 360, 0x07, 0xE0))
        print("fill", r.hex(), round(time.time() - t, 3), "s")

    def replies(n):
        base, good = b.ram(addr["rings"] + 12, 4), 0
        for i in range(n):
            try:
                good += len(b.cmd(0x20, base + b"\0\2", 1)) == 512
            except TimeoutError:
                b.buf = b""
        print(f"512-byte replies: {good} of {n} complete")

    replies(300)
    fill()
    speed(5)
    if "hw" in sys.argv:
        print("hardware driver", b.cmd(0x12, b"\1").hex())
        fill()
        speed(20)
    intact()
