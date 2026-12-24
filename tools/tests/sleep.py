import os,sys; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..'))
from rwvideo import *
A={}
for l in open(os.environ['BADGE_SYM']):
    f=l.split()
    if len(f)==3: A.setdefault(f[2].split('.')[0],int(f[0],16))
b=BulkBadge(); b.cmd(0x45); b.cmd(0x12,b"\1")
def rd(n,k=1): return b.cmd(0x20,struct.pack("<IH",A[n],k))[0]
b.cmd(0x44,b"\0"); print("sleep setting",b.cmd(2)[27]); b.cmd(0x43,b"\1"); print("now",b.cmd(2)[27],"asleep",rd('asleep'))
time.sleep(66); t=time.time(); a=rd('asleep'); print("after 66 s quiet: asleep",a,"reply",round(1000*(time.time()-t),1),"ms")
t=time.time(); n=0
for _ in range(200): b.cmd(1,bytes(1000)); 
print("asleep: 1000-byte echo",round((time.time()-t)*5,1),"ms")
p=pack(load(os.environ['CLIPS']+'/grad.mp4',30,1)); print("frame wakes it:",round(play(b,p),2),"s for 30 frames; asleep",rd('asleep'))
t=time.time()
for _ in range(200): b.cmd(1,bytes(1000))
print("awake: 1000-byte echo",round((time.time()-t)*5,1),"ms")
b.cmd(0x43,b"\0"); print("sleep setting back to",b.cmd(2)[27]); b.cmd(0x44,b"\1")
