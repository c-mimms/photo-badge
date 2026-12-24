def enc(buf, key=0xFFFF):
    b = bytearray(buf)
    for i in range(len(b)):
        b[i] ^= key & 0xFF
        key = ((key << 1) ^ (0x1021 if key & 0x8000 else 0)) & 0xFFFF
    return bytes(b)
