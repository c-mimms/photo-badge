import os,sys; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..'))
from rwvideo import *
b=BulkBadge(); b.cmd(0x45,bytes([60])); b.cmd(0x12,b"\1")
def go(name,p,ahead):
    w=0; res=[]; t=time.time(); n=0
    for f in p:
        if not f: continue
        b.write(message(f)); n+=1; w+=1
        while w>=ahead: res.append(b.wait(0x16)); w-=1
    while w: res.append(b.wait(0x16)); w-=1
    t=time.time()-t; s=sum(len(message(x)) for x in p)
    print(name,"ahead",ahead,"refused",[ (i,r.hex()) for i,r in enumerate(res) if r!=b"\0"][:6],"of",len(res),round(len(p)/t,1),"fps",round(s/t/1000),"kB/s",s//len(p),"bytes a frame",flush=True)
for v in ("mandel","test","grad"):
    p=pack(load(os.environ['CLIPS']+f'/{v}.mp4',30,4))
    for a in (1,2,3): go(v,p,a)
