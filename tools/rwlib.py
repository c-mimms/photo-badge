import struct, sys, time

START, END, SECTOR, HEADER = 0x250000, 0x7E0000, 4096, 64
PROGRAM, PHOTO, VIDEO = 1, 2, 3


class Library:
    def __init__(self, badge):
        self.b = badge

    def read(self, addr, n):
        out = b""
        while len(out) < n:
            out += self.b.cmd(0x30, struct.pack("<IH", addr + len(out), min(4096, n - len(out))))
        return out

    def items(self):
        self.b.cmd(0x33)
        found, total = [], 1
        while len(found) < total:
            r = self.b.cmd(0x35, bytes([len(found)]))
            total = r[0]
            if len(r) < 53 and total:
                raise OSError("library list was cut short")
            for i in range(1, len(r), 52):
                addr, magic, kind, size, seq, name = struct.unpack_from("<I4sIII24s", r, i)
                found.append(dict(addr=addr, kind=kind, size=size, seq=seq, name=name.split(b"\0")[0].decode()))
        return found

    def ok(self, cmd, p):
        r = self.b.cmd(cmd, p, 4)
        if r != b"\0":
            raise OSError(f"command {cmd:#x} failed: {r.hex()}")

    def free_space(self, need, items):
        a = START
        for it in sorted(items, key=lambda i: i["addr"]):
            if it["addr"] - a >= need:
                return a
            a = it["addr"] + -(-(HEADER + it["size"]) // SECTOR) * SECTOR
        if END - a < need:
            raise OSError("library is full")
        return a

    def add(self, kind, name, data, arg0=0, arg1=0):
        items = self.items()
        seq = max((i["seq"] for i in items), default=0) + 1
        head = struct.pack("<4sIII24sII16x", b"BDG1", kind, len(data), seq, name.encode()[:23], arg0, arg1)
        base = self.free_space(HEADER + len(data), items)
        self.store(base, b"\xff" * HEADER + data[:SECTOR - HEADER])
        for i in range(SECTOR - HEADER, len(data), SECTOR):
            self.store(base + HEADER + i, data[i:i + SECTOR])
        self.store(base, head + data[:SECTOR - HEADER])
        self.b.cmd(0x33)
        return base

    def store(self, addr, data):
        """Erases, writes and checks one sector. After a lost packet it does that sector again."""
        for _ in range(8):
            try:
                self.ok(0x31, struct.pack("<I", addr))
                for i in range(0, len(data), 2048):
                    self.ok(0x32, struct.pack("<I", addr + i) + data[i:i + 2048])
                if self.b.cmd(0x30, struct.pack("<IH", addr, len(data)), 4) == data:
                    return
            except OSError:
                pass
            if hasattr(self.b, "resync"):
                self.b.resync()
        raise OSError("stored data does not match")

    def remove(self, item):
        self.ok(0x31, struct.pack("<I", item["addr"]))
        self.b.cmd(0x33)


def runs(pixels):
    out, i = bytearray(), 0
    while i < len(pixels):
        p, j = pixels[i:i + 2], i + 2
        while j < len(pixels) and j - i < 131070 and pixels[j:j + 2] == p:
            j += 2
        out += struct.pack("<H", (j - i) // 2) + p
        i = j
    return struct.pack("<I", len(out)) + out


if __name__ == "__main__":
    from rwbulk import BulkBadge
    lib = Library(BulkBadge())
    if sys.argv[1:2] == ["rm"]:
        for it in lib.items():
            if it["name"] in sys.argv[2:]:
                lib.remove(it)
    for it in lib.items():
        print(hex(it["addr"]), {1: "program", 2: "photo", 3: "video", 4: "video"}[it["kind"]], it["name"], it["size"], "bytes")
