import asyncio, sys
from bleak import BleakScanner, BleakClient
import badge

async def main():
    dev = await BleakScanner.find_device_by_filter(
        lambda d, a: (d.name or a.local_name or "").startswith("DZBJ-"), timeout=90)
    if not dev:
        print("badge not found"); return
    async with BleakClient(dev) as c:
        def on(_, raw):
            print("badge:", bytes(raw).hex(), "|", badge.parse_reply(bytes(raw)))
        await c.start_notify(badge.NOTIFY, on)
        await asyncio.sleep(2)
        frame = badge.pack(7, b'{"type":7}')
        print("sending", frame.hex())
        await c.write_gatt_char(badge.WRITE, frame, response=False)
        await asyncio.sleep(5)
asyncio.run(main())
