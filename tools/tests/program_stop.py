import os,sys; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..'))
from rwlib import *; import threading
b=BulkBadge(); l=Library(b); b.cmd(0x45,bytes([60])); b.cmd(0x12,b"\1")
if not any(i["name"]=="PAINT" for i in l.items()): l.add(PROGRAM,"PAINT",open(os.path.dirname(os.path.abspath(__file__))+'/../../programs/paint.bin','rb').read())
b.cmd(0x33); its=sorted(l.items(),key=lambda i:-i["seq"]); print([i["name"] for i in its])
k=[i["name"] for i in its].index("PAINT")
mode=lambda: b.cmd(2)[26]
for r in range(3):
    b.send(0x34,bytes([k])); time.sleep(2)
    t=time.time(); m=mode(); d=time.time()-t
    busy=b.cmd(0x10,bytes(10)).hex()
    n=0; q=time.time()
    while time.time()-q<1: b.cmd(1,b"x"); n+=1
    s=b.cmd(0x46).hex(); opened=b.wait(0x34).hex(); 
    print("run",r,"mode while running",m,"reply",round(d*1000,1),"ms, draw refused with",busy,", echoes in 1 s",n,", stop",s,"-> finished",opened,"mode",mode())
base=struct.unpack_from("<I",b.cmd(2),6)[0]; print("program address",hex(base))
print("events",b.events[:5])
