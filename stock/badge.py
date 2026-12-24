import asyncio, io, json, struct, sys
from bleak import BleakScanner, BleakClient
from PIL import Image, ImageOps

NOTIFY = "000001c2-0000-1000-8000-00805f9b34fb"
WRITE = "000001c1-0000-1000-8000-00805f9b34fb"
HEAD_APP_TO_DEVICE = 0xC0
TYPE_ALBUM = 6
FRAGMENT = 496
SIDE = 368


def checksum(frame_without_sum: bytes) -> int:
    return (256 - sum(frame_without_sum)) & 0xFF


def pack(type_: int, payload: bytes, total: int = 0, remaining: int = 0) -> bytes:
    head = bytes([HEAD_APP_TO_DEVICE, type_]) + struct.pack(">HHH", total, remaining, len(payload))
    body = head + payload
    return body + bytes([checksum(body)])


def album_frames(jpeg: bytes) -> list[bytes]:
    imb = (b"IMB\0" + struct.pack("<II", 0, len(jpeg) + 32)
           + bytes([11, 100]) + struct.pack("<HHHIIII", 0, SIDE, SIDE, 32, len(jpeg), 0, 0)
           + jpeg)
    payload = b'{"type":6,"data":' + imb + b"}"
    if len(payload) <= FRAGMENT:
        return [pack(TYPE_ALBUM, payload)]
    chunks = [payload[i:i + FRAGMENT] for i in range(0, len(payload), FRAGMENT)]
    return [pack(TYPE_ALBUM, c, len(chunks), len(chunks) - i - 1) for i, c in enumerate(chunks)]


def prepare_jpeg(path: str) -> bytes:
    img = ImageOps.exif_transpose(Image.open(path)).convert("RGB")
    img = ImageOps.fit(img, (SIDE, SIDE), Image.LANCZOS)
    out = io.BytesIO()
    img.save(out, "JPEG", quality=90)
    return out.getvalue()


def parse_reply(raw: bytes):
    if len(raw) < 6 or raw[0] != 0xA0 or sum(raw) & 0xFF:
        return None
    return raw[5:-1].decode("utf8", "replace")


async def connect_and_send(path: str, dry_run: bool):
    jpeg = prepare_jpeg(path)
    frames = album_frames(jpeg)
    print(f"jpeg {len(jpeg)} bytes -> {len(frames)} frames; waiting up to 90s for badge", flush=True)
    if dry_run:
        return
    dev = await BleakScanner.find_device_by_filter(
        lambda d, a: (d.name or a.local_name or "").startswith("DZBJ-"), timeout=90)
    if dev is None:
        sys.exit("badge not found: put it in pairing mode and close the phone app")
    info = {}

    def on_notify(_, data):
        text = parse_reply(bytes(data))
        print("badge:", text, flush=True)
        try:
            info.update(json.loads(text))
        except (TypeError, ValueError):
            pass

    async with BleakClient(dev, timeout=20) as c:
        await c.start_notify(NOTIFY, on_notify)
        await asyncio.sleep(2)
        needed_kb = -(-sum(len(f) for f in frames) // 1024)
        if info.get("freespace") is not None and needed_kb > info["freespace"]:
            sys.exit(f"not enough space: need {needed_kb} KB, badge has {info['freespace']} KB")
        gap = 0.025 if info.get("time_mode") == 1 else 0.06
        for i, f in enumerate(frames, 1):
            await c.write_gatt_char(WRITE, f, response=False)
            await asyncio.sleep(gap)
            if i % 20 == 0 or i == len(frames):
                print(f"sent {i}/{len(frames)}", flush=True)
        await asyncio.sleep(3)


if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if a != "--dry-run"]
    asyncio.run(connect_and_send(args[0], "--dry-run" in sys.argv))
