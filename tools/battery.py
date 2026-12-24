import sys,time,struct
from rwbulk import BulkBadge
b=BulkBadge(); b.cmd(0x45)
for i in range(int(sys.argv[1])):
    r=b.cmd(2); print(time.strftime("%H:%M:%S"),"average",struct.unpack_from("<H",r,34)[0],"flags",r[36],"mode",r[26],flush=True); time.sleep(20)
