import sys

out = []
for line in open(sys.argv[1]):
    words = line.split()
    if not words:
        continue
    if words[0] == "delay":
        out += [0xFF, int(words[1])]
        continue
    vals = [int(w, 16) for w in words]
    out += [len(vals) - 1] + vals
out.append(0xFE)
body = ", ".join("0x%02x" % v for v in out)
print("static const unsigned char init_table[] = { %s };" % body)
