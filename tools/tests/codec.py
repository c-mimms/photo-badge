import os,sys; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..'))
from rwvideo import *; from rwusb import *
S={l.split()[-1]:int(l.split()[0],16) for l in open(os.environ['BADGE_SYM']) if len(l.split())==3}
b=BulkBadge(); print("info",b.cmd(2).hex()); b.cmd(0x45,bytes([60])); print("hw",b.cmd(0x12,b"\1").hex())
def ram(a,n): return b.cmd(0x20,struct.pack("<IH",a,n))
f=load(os.environ['CLIPS']+'/mandel.mp4',30,4); 
ok=0
for y in range(0,352,16):
    m=band(f[60],y); assert b.cmd(0x16,b"\1"+m)==b"\0"
    raw=C.create_string_buffer(2880); E.encode_blocks(f[60][y*1080:(y+16)*1080],360,16,raw)
    out=C.create_string_buffer(2880); E.block_row_decode(raw.raw[2160:],360,out)
    ok+= (not m[8]&2 or ram(S['pack_out'],2880)==raw.raw) and ram(S['draw_packed.lines'],2880)==out.raw
print("bands decoded exactly like on the Mac:",ok,"of 22")
print("bad data reply",b.cmd(0x16,b"\1"+m[:-7]).hex(), b.cmd(0x16,b"\1").hex(), "then good", b.cmd(0x16,b"\1"+m).hex())
for v in ("mandel","test","grad"):
    p=pack(load(os.environ['CLIPS']+f'/{v}.mp4',30,4)); size=sum(len(message(x)) for x in p)
    t=play(b,p); print(v,len(p),"frames",size//len(p),"bytes each,",round(len(p)/t,1),"frames per second",round(size/t/1000),"kB/s")
