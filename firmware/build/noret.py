import re,sys
out=[];name=None;body=[]
def flush():
    if not name: return
    t='\n'.join(body)
    calls=re.findall(r'\bcall\b',t)
    if calls and 'rets' not in t and re.search(r'\brts\b',t): out.append((name,len(calls)))
for l in open(sys.argv[1],errors='replace'):
    m=re.match(r'([0-9a-f]{6,8}) <(.+)>:',l)
    if m:
        if m[2].startswith('.L'): continue
        flush(); name=m[1]+' '+m[2]; body=[]
    else: body.append(l.split('\t')[-1].strip())
flush()
print(len(out))
for n,c in out: print(n,c)
