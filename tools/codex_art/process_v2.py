"""Pillow chroma key and registration. Writes only the authorized art folders.
Original generations/prompts are retained; lie-down is an exact reverse of rise.
Run from root: C:/emsdk/python/3.13.3_64bit/python.exe tools/codex_art/process_v2.py
"""
from pathlib import Path
import hashlib, json, shutil, sys
try:
    from PIL import Image, ImageChops, ImageDraw
except ImportError:
    sys.path.insert(0, 'C:/Users/synchrite/AppData/Local/uv/cache/archive-v0/8kqu6SJzB6sMGUYa')
    from PIL import Image, ImageChops, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
ROOM = ROOT / 'assets/source/room'
ARCHIVE = ROOT / 'assets/source/archive/codex_v1'
RAW = HERE / 'generated_v2'
MANIFEST = json.loads((HERE / 'manifest_v2.json').read_text())

def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def key_magenta(image):
    r,g,b = image.convert('RGB').split()
    masks = [r.point(lambda x:255 if x>150 else 0), b.point(lambda x:255 if x>130 else 0),
             g.point(lambda x:255 if x<145 else 0),
             ImageChops.subtract(b,g).point(lambda x:255 if x>65 else 0),
             ImageChops.subtract(r,g).point(lambda x:255 if x>60 else 0)]
    mask = masks[0]
    for other in masks[1:]:
        mask = ImageChops.darker(mask,other)
    # Despill before resizing. Neutral fur, dark stripes and white toes survive.
    b = ImageChops.darker(b,g.point(lambda x:min(255,x+12)))
    return Image.merge('RGBA',(r,g,b,ImageChops.invert(mask)))

def register(name,im):
    crop = im.crop(im.getbbox())
    if name.startswith('photo_'):
        return crop.resize((160,200),Image.Resampling.LANCZOS)
    if name.startswith(('cat_walkfront_','cat_walkback_')):
        height = 150
        width = min(150,round(crop.width*height/crop.height))
    elif name.startswith('cat_rise_'):
        width,height = 230,[112,122,140,150][int(name.rsplit('_',1)[1])]
    else:
        width,height = 230,150
    crop = crop.resize((width,height),Image.Resampling.LANCZOS)
    crop.putalpha(crop.getchannel('A').point(lambda x:0 if x<24 else x))
    out = Image.new('RGBA',(256,168))
    out.alpha_composite(crop,((256-width)//2,160-height))
    return out

def main():
    RAW.mkdir(exist_ok=True)
    ARCHIVE.mkdir(parents=True,exist_ok=True)
    archived = []
    for pattern in ('cat_walk_[0-9].png','cat_carry_[0-9].png'):
        for source in sorted(ROOM.glob(pattern)):
            target = ARCHIVE/source.name
            if target.exists():
                continue
            before = digest(source)
            shutil.move(str(source),str(target))
            assert digest(target)==before
            archived.append({'file':str(target.relative_to(ROOT)),'sha256':before})
    if archived:
        (HERE/'archive_v2.json').write_text(json.dumps(archived,indent=2)+'\n')
    sprites = {}
    report = []
    for asset in MANIFEST['assets']:
        name = asset['name']
        raw = RAW/(name+'_magenta.png')
        if not raw.exists():
            shutil.copyfile(asset['source'],raw)
        sprites[name] = register(name,key_magenta(Image.open(raw)))
    for i in range(4):
        sprites['cat_liedown_'+str(i)] = sprites['cat_rise_'+str(3-i)].copy()
    for name,im in sorted(sprites.items()):
        dest = ROOM/(name+'.png')
        im.save(dest)
        bounds = im.getbbox()
        iscat = name.startswith('cat_')
        assert im.mode=='RGBA' and im.size==((256,168) if iscat else (160,200))
        assert bounds and (not iscat or bounds[3]==160),(name,bounds)
        if iscat:
            assert im.getpixel((0,0))[3]==0 and bounds[0]>=4 and bounds[2]<=252
        assert not any(a>0 and r>150 and b>130 and g<120 and b-g>65 for r,g,b,a in im.getdata()),name
        report.append({'file':str(dest.relative_to(ROOT)),'canvas':list(im.size),
            'alpha_bbox':list(bounds),'baseline':160 if iscat else None,
            'pivot':[128,160] if iscat else None,'sha256':digest(dest)})
    assert len(report)==40
    for prefix,count in [('cat_walk_',8),('cat_carry_',8),('cat_walkfront_',6),('cat_walkback_',6)]:
        assert len({sprites[prefix+str(i)].tobytes() for i in range(count)})==count
    for i in range(4):
        assert sprites['cat_rise_'+str(i)].tobytes()==sprites['cat_liedown_'+str(3-i)].tobytes()
    (HERE/'validation_v2.json').write_text(json.dumps({'assets':report,'count':len(report),
        'lie_down':'exact reverse of registered rise poses',
        'alpha':'RGBA; source art, not DOS-indexed runtime assets'},indent=2)+'\n')
    sheet = Image.new('RGB',(1088,2600),'#808080')
    d = ImageDraw.Draw(sheet)
    d.text((16,10),'XMAS 2026 | CAT V2 | 256 x 168 | baseline 160 | muted brown-grey master tabby',fill='white')
    groups = [('RISE','cat_rise_',4),('LIE DOWN','cat_liedown_',4),
        ('FRONT WALK','cat_walkfront_',6),('REAR WALK','cat_walkback_',6),
        ('SIDE WALK','cat_walk_',8),('CARRY PHOTO','cat_carry_',8)]
    y = 36
    for title,prefix,count in groups:
        d.text((16,y),title,fill='white')
        y += 20
        for i in range(count):
            x = 16+(i%4)*264
            cy = y+(i//4)*190
            d.line((x,cy+160,x+255,cy+160),fill=(103,103,103))
            sheet.paste(sprites[prefix+str(i)],(x,cy),sprites[prefix+str(i)])
            d.text((x+8,cy+171),prefix+str(i)+'.png',fill='white')
        y += ((count+3)//4)*190+10
    d.text((16,y),'VINTAGE INSTANT PHOTOS | 160 x 200 | original characters',fill='white')
    y += 22
    for i,name in enumerate(('photo_santa','photo_mrsclaus','photo_elf','photo_kitten')):
        x = 60+i*264
        sheet.paste(sprites[name],(x,y),sprites[name])
        d.text((x,y+206),name+'.png',fill='white')
    sheet.crop((0,0,1088,y+232)).save(HERE/'preview_v2.png')
    print(json.dumps({'assets':len(report),'archived':len(list(ARCHIVE.glob('cat_*.png'))),
        'contact_sheet':str(HERE/'preview_v2.png')},indent=2))

if __name__=='__main__':
    main()
