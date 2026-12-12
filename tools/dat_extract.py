#!/usr/bin/env python3
"""Extract named assets from an XM26 .DAT as PNGs (needs Pillow + the lzma1 decoder)."""
import struct, sys, lzma
from PIL import Image
HDR = struct.Struct('<16sHhhHHhhII')

def load(path):
    data = open(path,'rb').read()
    assert data[:4]==b'XM26'
    ver, n = struct.unpack_from('<HH', data, 4)
    pal = data[8:8+768]
    p = 8+768+1024
    out = {}
    for _ in range(n):
        name,typ,x,y,w,h,px,py,raw,comp = HDR.unpack_from(data,p); p+=HDR.size
        name = name.split(b'\0')[0].decode('latin-1')
        if typ==0:
            blob = data[p:p+comp]; p+=comp
            d = lzma.LZMADecompressor(format=lzma.FORMAT_RAW,
                filters=[{'id':lzma.FILTER_LZMA1,'lc':3,'lp':0,'pb':0,'dict_size':1<<23}])
            pix = d.decompress(blob, raw)
            out[name] = (w,h,x,y,px,py,pix)
    return pal, out

if __name__ == '__main__':
    pal, A = load(sys.argv[1])
    for name in sys.argv[3:]:
        w,h,x,y,px,py,pix = A[name]
        im = Image.frombytes('P',(w,h),pix); im.putpalette(pal)
        im.convert('RGB').save('%s/%s.png'%(sys.argv[2],name))
        print(name,w,h,'at',x,y,'pivot',px,py)
