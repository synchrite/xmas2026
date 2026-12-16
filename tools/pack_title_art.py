"""Save our DOS drawing-code exports as indexed source sprites and layer strips.

Build tools/title_asset_export.c with DJGPP, embed the normal CWSDPMI stub, and
run it in DOSBox with dist/ mounted. This script reads its RAW/TPAL outputs.
No Nintendo assets or ROM data are inputs.
"""
from pathlib import Path
import json
from PIL import Image, ImageDraw
import numpy as np

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'assets/source/title/seattle'
OUT.mkdir(parents=True,exist_ok=True)
palette=(ROOT/'dist/TPAL.BIN').read_bytes()
assert len(palette)==768

def load(name):
    data=(ROOT/'dist'/name).read_bytes()
    assert len(data)==400*300
    return np.frombuffer(data,np.uint8).reshape(300,400)

def save(name,a):
    im=Image.fromarray(a,'P');im.putpalette(palette);im.save(OUT/name,transparency=0)
    return im

items=[('NEEDLE','space_needle'),('DOME','kingdome'),('COLUMBIA','columbia_center'),
       ('SMITH','smith_tower'),('RAINIER','rainier_tower'),('THIRD','1201_third_avenue'),
       ('UNION','two_union_square'),('OFFICE','seattle_municipal_tower'),('MARKET','pike_place_market')]
manifest={'transparent_index':0,'native_scene':[400,300],
          'runtime':'src/title.c and src/title_skyline.h draw these exact sprites',
          'copyright':'Original procedural artwork; no Nintendo image pixels included.',
          'sprites':{},'layers':{}}
sheet=Image.new('RGB',(640,((len(items)+3)//4)*180),(3,9,23));d=ImageDraw.Draw(sheet)
for n,(raw,name) in enumerate(items):
    a=load(raw+'.RAW');yy,xx=np.nonzero(a)
    bbox=(int(xx.min()),int(yy.min()),int(xx.max()+1),int(yy.max()+1))
    x0,y0,x1,y1=bbox;im=save(name+'.png',a[y0:y1,x0:x1])
    manifest['sprites'][name]={'png':name+'.png','width':im.width,'height':im.height,
                              'pivot':[200-x0,276-y0],'colours':int(len(np.unique(a[y0:y1,x0:x1]))-1)}
    x=n%4*160+(160-im.width)//2;y=n//4*180+150-im.height
    sheet.paste(im.convert('RGB'),(x,y),Image.fromarray((a[y0:y1,x0:x1]!=0).astype('uint8')*255))
    d.text((n%4*160+5,n//4*180+160),name.replace('_',' '),fill=(183,240,246))
near=np.concatenate((load('NEAR0.RAW'),load('NEAR1.RAW')[:,:112]),axis=1)[100:276]
far=load('FAR.RAW')[148:276,:256]
save('near_layer.png',near);save('far_layer.png',far)
manifest['layers']={'near':{'png':'near_layer.png','size':[512,176],'screen_y':100,'pixels_per_second':30},
                    'far':{'png':'far_layer.png','size':[256,128],'screen_y':148,'pixels_per_second':15}}
(OUT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
sheet.save(OUT/'contact_sheet.png')
print('Exported nine original sprites, two looping layers and a contact sheet:',OUT)
