import asyncio
from bleak import BleakScanner

async def main():
    found = await BleakScanner.discover(timeout=10, return_adv=True)
    for addr, (dev, adv) in sorted(found.items(), key=lambda kv: -kv[1][1].rssi):
        print(f"{adv.rssi:4d} {dev.name or adv.local_name or '-':28s} {addr} svc={adv.service_uuids} mfr={ {k: v.hex() for k, v in adv.manufacturer_data.items()} }")

asyncio.run(main())
