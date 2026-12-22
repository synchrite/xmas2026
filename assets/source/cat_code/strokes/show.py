import sys,lzma,numpy as np
from PIL import Image
L=open('t.txt').read().split();n=int(L[0]);C=np.zeros((32,3),'uint8');C[:n]=np.array(L[1:1+3*n],int).reshape(n,3);T=np.array(L[1+3*n:],int).reshape(72,137)
r=np.asarray(Image.open('../codex/rug.png').convert('RGB'))
fs=sys.argv[2:];ims=[T]+[np.fromfile(f,'uint8').reshape(72,137) for f in fs]
s=Image.new('RGB',(1644,434*((len(ims)+1)//2)))
for i,t in enumerate(ims):
    p=np.where((t==31)[...,None],r,C[t]);s.paste(Image.fromarray(p).resize((822,432),0),(822*(i%2),434*(i//2)))
    if i:
        b=np.fromfile(fs[i-1]+'.st','uint8').reshape(-1,4);flt=[{'id':lzma.FILTER_LZMA1,'lc':0,'pb':2,'lp':2}]
        v=b.copy().view('<u4').ravel()
        streams=np.stack([v&255,v>>8&127,v>>15&31,(v>>20&7)|(v>>23&15)<<3,v>>27],0).astype('uint8')
        print(fs[i-1],len(b),'raw',b.size,'lzma',len(lzma.compress(b.tobytes(),lzma.FORMAT_RAW,filters=flt)),len(lzma.compress(streams.tobytes(),lzma.FORMAT_RAW,filters=[{'id':lzma.FILTER_LZMA1,'lc':0,'pb':0}])),'same pixels %.3f'%((t==T).mean()),'rms',np.sqrt(((C[t].astype(float)-C[T])[T!=31]**2).mean()).round(1))
s.save(sys.argv[1])
