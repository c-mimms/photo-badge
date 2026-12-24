"""Pack pictures and videos for the badge, play them live, or store them.
usage: rwvideo.py play|save|test FILE [fps] [seconds] [name]"""
import ctypes as C, os, struct, subprocess, sys, time
from rwbulk import BulkBadge

SIDE, COLS, ROWS = 360, 90, 4
E = C.CDLL(os.path.join(os.path.dirname(os.path.abspath(__file__)), "rwenc.dylib"))
E.changed_blocks.argtypes = [C.c_char_p, C.c_char_p, C.c_int, C.c_int, C.c_int, C.c_char_p]
E.lz4_encode.argtypes = [C.c_char_p, C.c_int, C.c_char_p]


def piece(blocks, x, y, w, h):
    """One rectangle of 4 by 4 blocks, 8 bytes each. Positions are in blocks."""
    raw = b"".join(blocks[((y + r) * COLS + x) * 8:((y + r) * COLS + x + w) * 8] for r in range(h))
    z = C.create_string_buffer(len(raw) + len(raw) // 255 + 16)
    k = E.lz4_encode(raw, len(raw), z)
    flags, data = (3, z.raw[:k]) if k < len(raw) else (1, raw)
    return struct.pack("<4HB", x * 4, y * 4, w * 4, h * 4, flags) + data


def on_glass(x, y):
    """The screen is round. True if any part of this block shows."""
    dx, dy = (max(abs(v * 4 + 2 - SIDE / 2) - 2, 0) for v in (x, y))
    return dx * dx + dy * dy < (SIDE / 2 + 2) ** 2


def pack(frames, tolerance=0):
    """Lists of rectangles per frame. Blocks off the glass, or with no pixel value
    changed by more than the tolerance since they were last drawn, are left out."""
    glass = [on_glass(i % COLS, i // COLS) for i in range(COLS * COLS)]
    drawn, out = None, []
    for f in frames:
        enc = C.create_string_buffer(SIDE * SIDE // 2)
        E.encode_blocks(f, SIDE, SIDE, enc)
        changed = C.create_string_buffer(b"\1" * COLS * COLS, COLS * COLS)
        if drawn is None:
            drawn = C.create_string_buffer(f, len(f))
        else:
            E.changed_blocks(f, drawn, SIDE, SIDE, tolerance, changed)
        rects = []
        for y in range(0, COLS, ROWS):
            h = min(ROWS, COLS - y)
            cols = [x for x in range(COLS) if any(glass[r * COLS + x] and changed.raw[r * COLS + x] for r in range(y, y + h))]
            runs = []
            for x in cols:
                if runs and x - runs[-1][1] <= 3:
                    runs[-1][1] = x
                else:
                    runs.append([x, x])
            rects += [piece(enc.raw, a, y, b - a + 1, h) for a, b in runs]
        out.append(rects)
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
