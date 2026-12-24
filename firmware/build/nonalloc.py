import struct, sys, glob, os
def members(p):
    d = open(p, 'rb').read()
    if d[:4] == b'\x7fELF': yield os.path.basename(p), d; return
    if d[:8] != b'!<arch>\n': return
    o = 8; names = b''
    while o + 60 <= len(d):
        n = d[o:o+16].decode('latin1').strip(); z = int(d[o+48:o+58]); b = d[o+60:o+60+z]
        if n == '//': names = b
        elif n != '/' and b[:4] == b'\x7fELF':
            if n[0] == '/' and n[1:].isdigit(): n = names[int(n[1:]):].split(b'\n')[0].decode('latin1')
            yield n, b
        o += 60 + z + (z & 1)
for root in sys.argv[1:]:
    for dp, _, fs in os.walk(root):
        for f in fs:
            if not f.endswith(('.a', '.o')): continue
            for n, d in members(os.path.join(dp, f)):
                sh, = struct.unpack_from('<I', d, 32); es, num, sx = struct.unpack_from('<HHH', d, 46)
                S = [struct.unpack_from('<10I', d, sh + i*es) for i in range(num)]
                if not S: continue
                nm = lambda s: d[S[sx][4]+s[0]:].split(b'\0', 1)[0].decode('latin1')
                rel = {s[7]: s[5] for s in S if s[1] in (4, 9)}
                for i, s in enumerate(S):
                    k = nm(s)
                    if s[1] == 1 and not s[2] & 2 and s[5] and not k.startswith(('.debug', '.comment', '.note', '.llvm')):
                        print(f, n, k, 'size', s[5], 'reloc bytes', rel.get(i, 0))
