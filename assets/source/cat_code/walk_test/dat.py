import struct,lzma,re,sys,pickle,numpy as np
src=open(sys.argv[1],'rb').read();o=1800;grp=None;blob=b'';mem={};A={}
for _ in range(struct.unpack_from('<H',src,6)[0]):
    nm,t,x,y,w,h,px,py,raw,c=struct.unpack_from('<16sHhhHHhhII',src,o);o+=38;nm=nm.split(b'\0')[0].decode();n=c&0xFFFFFFF
    d=lzma.decompress(src[o:o+n],lzma.FORMAT_RAW,filters=[{'id':lzma.FILTER_LZMA1,'lc':3^(c>>28),'lp':0,'pb':0,'dict_size':1<<20}]) if n else b'';o+=n
    if t==2: grp=nm;blob=d;at=0;mem[nm]=[n,[]]
    elif t==0 and raw and not n: A[nm]=(w,h,blob[at:at+raw]);at+=raw;mem[grp][1].append(nm)
    elif t==0 and n: A[nm]=(w,h,d);mem[nm]=[n,[]] if re.match('cat|c[rwlbf]_',nm) else [0,[]]
    elif t==3 and re.match('cat|c[rwlbf]_',nm): print('alias',nm)
for k,(n,l) in mem.items():
    if n and ('cat' in k): print(k,n,[(m,A[m][:2]) for m in l] or A[k][:2])
pickle.dump({'pal':src[8:776],'A':{k:v for k,v in A.items() if re.match('cat|c[rwlbf]_',k)}},open('C:/Users/synchrite/AppData/Local/Temp/claude/s/884788507076/scratchpad/proccat/strokes/cats.pkl','wb'))
