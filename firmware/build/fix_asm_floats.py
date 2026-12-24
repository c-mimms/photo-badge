import re
import subprocess
import sys
import tempfile
from decimal import Decimal
from pathlib import Path

CLANG = "/work/tc/bin/clang"
AR = "/work/tc/bin/llvm-ar"
ASM_LINE = re.compile(r'asm (?:sideeffect )?(?:inteldialect )?"')
FLOAT_EXP = re.compile(r"(?<![\w.])(\d+(?:\.\d*)?|\.\d+)[eE]([-+]?\d+)f\b")


def plain_decimal(match):
    value = Decimal(match.group(1) + "e" + match.group(2))
    text = format(value, "f")
    if "." not in text:
        text += "."
    return text + "f"


def fix_ir(text):
    out = []
    changed = 0
    for line in text.split("\n"):
        if ASM_LINE.search(line) and FLOAT_EXP.search(line):
            line, n = FLOAT_EXP.subn(plain_decimal, line)
            changed += n
        out.append(line)
    return "\n".join(out), changed


def fix_archive(src, dst):
    with tempfile.TemporaryDirectory() as work:
        work = Path(work)
        names = subprocess.run([AR, "t", src], capture_output=True, text=True, check=True).stdout.split()
        subprocess.run([AR, "x", str(Path(src).resolve())], cwd=work, check=True)
        total = 0
        for name in set(names):
            member = work / name
            if member.read_bytes()[:2] != b"BC":
                continue
            ir = subprocess.run([CLANG, "-target", "pi32v2", "-x", "ir", "-S", "-emit-llvm", "-o", "-", str(member)],
                                capture_output=True, text=True, check=True).stdout
            fixed, changed = fix_ir(ir)
            if changed:
                ll = member.with_suffix(".fixed.ll")
                ll.write_text(fixed)
                subprocess.run([CLANG, "-target", "pi32v2", "-x", "ir", "-c", "-emit-llvm", "-o", str(member), str(ll)],
                               check=True)
                ll.unlink()
                print(f"{Path(src).name}: {name}: {changed} constants")
                total += changed
        if total:
            Path(dst).unlink(missing_ok=True)
            subprocess.run([AR, "rcs", str(Path(dst).resolve())] + names, cwd=work, check=True)
        return total


if __name__ == "__main__":
    grand = 0
    for archive in sys.argv[1:]:
        grand += fix_archive(archive, archive)
    print("TOTAL", grand)
