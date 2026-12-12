from pathlib import Path
import struct, math, numpy as np, time
p=Path('dist/XMAS.DAT'); b=p.read_bytes(); o=1800; rec={}
for i in range(struct.unpack_from('<H',b,6)[0]):
 n,ty,x,y,w,h,px,py,raw,c=struct.unpack_from('<16sHhhHHhhII',b,o); o+=38+c; rec[n.rstrip(b'\0').decode()]=(x,y,w,h)
print('hotspots:',{k:rec[k] for k in ['h_tvscreen','h_fire','h_window']})
_,_,w,h=rec['h_tvscreen']; x=np.arange(w,dtype=np.float32); y=np.arange(h,dtype=np.float32); mism=0; total=0; maxerr=0
for t in np.linspace(0,100,151,dtype=np.float32):
 fx=x*.07; fy=y*.09; a=np.sin(fx+t)[None,:]+np.sin(fy*1.3-t*1.1)[:,None]+np.sin((fx[None,:]+fy[:,None])*.7+t*.6)
 s=np.sin(fy*.7+t*.6); c=np.cos(fy*.7+t*.6); ss=np.float32(math.sin(.049)); cc=np.float32(math.cos(.049)); wave=np.empty((h,w),np.float32)
 for i in range(w):
  wave[:,i]=s; s,c=s*cc+c*ss,c*cc-s*ss
 z=np.sin(fx+t)[None,:]+np.sin(fy*1.3-t*1.1)[:,None]+wave
 mism+=np.count_nonzero(((a+3)*2.5).astype(int)%15!=((z+3)*2.5).astype(int)%15); total+=w*h; maxerr=max(maxerr,float(np.max(abs(a-z))))
print('plasma old trig/frame:',3*w*h,'new:',w+3*h+2,'mismatch:',mism,'/',total,'max wave error:',maxerr)
print('game terrain trig/frame:',2*w*h,'new:',2*w)
# simulate DAC traffic for changing contiguous groups and sparse changes.
for n,r in [(0,0),(24,1),(48,3),(96,12),(256,1)]: print('DAC changed entries',n,'runs',r,'writes',3*n+r,'vs 769')
# Full-screen bank-switch simulation, including overlapping VESA windows.
for gran in (4096,16384,65536):
 for new in (False,True):
  bank=-1; switches=0; covered=0
  for y in range(600):
   off=y*800; left=800
   while left:
    b=bank if new and bank>=0 and bank*gran<=off<bank*gran+65536 else off//gran
    limit=65536 if new else gran
    n=min(left,limit-(off-b*gran))
    assert n>0 and 0<=off-b*gran<65536 and off-b*gran+n<=65536
    switches+=b!=bank; bank=b; off+=n; left-=n; covered+=n
  assert covered==480000
  print(f'bank granularity {gran//1024} KiB {"new" if new else "old"}: {switches} switches')
