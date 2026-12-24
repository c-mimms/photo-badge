import asyncio, re
from bleak import BleakScanner, BleakClient

NOTIFY = "000001c2-0000-1000-8000-00805f9b34fb"

def show(_, data: bytearray):
    raw = bytes(data)
    text = re.sub(rb"[^\x20-\x7e]", b".", raw).decode()
    print(f"RX {len(raw)}B hex={raw.hex()}\n   ascii={text}", flush=True)

async def main():
    dev = await BleakScanner.find_device_by_filter(lambda d, a: (d.name or a.local_name or "").startswith("DZBJ-"), timeout=15)
    print("found", dev)
    async with BleakClient(dev, timeout=20) as c:
        await c.start_notify(NOTIFY, show)
        print("subscribed; listening 12s", flush=True)
        await asyncio.sleep(12)

asyncio.run(main())
