"""Read the packed DOS data back and check the selected title's visible pixels."""
from pathlib import Path
import struct,lzma,json
import numpy as np
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
b=(ROOT/'assets/build/XMAS.DAT').read_bytes()
assert b[:4]==b'XM26' and struct.unpack_from('<H',b,4)[0]==3
count=struct.unpack_from('<H',b,6)[0]
offset=1800;group=b'';cursor=0;images=[];assets={};metadata={}
filters=[dict(id=lzma.FILTER_LZMA1,dict_size=1<<20,lc=3,lp=0,pb=0)]
for _ in range(count):
    name,typ,x,y,w,h,px,py,raw,comp=struct.unpack_from('<16sHhhHHhhII',b,offset)
    offset+=38;name=name.rstrip(b'\0').decode()
    metadata[name]=(x,y,w,h,px,py)
    payload=b[offset:offset+comp];offset+=comp
    if typ==2:
        group=lzma.decompress(payload,format=lzma.FORMAT_RAW,filters=filters);cursor=0
        assert len(group)==raw
    elif typ in (0,3):
        if typ==3:data=images[-raw]
        elif comp:data=lzma.decompress(payload,format=lzma.FORMAT_RAW,filters=filters)
        else:data=group[cursor:cursor+raw];cursor+=raw
        assert len(data)==w*h,(name,len(data),w,h)
        images.append(data);assets[name]=np.frombuffer(data,np.uint8).reshape(h,w)

source=ROOT/'assets/source/title/reference_city'
for name,file in [('ti_near','near'),('ti_far','far'),('ti_sky','sky')]+[
        ('ti_l%d'%i,'landmark%d'%i) for i in range(9)]:
    im=Image.open(source/(file+'.png'));original=np.asarray(im);packed=assets[name]
    palette=np.array(im.getpalette(),np.uint8).reshape(256,3)
    assert np.array_equal(original==0,packed==0),name+' transparency changed'
    assert np.array_equal(palette[original],palette[packed]),name+' visible colours changed'
assert assets['ti_near'].shape[1]==512 and assets['ti_far'].shape[1]==256
assert assets['ti_pal'].tobytes()==(source/'palette.bin').read_bytes()
layout=json.loads((source/'foreground_layout.json').read_text())
boxes=[]
for p in layout['landmarks']:
    name='ti_l%d'%p['id'];x,y,w,h,px,py=metadata[name]
    assert x==p['left'] and y==layout['baseline_y']
    boxes.append((x,x+w,name))
boxes.sort()
for a,b_ in zip(boxes,boxes[1:]):
    assert b_[0]-a[1]>=layout['minimum_gap'],(a,b_)
assert boxes[0][0]+layout['loop_width']-boxes[-1][1]>=layout['minimum_gap']
assert metadata['ti_fg'][2]==layout['loop_width']
print('PASS: all 12 packed title images preserve source colours and transparency; 512/256 loops verified.')
print('PASS: nine foreground silhouettes have clear gaps, including across the scrolling loop seam.')
