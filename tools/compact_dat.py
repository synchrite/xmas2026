"""Losslessly choose the smaller LZMA match finder for existing XM26 entries.

The decoder properties and all uncompressed bytes stay unchanged. Used by the
floppy packer so extra procedural code does not displace songs or artwork.
"""
import lzma
import struct
from pathlib import Path

BASE={'id':lzma.FILTER_LZMA1,'preset':9|lzma.PRESET_EXTREME,
      'lc':3,'lp':0,'pb':0,'dict_size':1<<20}

def compact(path,tune=False):
    path=Path(path);source=path.read_bytes()
    if source[:4]!=b'XM26':raise ValueError('not XM26')
    result=bytearray(source[:1800]);offset=1800
    for _ in range(struct.unpack_from('<H',source,6)[0]):
        header=bytearray(source[offset:offset+38]);offset+=38
        rawsize,n=struct.unpack_from('<II',header,30);old=3^(n>>28);n&=0xFFFFFFF;lc=old
        compressed=source[offset:offset+n];offset+=n
        best=compressed
        if n:
            raw=lzma.decompress(compressed,format=lzma.FORMAT_RAW,filters=[dict(BASE,lc=old)])
            assert len(raw)==rawsize
            for finder,nice,depth in [(lzma.MF_BT3,273,128),(lzma.MF_BT4,64,64),(lzma.MF_BT4,273,128)]:
                candidate=lzma.compress(raw,format=lzma.FORMAT_RAW,
                    filters=[dict(BASE,mf=finder,nice_len=nice,depth=depth)])
                if len(candidate)<len(best):best,lc=candidate,3
                # The program's own files may say, entry by entry, how many bits of the last byte
                # to predict from (src/dat.c reads it back).  Import disks keep the plain 3.
                for k in (0,1,2,4) if tune else ():
                    candidate=lzma.compress(raw,format=lzma.FORMAT_RAW,
                        filters=[dict(BASE,lc=k,mf=finder,nice_len=nice,depth=depth)])
                    if len(candidate)<len(best):best,lc=candidate,k
            assert lzma.decompress(best,format=lzma.FORMAT_RAW,filters=[dict(BASE,lc=lc)])==raw
        struct.pack_into('<I',header,34,len(best)|(lc^3)<<28 if n else 0);result+=header+best
    assert offset==len(source)
    if len(result)<len(source):path.write_bytes(result)
    return len(source)-len(result)

if __name__=='__main__':
    import sys
    for name in sys.argv[1:]:print(name,'saved',compact(name),'bytes; decoded content identical')
