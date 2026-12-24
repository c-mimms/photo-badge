import subprocess, sys

url = sys.argv[1]
out = sys.argv[2]
rows = subprocess.run(["qrencode", "-t", "ASCII", "-m", "0", "-s", "1", url],
                      capture_output=True, text=True, check=True).stdout.splitlines()
rows = [r[::2] for r in rows if r]
n = len(rows)
bits = []
for r in rows:
    v = 0
    for i, c in enumerate(r):
        if c == "#":
            v |= 1 << i
    bits.append(v)
with open(out, "w") as f:
    f.write(f"#define QR_SIZE {n}\n")
    f.write("static const unsigned int qr_rows[QR_SIZE] = {\n")
    for v in bits:
        f.write(f"    0x{v:08x},\n")
    f.write("};\n")
print(n)
