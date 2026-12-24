"""Pack pictures and videos for the badge, play them live, or store them.
usage: rwvideo.py play|save|test FILE [fps] [seconds] [name]"""
import ctypes as C, os, struct, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
from rwbulk import BulkBadge

SIDE, BAND = 360, 16
E = C.CDLL(os.path.join(os.path.dirname(os.path.abspath(__file__)), "rwenc.dylib"))
E.lz4_encode.argtypes = [C.c_char_p, C.c_int, C.c_char_p]


def band(rgb, y):
    n = SIDE * BAND // 2
    if y + BAND > SIDE:
        n = SIDE * (SIDE - y) // 2
    h = n * 2 // SIDE
    raw = C.create_string_buffer(n)
    E.encode_blocks(rgb[y * SIDE * 3:(y + h) * SIDE * 3], SIDE, h, raw)
    z = C.create_string_buffer(n + n // 255 + 16)
    k = E.lz4_encode(raw.raw, n, z)
    flags, data = (3, z.raw[:k]) if k < n else (1, raw.raw)
    return struct.pack("<4HB", 0, y, SIDE, h, flags) + data


def pack(frames):
    """Lists of bands per frame. Bands that did not change are left out, except in the first frame."""
    with ThreadPoolExecutor() as pool:
        full = list(pool.map(lambda f: [band(f, y) for y in range(0, SIDE, BAND)], frames))
    out = [full[0]]
    for a, b in zip(full, full[1:]):
        out.append([q for p, q in zip(a, b) if p != q])
    return out


def load(path, fps, seconds):
    r = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-t", str(seconds), "-vf",
                        f"fps={fps},scale={SIDE}:{SIDE}:force_original_aspect_ratio=increase,crop={SIDE}:{SIDE}",
                        "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], capture_output=True, check=True).stdout
    n = SIDE * SIDE * 3
    return [r[i:i + n] for i in range(0, len(r), n)]


def message(bands):
    out = b""
    for i, m in enumerate(bands):
        p = bytes([i == len(bands) - 1]) + m
        out += b"\xb5" + struct.pack("<BH", 0x16, len(p)) + p
    return out


def play(b, packed, fps=0, ahead=2):
    t = time.time()
    waiting = 0
    for i, bands in enumerate(packed):
        if fps:
            time.sleep(max(0, t + i / fps - time.time()))
        if not bands:
            continue
        b.write(message(bands))
        waiting += 1
        while waiting >= ahead:
            assert b.wait(0x16) == b"\0"
            waiting -= 1
    while waiting:
        assert b.wait(0x16) == b"\0"
        waiting -= 1
    return time.time() - t


def stored(packed):
    out = b""
    for bands in packed:
        f = b"".join(struct.pack("<H", len(m)) + m for m in bands)
        out += struct.pack("<I", len(f)) + f
    return out


if __name__ == "__main__":
    from rwlib import Library
    what, path = sys.argv[1:3]
    fps = int(sys.argv[3]) if len(sys.argv) > 3 else 15
    seconds = float(sys.argv[4]) if len(sys.argv) > 4 else 5
    packed = pack(load(path, fps, seconds))
    size = sum(len(message(f)) for f in packed)
    print(len(packed), "frames,", size // len(packed), "bytes each")
    b = BulkBadge()
    b.cmd(0x12, b"\1")
    if what == "save":
        name = sys.argv[5] if len(sys.argv) > 5 else os.path.splitext(os.path.basename(path))[0].upper()
        Library(b).add(4, name, stored(packed), fps, len(packed))
    else:
        t = play(b, packed, 0 if what == "test" else fps)
        print(round(len(packed) / t, 1), "frames per second,", round(size / t / 1000), "kB per second")
