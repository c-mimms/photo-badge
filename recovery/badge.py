"""Badge flash tool. Runs on Linux, next to br28loader.bin. Waits for the badge and retries if it drops.

badge.py backup OUT            read all 8 MB
badge.py flash NEW [END]       print the crash record, make 0xB000 to END (hex, default 13d000) match NEW, restart
badge.py boot                  restart into the installed firmware
badge.py record                print the boot record and crash log
badge.py ram ADDR LEN OUT      save RAM (hex)
"""
import ctypes as C, fcntl, os, struct, sys, time
HERE = os.path.dirname(os.path.abspath(__file__))
from rt import cdb, mem_write_block, mem_jump, enter_uboot, find
import rt
from mengli import crc16

SEC, FIRST, SIZE = 0x1000, 0xB000, 0x800000

class Hdr(C.Structure):
    _fields_ = [("iid", C.c_int), ("dir", C.c_int), ("cmd_len", C.c_ubyte), ("mx_sb", C.c_ubyte), ("iovec", C.c_ushort),
                ("len", C.c_uint), ("buf", C.c_void_p), ("cmd", C.c_void_p), ("sense", C.c_void_p), ("timeout", C.c_uint),
                ("flags", C.c_uint), ("pack", C.c_int), ("usr", C.c_void_p), ("status", C.c_ubyte), ("masked", C.c_ubyte),
                ("msg", C.c_ubyte), ("sb_wr", C.c_ubyte), ("host", C.c_ushort), ("driver", C.c_ushort), ("resid", C.c_int),
                ("duration", C.c_uint), ("info", C.c_uint)]

def raw(dev, c, read=0, send=None):
    size = read or len(send or b"")
    buf = C.create_string_buffer(send if send is not None else b"", max(size, 1))
    cb = C.create_string_buffer(bytes(c), len(c))
    sense = C.create_string_buffer(32)
    h = Hdr(ord("S"), -3 if read else -2 if send is not None else -1, len(c), 32, 0, size,
            C.addressof(buf), C.addressof(cb), C.addressof(sense), 3000)
    try:
        fd = os.open(dev, os.O_RDWR)
        try: fcntl.ioctl(fd, 0x2285, h)
        finally: os.close(fd)
    except OSError as e:
        return False, b"", str(e)
    ok = h.status == 0 and h.host == 0 and h.driver & 15 == 0
    return ok, buf.raw[:size - h.resid] if read and ok else b"", "" if ok else "scsi error %d %d" % (h.status, h.host)

rt.raw = raw

def say(*a): print(*a, flush=True)
def be(v, n): return v.to_bytes(n, "big")
def cmd(c, args=b"", read=16, send=None): return raw(dev, cdb(c, args), read=read, send=send)

def alive(d):
    ok, part, _ = raw(d, cdb(0xFD05, be(0, 4) + be(256, 2)), read=256)
    return ok and len(part) == 256 and len(set(part)) > 2

def start_loader():
    d = find("UBOOT")
    if d and alive(d): return d
    d = enter_uboot()
    code = open(HERE + "/br28loader.bin", "rb").read()
    if not all(mem_write_block(d, 0x120000 + o, code[o:o + 512])[0] for o in range(0, len(code), 512)):
        sys.exit("loader upload failed")
    mem_jump(d, 0x120000, 1)
    for _ in range(300):
        d = find("UBOOT")
        if d and raw(d, cdb(0xFC0B, b""), read=16)[1][:3].strip(b"\0"): return d
        time.sleep(0.01)
    sys.exit("loader did not answer")

def read(op, addr, n):
    out = b""
    for off in range(0, n, 256):
        k = min(256, n - off)
        ok, part, err = cmd(op, be(addr + off, 4) + be(k, 2), read=k)
        if not ok or len(part) != k: sys.exit("read failed at %x: %s" % (addr + off, err))
        out += part
    return out

def write(op, addr, data):
    for off in range(0, len(data), 256):
        p = data[off:off + 256]
        if not cmd(op, be(addr + off, 4) + be(len(p), 2) + b"\0" + crc16(p, 0).to_bytes(2, "little"), read=0, send=p)[0]: return False
    return True

def run_ram(path):
    code = open(path, "rb").read()
    write(0xFB06, 0x130000, code)
    if read(0xFD07, 0x130000, len(code)) != code: sys.exit("ram upload mismatch")
    cmd(0xFB08, be(0x130000, 4) + be(0, 2))
    time.sleep(0.02)

def erase(s):
    if s < FIRST: sys.exit("refusing to touch the boot loader")
    cmd(0xFB01, be(s, 4))
    for _ in range(500):
        if read(0xFD05, s, SEC) == b"\xff" * SEC: return True
    return False

def put(s, d):
    for _ in range(3):
        if erase(s) and (d == b"\xff" * SEC or write(0xFB04, s, d)) and read(0xFD05, s, SEC) == d: return True
    return False

def record():
    b = read(0xFD07, 0x19FBF0, 16)
    say("record", b.hex(" ")); say("count %d stage %d last_stage %d" % (b[4], b[6], b[7]))
    c = read(0xFD07, 0x19F980, 0x150)
    w = struct.unpack("<84I", c)
    if w[0] == 0x48535243:
        say("faults %d resets %d cpu %d task %r" % (w[1], w[2], w[3], c[16:32].split(b"\0")[0]))
        say("regs", *["%x" % x for x in w[8:32]]); say("stack", *["%x" % x for x in w[32:64]])
        for i in range(min(w[2], 4)): say("reset from %x task %r" % (w[64 + i], c[272 + 16 * i:288 + 16 * i].split(b"\0")[0]))
    pos = int.from_bytes(b[8:12], "little") % 0xE00
    log = read(0xFD07, 0x19EB80, 0xE00)
    say((log[pos:] + log[:pos]).replace(b"\0", b"").decode("latin1"))

def flash(new, end):
    assert len(new) == SIZE and FIRST < end <= 0x1AE000
    head = read(0xFD05, 0, FIRST)
    if head != new[:FIRST]: sys.exit("this image has a different boot loader; nothing written")
    same = lambda s: read(0xFD05, s, SEC) == new[s:s + SEC]
    todo = [s for s in range(FIRST, end, SEC) if not same(s)]
    say(len(todo), "sectors differ", hex(todo[0]) if todo else "", hex(todo[-1]) if todo else "")
    if todo:
        run_ram(HERE + "/ram/unlock.bin")
        r = read(0xFD07, 0x130F00, 16)
        if not (r[0] == 0xA5 and r[7] == 0x5A and r[3] & 0x7C == 0 and r[4] == r[2]): sys.exit("unlock failed; nothing written")
        if todo != [FIRST] and not erase(FIRST): sys.exit("header erase failed")
        for i, s in enumerate([s for s in todo if s != FIRST] + [FIRST]):
            if not put(s, new[s:s + SEC]): sys.exit("SECTOR %x FAILED" % s)
            if i % 50 == 0: say("written", i + 1)
    if read(0xFD05, 0, FIRST) != head or not all(same(s) for s in range(FIRST, end, SEC)): sys.exit("verify failed")
    say("FLASH DONE")

def restart():
    code = open(HERE + "/ram/mark.bin", "rb").read()
    write(0xFB06, 0x130000, code)
    if read(0xFD07, 0x130000, len(code)) != code: sys.exit("ram upload mismatch")
    cmd(0xFB08, be(0x130000, 4) + be(0, 2))
    say("restarted")

def act():
    if what == "backup": open(args[0], "wb").write(read(0xFD05, 0, SIZE)); say("BACKUP DONE")
    elif what == "flash":
        record()
        flash(open(args[0], "rb").read(), int(args[1], 16) if len(args) > 1 else 0x13D000)
        restart()
    elif what == "boot": restart()
    elif what == "record": record()
    elif what == "ram": open(args[2], "wb").write(read(0xFD07, int(args[0], 16), int(args[1], 16))); say("RAM DONE")

what, args = sys.argv[1], sys.argv[2:]
while True:
    while not os.path.exists("/dev/sg0"): time.sleep(0.003)
    t = time.monotonic()
    if os.fork() == 0:
        dev = start_loader()
        run_ram(HERE + "/ram/wdt.bin")
        run_ram(HERE + "/ram/pinr.bin")
        act()
        say("finished in %.1f s" % (time.monotonic() - t))
        os._exit(0)
    if os.wait()[1] == 0: break
    say("stopped at %.2f s, trying again" % (time.monotonic() - t))
    while os.path.exists("/dev/sg0"): time.sleep(0.02)
