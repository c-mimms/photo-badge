import asyncio, struct, sys
from rwble import connect, log


async def main():
    prog = open(sys.argv[1], "rb").read()
    b = await connect()
    log("extend trial", await b.cmd(0x45, bytes([30])))
    info = await b.cmd(2)
    base = struct.unpack_from("<I", info, 6)[0]
    log("prog area", hex(base))
    for i in range(0, len(prog), 160):
        r = await b.cmd(0x21, struct.pack("<I", base + i) + prog[i:i + 160])
        if r != b"\0":
            log("write failed", i, r)
            return
    if await b.ram(base, len(prog)) != prog:
        log("verify failed")
        return
    for arg in sys.argv[2:]:
        r = await b.cmd(0x22, struct.pack("<II", base, int(arg)), 15)
        n = struct.unpack("<I", r)[0] if len(r) == 4 else 0
        w = await b.ram(0x122000, 4 * min(n, 512))
        log("run", arg, "->", n, " ".join(f"{x:x}" for x in struct.unpack(f"<{len(w) // 4}I", w)))
        log("state", (await b.ram(0x136564, 64)).hex())
        await asyncio.sleep(3)
    log("ring", "")
    print((await b.ram(0x19EB80, 0xE00)).decode("latin1"))
    log("done")
    await b.c.disconnect()

asyncio.run(main())
