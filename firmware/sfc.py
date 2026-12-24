from enc import enc

def sfc(data, start, base, key):
    out = bytearray()
    pos = start
    end = start + len(data)
    while pos < end:
        block_start = pos - ((pos - base) % 32)
        block_end = min(block_start + 32, end)
        seed = (key ^ (((block_start - base) >> 2) & 0xFFFF)) & 0xFFFF
        stream = enc(bytes(32), seed)
        chunk = data[pos - start:block_end - start]
        skip = pos - block_start
        out += bytes(c ^ s for c, s in zip(chunk, stream[skip:]))
        pos = block_end
    return bytes(out)
