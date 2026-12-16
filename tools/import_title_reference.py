"""Import title layers from the user's local Mesen captures, not from a network.

Usage: python tools/import_title_reference.py C:/path/to/private/captures
Expects vram900.bin and cgram900.bin. The ROM itself is never copied.
"""
from pathlib import Path
import sys,json,struct
import numpy as np
from PIL import Image,ImageDraw

ROOT=Path(__file__).resolve().parents[1]
capture=Path(sys.argv[1])
v=(capture/'vram900.bin').read_bytes()
cg=(capture/'cgram900.bin').read_bytes()
assert len(v)==65536 and len(cg)==512
source=ROOT/'assets/source/title/seattle'
out=ROOT/'assets/source/title/reference_city';out.mkdir(parents=True,exist_ok=True)
meta=json.loads((source/'manifest.json').read_text())
first=next(iter(meta['sprites'].values()))
pal=np.array(Image.open(source/first['png']).getpalette(),np.uint8).reshape(256,3)
oldpal=pal.copy();pal[160:173]=oldpal[65:78]
for i,(val,) in enumerate(struct.iter_unpack('<H',cg)):
    if i>=96:break
    pal[i]=[(((val>>s)&31)<<3)|(((val>>s)&31)>>2) for s in (0,5,10)]
for i in range(32):pal[128+i]=[1+46*i//31,22+110*i//31,27+75*i//31]
(out/'palette.bin').write_bytes(pal[:96].tobytes())

def layer(base,chrbase,bpp,w,h):
    a=np.zeros((h*8,w*8),np.uint8)
    for ty in range(h):
        for tx in range(w):
            page=(ty//32)*(w//32)+tx//32
            word=struct.unpack_from('<H',v,base+page*2048+((ty%32)*32+tx%32)*2)[0]
            ti=word&1023;bank=((word>>10)&7)*(1<<bpp)
            for yy in range(8):
                for xx in range(8):
                    x=7-xx if word&0x4000 else xx;y=7-yy if word&0x8000 else yy
                    val=0
                    for p in range(bpp):
                        val|=((v[chrbase+ti*bpp*8+p//2*16+y*2+p%2]>>(7-x))&1)<<p
                    a[ty*8+yy,tx*8+xx]=bank+val if val else 0
    return a

def save(name,a):
    im=Image.fromarray(a,'P');im.putpalette(pal.reshape(-1).tolist())
    im.save(out/(name+'.png'),transparency=0)
    return im

near=layer(0xc000,0,4,64,64)
save('near',near[96:232])
save('far',layer(0xb000,0,4,32,64)[96:208])
save('sky',layer(0xa000,0x8000,2,32,64)[:232])
models=[];sheet=Image.new('RGB',(640,600),(3,9,23));draw=ImageDraw.Draw(sheet)
for k,(name,s) in enumerate(meta['sprites'].items()):
    a=np.asarray(Image.open(source/s['png'])).copy();b=a.copy()
    for i in range(65,78):b[a==i]=160+i-65
    if name not in ['space_needle','kingdome','pike_place_market']:
        sx,sy=[(408,140),(128,140),(24,148),(344,150)][k%4]
        for y in range(14,a.shape[0]-3):
            for x in range(a.shape[1]):
                if a[y,x]==68 or 235<=a[y,x]<=242:
                    c=near[sy+y%16,sx+x%16];b[y,x]=c if c else 163
    im=save('landmark'+str(k),b)
    models.append(dict(name=name,id=k,pivot=s['pivot'],size=[im.width,im.height]))
    sheet.paste(im.convert('RGB'),(k%4*160+(160-im.width)//2,k//4*200+170-im.height),
                Image.fromarray((b!=0).astype('uint8')*255))
    draw.text((k%4*160+5,k//4*200+182),name.replace('_',' '),fill=(183,240,246))
sheet.save(out/'contact_sheet.png')
manifest={'source':'Title layers extracted from user-supplied SimCity SNES ROM',
          'near_size':[512,136],'near_y':164,'far_size':[256,112],'far_y':164,
          'sky_y':68,'transparent_index':0,'near_px_per_second':30,'far_px_per_second':15,
          'initial_hold_seconds':15.7,'landmarks':models}
(out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
print('Imported indexed city layers, source facade motifs and nine Seattle modifications.')
