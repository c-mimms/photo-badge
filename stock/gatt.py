import asyncio, sys
from bleak import BleakClient

ADDR = sys.argv[1]

async def main():
    async with BleakClient(ADDR, timeout=20) as c:
        print("connected, mtu:", c.mtu_size)
        for s in c.services:
            print(f"SERVICE {s.uuid}  {s.description}")
            for ch in s.characteristics:
                val = ""
                if "read" in ch.properties:
                    try:
                        val = bytes(await c.read_gatt_char(ch)).hex()
                    except Exception as e:
                        val = f"<read err {e}>"
                print(f"  CHAR {ch.uuid} handle={ch.handle} props={ch.properties} val={val}")
                for d in ch.descriptors:
                    print(f"    DESC {d.uuid}")

asyncio.run(main())
