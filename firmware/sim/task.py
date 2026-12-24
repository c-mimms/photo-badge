import re
src = open("boot.py").read()
app_loader, loop = src.split("trail = collections.deque", 1)
import sys, struct
symfile, flashfile, areafile = sys.argv[5:8]
sys.argv = sys.argv[:5]
exec(app_loader)
patches[0xFD5504] = 0xFFFFFFFF

flash = open(flashfile, "rb").read()
area = open(areafile, "rb").read()
c.live = False
c.mem.write(0x6000000, area)
c.mem.write(0x1A1100, area[:32])
c.mem.write(0x1A1000, struct.pack("<IIIHHII", 0x1A1100, 0xB000, 0x6000000, 0, 0, 0, 0))
_w = c.mem.write
def watched(a, d):
    if c.live and a < 0x19FC00 and a + len(d) > 0x19EB80:
        kept_writes[(c.pc, a if a >= 0x19FB80 else 0x19EB80)] += 1
    _w(a, d)
kept_writes = collections.Counter()
c.mem.write = watched
c.live = True

names, addrs = {}, {}
for l in open(symfile):
    p = l.split(None, 2)
    if len(p) == 3 and not p[2].startswith(".L"):
        names.setdefault(int(p[0], 16), p[2].strip()); addrs.setdefault(p[2].strip(), int(p[0], 16))

def cstr(a, n=300):
    b = c.mem.read(a, n) if a >= 0x1000 else b""
    return b.split(b"\0")[0].decode("latin1")

def fmt(f, args):
    args = iter(args)
    def one(m):
        v = next(args, 0)
        k = m[0][-1]
        if k == "s": return cstr(v)
        if k in "xXp": return "%x" % v
        if k in "di": return str(v - (1 << 32) if v >> 31 else v)
        return str(v)
    return re.sub(r"%[-0-9.l]*[a-zA-Z]", one, f)

def say(s): print("%9d  %s" % (c.steps, s.strip().replace("\r", " ").replace("\n", " | ")), flush=True)
def stack(n=12): return list(struct.unpack("<%dI" % n, c.mem.read(c.sp, 4 * n)))
def h_printf(): say("LOG " + fmt(cstr(c.R[0]), c.R[1:4] + stack()))
def h_log(): say("LOG " + fmt(cstr(c.R[2]), c.R[3:4] + stack()))
def h_puts(): say("LOG " + cstr(c.R[0]))
def h_flash():
    a, n = c.R[2], c.R[3]
    c.live = False; c.mem.write(c.R[1], flash[a:a + n]); c.live = True
    say("FLASHREAD %#x len %#x" % (a, n)); return n
def h_id(): return 0xC86017
def note(name, r=0):
    def f():
        say("%s(%s) from %#x" % (name, ", ".join(hex(x) for x in c.R[:4]), c.rets)); return r
    return f
class Stop(Exception): pass
def h_reset():
    say("*** CHIP RESET called from %#x %s" % (c.rets, near(c.rets))); raise Stop
def near(a):
    k = [x for x in names if x <= a]
    return names[max(k)] if k else "?"
hooks = {"printf": h_printf, "log_print": h_log, "puts": h_puts, "put_buf": lambda: 0,
         "_norflash_read": h_flash, "p33_soft_reset": h_reset, "read_flash_id": note("read_flash_id"),
         "go_mask_usb_updata": note("ENTER DOWNLOAD MODE"), "exception_analyze": note("EXCEPTION")}
for n in ("_norflash_erase", "_norflash_write", "task_create", "request_irq", "sys_timer_add", "usr_timer_add",
          "os_taskq_post_msg", "os_taskq_post_type"):
    hooks[n] = note(n)
for n in ("os_mutex_create", "os_mutex_pend", "os_mutex_post", "os_sem_create", "os_sem_pend", "OSSemPost", "os_sem_set",
          "local_irq_disable", "local_irq_enable", "unmask_enter_critical", "unmask_exit_critical", "udelay", "mdelay",
          "delay_nops", "delay", "delay_tmr2_lrc", "os_time_dly", "wdt_clear"):
    hooks[n] = lambda: 0
hooks = {addrs[k]: v for k, v in hooks.items() if k in addrs}
START, WAIT = addrs["app_task_handler"], int(__import__("os").environ["WAIT"], 16)
in_task = False
trail = collections.deque(maxlen=40)
stops = collections.Counter()
visited = set()
hot = collections.Counter()
try:
    while c.steps < limit:
        pc = c.pc
        if pc == WAIT and not in_task:
            say("reached second-core wait; entering first task"); in_task = True
            c.pc = START; c.R[0] = 0; c.rets = 0xDEAD000; c.live = True; continue
        if in_task:
            if pc == 0xDEAD000: say("task returned"); break
            if pc in names and pc not in visited:
                visited.add(pc); log.write("F %d %s\n" % (c.steps, names[pc]))
            if pc in hooks:
                r = hooks[pc]()
                if r is not None: c.R[0] = r
                c.pc = c.rets; c.steps += 1; continue
            hot[pc] += 1
            if hot[pc] == 60000:
                say("STUCK at %#x in %s" % (pc, near(pc))); break
        trail.append(pc)
        try:
            insn, raw, size = c.decode(pc)
            if insn.id in ("rep", "rep.i"):
                op = sim.check.operands(insn, raw)
                n = c.R[op["r"]] if "r" in op else op["n"]
                body = pc + size; end = body + (op["n"] if "r" in op else op["b"])
                for _ in range(n):
                    c.pc = body
                    while body <= c.pc < end: c.step()
                if "r" in op: c.R[op["r"]] = 0
                c.pc = end; continue
            c.step()
        except Exception as e:
            try: insn, raw, size = c.decode(pc)
            except Exception:
                say("STOP %#x in %s %s" % (pc, near(pc), e)); print([hex(x) for x in trail]); break
            op = sim.check.operands(insn, raw)
            key = (hex(pc), insn.id, str(e)[:70]); stops[key] += 1
            if in_task and stops[key] == 1: say("SKIP %#x %s %s %s in %s" % (pc, insn.id, op, str(e)[:60], near(pc)))
            if pc == BASE: c.sp = max(x for x in op.values() if isinstance(x, int))
            if c.after_then is not None and c.after_then[0] <= 0: c.after_then = None
            c.pc = pc + size
except Stop: pass
print("steps", c.steps, "pc", hex(c.pc), near(c.pc), "rets", hex(c.rets), near(c.rets))
log.close()
for (p, a), n in sorted(kept_writes.items()): print("KEPT %#x %s -> %#x x%d" % (p, near(p), a, n))
print("BOOT", c.mem.read(0x19FBF0, 16).hex()); print("LOG", c.mem.read(0x19EB80, 60))
