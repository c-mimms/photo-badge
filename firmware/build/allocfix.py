import struct, sys
path = sys.argv[1]
d = bytearray(open(path, 'rb').read())
sh, = struct.unpack_from('<I', d, 32)
es, num, sx = struct.unpack_from('<HHH', d, 46)
S = [struct.unpack_from('<10I', d, sh + i * es) for i in range(num)]
base = S[sx][4]
hit = 0
for i, s in enumerate(S):
    n = d[base + s[0]:].split(b'\0', 1)[0].decode()
    if n == '.volatile_ram_code':
        assert s[1] == 1
        print(n, 'flags', hex(s[2]), '->', hex(s[2] | 6))
        struct.pack_into('<I', d, sh + i * es + 8, s[2] | 6)
        hit += 1
assert hit == 1
open(path, 'wb').write(d)
