"""Build the app area (flash 0xB000 to 0x13D000) for a rewrite app.bin.

usage: pack.py <stock flash image> <app.bin> <p11_code.bin> <out flash image>
Keeps the stock layout: same app area length, cfg_tool.bin in the same place.
The files after the app area are rebuilt as one unbroken chain.
"""
import struct, sys
from sfc import sfc

BASE, KEY, END = 0xB000, 0x14FA, 0x13D000
APP_OFF, APP_LIMIT, HEAD_LEN = 0x120, 0x1216E4, 0x121A8B
HDR = "<HHIIBBH16s"


def crc16(d, c=0):
    for b in d:
        c ^= b << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) & 0xFFFF if c & 0x8000 else (c << 1) & 0xFFFF
    return c


def header(dcrc, off, length, attr, res, last, name):
    body = struct.pack(HDR, 0, dcrc, off, length, attr, res, last, name)[2:]
    return struct.pack("<H", crc16(body)) + body


def parse(area, o):
    h = struct.unpack_from(HDR, area, o)
    if h[0] != crc16(area[o + 2:o + 32]):
        raise ValueError("bad header CRC at %#x" % o)
    return dict(dcrc=h[1], off=h[2], len=h[3], attr=h[4], res=h[5], last=h[6], name=h[7].split(b"\0")[0].decode())


def walk(area):
    """Follow both chains the way the firmware does. Returns {path: data}."""
    files, o = {}, 0x20
    while True:
        e = parse(area, o)
        if e["name"] in ("app.bin", "cfg_tool.bin"):
            d = area[e["off"]:e["off"] + e["len"]]
            assert crc16(d) == e["dcrc"], e["name"]
            files["app/" + e["name"]] = d
        if e["last"] == 1:
            break
        o += 32
    o = 0
    while True:
        e = parse(area, o)
        if o == 0:
            assert e["name"] == "app_area_head" and crc16(area[0x20:e["len"]]) == e["dcrc"]
        else:
            d = area[o + e["off"]:o + e["len"]]
            assert crc16(d) == e["dcrc"], e["name"]
            files["res/" + e["name"]] = d
        o += e["len"]
        if e["last"] == 1:
            return files, o


def pack(flash, app, p11):
    old = sfc(flash[BASE:END], BASE, BASE, KEY)
    old_files, old_end = walk(old)
    assert APP_OFF + len(app) <= APP_LIMIT
    area = bytearray(old)
    area[APP_OFF:APP_LIMIT] = app + b"\xff" * (APP_LIMIT - APP_OFF - len(app))
    area[0x20:0x40] = header(crc16(app), APP_OFF, len(app), 0x82, 255, 0, b"app.bin")
    h = parse(old, 0)
    area[0:0x20] = header(crc16(area[0x20:HEAD_LEN]), h["off"], HEAD_LEN, h["attr"], h["res"], 0, b"app_area_head")
    tone = parse(old, HEAD_LEN)
    assert tone["name"] == "tone"
    outer = [("p11_code.bin", p11), ("cfg_tool.bin", old_files["app/cfg_tool.bin"]),
             ("config.dat", old_files["res/config.dat"]), ("eq_cfg_hw.bin", old_files["res/eq_cfg_hw.bin"])]
    o = HEAD_LEN + tone["len"]
    for i, (name, d) in enumerate(outer):
        d += b"\xff" * (-len(d) % 4)
        area[o:o + 32] = header(crc16(d), 0x20, len(d) + 32, 0x82, 255, i == len(outer) - 1, name.encode())
        area[o + 32:o + 32 + len(d)] = d
        o += 32 + len(d)
    assert o <= END - BASE
    area[o:] = b"\xff" * (len(area) - o)
    files, end = walk(bytes(area))
    assert files["app/app.bin"] == app and files["res/p11_code.bin"][:len(p11)] == p11
    out = bytearray(flash)
    out[BASE:END] = sfc(bytes(area), BASE, BASE, KEY)
    assert out[:BASE] == flash[:BASE] and out[END:] == flash[END:] and len(out) == len(flash)
    return bytes(out), bytes(area), files


if __name__ == "__main__":
    flash, app, p11 = (open(p, "rb").read() for p in sys.argv[1:4])
    out, area, files = pack(flash, app, p11)
    open(sys.argv[4], "wb").write(out)
    if len(sys.argv) > 5:
        open(sys.argv[5], "wb").write(area)
    for k, v in files.items():
        print("%-22s %8d bytes" % (k, len(v)))
    ch = [s for s in range(0, len(out), 4096) if out[s:s + 4096] != flash[s:s + 4096]]
    print("sectors changed", len(ch), hex(ch[0]), "to", hex(ch[-1]))
