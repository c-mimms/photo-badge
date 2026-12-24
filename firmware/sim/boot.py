import sys, re, struct, collections, json, bisect
sys.path.insert(0, "/work/isa/pi32v2-isa/tools/llvm")
import sim
from sim import CPU, Memory, M

app, rom, entry_log, limit = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4])
patches = dict((int(a, 16), int(b, 0)) for a, b in (p.split("=") for p in sys.argv[5:]))
BASE = 0x6000120
log = open(entry_log, "w")

class Mem(Memory):
    def __init__(self):
        super().__init__()
        self.cpu = None
        self.reads = collections.Counter()
        self.last = None
        self.seen = {}
    def io(self, a):
        return 0xF00000 <= a < 0x1000000 and not 0xF20000 <= a < 0xF28000
    def read(self, a, n):
        if a < 0x1000:
            log.write(f"NULLREAD {self.cpu.pc:#x} {a:#x}\n")
        v = super().read(a, n)
        if self.io(a) and self.cpu.live:
            if a in patches:
                v = patches[a].to_bytes(4, "little")[:n]
            insn = self.cpu.decode(self.cpu.pc)[0]
            if insn.id.startswith("ld"):
                key = (self.cpu.pc, a)
                count, step = self.seen.get(key, (0, -999))
                count = count + 1 if self.cpu.steps - step < 60 else 0
                self.seen[key] = (count, self.cpu.steps)
                if count // 40 % 2:
                    v = bytes(x ^ 0xFF for x in v)
                if count in (40, 4000, 40000):
                    log.write(f"POLL {self.cpu.pc:#x} {a:#x} {count}\n")
        return v
    def write(self, a, data):
        if self.io(a) and self.cpu.live:
            log.write(f"W {self.cpu.pc:#x} {a:#x} {int.from_bytes(data,'little'):#x}\n")
        if self.cpu.live and a < 0x100000:
            log.write(f"BADWRITE {self.cpu.pc:#x} {a:#x}\n")
        super().write(a, data)

c = CPU(); c.mem = Mem(); c.mem.cpu = c; c.live = False
c.mem.write(BASE, open(app, "rb").read())
for line in open(rom, errors="replace"):
    m = re.match(r"\s+([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)", line)
    if m:
        c.mem.write(int(m[1], 16), bytes.fromhex(m[2]))
c.mem.write(0x1A1000, struct.pack("<6I", 0x1A1100, 0, 0, 0, 0, 0))
c.R[0] = 0x1A1000
c.pc = BASE
c.live = True
trail = collections.deque(maxlen=40)
stops = collections.Counter()
while c.steps < limit:
    pc = c.pc
    trail.append(pc)
    if c.mem.read(pc, 8) == bytes(8):
        print("EMPTY CODE at", hex(pc)); break
    try:
        insn, raw, size = c.decode(pc)
        if insn.id in ("rep", "rep.i"):
            op = sim.check.operands(insn, raw)
            n = c.R[op["r"]] if "r" in op else op["n"]
            body = pc + size
            end = body + (op["n"] if "r" in op else op["b"])
            for _ in range(n):
                c.pc = body
                while body <= c.pc < end:
                    c.step()
            if "r" in op: c.R[op["r"]] = 0
            c.pc = end
            continue
        c.step()
        if insn.id.startswith("call"):
            log.write(f"C {pc:#x} {c.pc:#x}\n")
    except Exception as e:
        try:
            insn, raw, size = c.decode(pc)
            name = insn.id
        except Exception:
            print("STOP", hex(pc), type(e).__name__, e, [hex(x) for x in trail]); break
        stops[(hex(pc), name, str(e)[:80])] += 1
        log.write(f"SKIP {pc:#x} {name} {e}\n")
        op = sim.check.operands(insn, raw)
        if name == "li.sr_u32":
            v = [x for x in op.values() if isinstance(x, int)]
            if pc == BASE: c.sp = max(v)
            log.write(f"SR {op}\n")
        if c.after_then is not None and c.after_then[0] <= 0: c.after_then = None
        c.pc = pc + size
        if name.startswith("idle") or stops[(hex(pc), name, str(e)[:80])] > 5000: print("END at", hex(pc), name); break
print("steps", c.steps, "pc", hex(c.pc), "sp", hex(c.sp), "rets", hex(c.rets))
for k, v in stops.most_common(40): print(v, k)
print([hex(x) for x in trail][-24:]); print([hex(x) for x in c.R])
