import glob
import os
import subprocess
import sys
import time
from mengli import crc16, scramble_blocks


def sg_devices():
    return sorted(glob.glob("/dev/sg*"))


def inquiry(dev):
    return subprocess.run(["sg_inq", dev], capture_output=True, text=True).stdout


def find(tag):
    for d in sg_devices():
        if tag in inquiry(d):
            return d
    return None


def cdb(cmd, args):
    body = cmd.to_bytes(2, "big") + args
    return body + b"\xff" * (16 - len(body))


def raw(dev, c, read=0, send=None):
    argv = ["sg_raw", "-t", "30"]
    if read:
        argv += ["-r", str(read), "-o", "/tmp/rt.in"]
    if send is not None:
        open("/tmp/rt.out", "wb").write(send)
        argv += ["-s", str(len(send)), "-i", "/tmp/rt.out"]
    argv += [dev] + ["%02x" % b for b in c]
    r = subprocess.run(argv, capture_output=True, text=True)
    ok = r.returncode == 0
    data = open("/tmp/rt.in", "rb").read() if read and ok and os.path.exists("/tmp/rt.in") else b""
    return ok, data, (r.stderr.strip().splitlines() or [""])[-1]


def mem_read(dev, addr, n):
    ok, data, err = True, b"", ""
    for off in range(0, n, 512):
        ok, part, err = mem_read_block(dev, addr + off, min(512, n - off))
        if not ok:
            break
        data += scramble_blocks(part)
    return ok, scramble_blocks(data), err


def mem_read_block(dev, addr, n):
    return raw(dev, cdb(0xFD07, addr.to_bytes(4, "big") + n.to_bytes(2, "big")), read=n)


def mem_write(dev, addr, data):
    result = None
    for off in range(0, len(data), 512):
        result = mem_write_block(dev, addr + off, scramble_blocks(data[off:off + 512]))
        if not result[0]:
            return result
    return result


def mem_write_block(dev, addr, data):
    args = addr.to_bytes(4, "big") + len(data).to_bytes(2, "big") + b"\x00" + crc16(data, 0).to_bytes(2, "little")
    return raw(dev, cdb(0xFB06, args), send=data)


def mem_jump(dev, addr, arg):
    return raw(dev, cdb(0xFB08, addr.to_bytes(4, "big") + arg.to_bytes(2, "big")), read=16)


def enter_uboot():
    dev = find("UBOOT")
    if dev:
        return dev
    normal = find("UDISK") or sg_devices()[0]
    raw(normal, bytes([0xFC, 0x0A]) + b"\xff" * 14, read=16)
    for _ in range(200):
        time.sleep(0.3)
        dev = find("UBOOT")
        if dev:
            return dev
    sys.exit("no UBOOT device")


def hexs(b):
    return b.hex(" ")


if __name__ == "__main__":
    mode = sys.argv[1]
    dev = enter_uboot()
    print("uboot", dev)
    if mode == "read":
        addr, n = int(sys.argv[2], 0), int(sys.argv[3], 0)
        ok, data, err = mem_read(dev, addr, n)
        print(ok, err)
        print("raw  ", hexs(data))
        print("unscr", hexs(scramble_blocks(data)))
    elif mode == "check":
        addr = int(sys.argv[2], 0)
        code = open(sys.argv[3], "rb").read()
        print("write", mem_write(dev, addr, code))
        ok, data, err = mem_read(dev, addr, len(code))
        back = scramble_blocks(data)
        bad = [i for i in range(len(code)) if i >= len(back) or back[i] != code[i]]
        print("readback", ok, len(back), "of", len(code), "mismatches", len(bad), "first", bad[:1])
    elif mode == "run":
        addr = int(sys.argv[2], 0)
        code = open(sys.argv[3], "rb").read()
        arg = int(sys.argv[4], 0) if len(sys.argv) > 4 else 0
        print("write", mem_write(dev, addr, code))
        ok, data, err = mem_read(dev, addr, len(code))
        print("readback", ok, hexs(data), "| unscr", hexs(scramble_blocks(data)))
        print("jump", mem_jump(dev, addr, arg))
        time.sleep(1)
        print("alive", find("UBOOT"), mem_read(dev, 0x120000, 16)[0])
