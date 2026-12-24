import sys

def crc16(data, crc):
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) if crc & 0x8000 else crc << 1
            crc &= 0xFFFF
    return crc

MAGIC = "孟黎我爱你，玉林".encode("gb2312")

def scramble(block, key=0xFFFFFFFF):
    out = bytearray(block)
    crc = crc16((key >> 16).to_bytes(2, "little"), key & 0xFFFF)
    for i in range(len(out)):
        crc = crc16(MAGIC[i % len(MAGIC):i % len(MAGIC) + 1], crc)
        out[i] ^= crc & 0xFF
    return bytes(out)

def scramble_blocks(data, size=512):
    return b"".join(scramble(data[i:i + size]) for i in range(0, len(data), size))

if __name__ == "__main__":
    src, dst = sys.argv[1], sys.argv[2]
    open(dst, "wb").write(scramble_blocks(open(src, "rb").read()))
