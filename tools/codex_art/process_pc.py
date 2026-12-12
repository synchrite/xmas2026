"""Geometry, alpha cleanup and sprite registration for original generated PC artwork."""
from pathlib import Path
import sys, json, shutil
sys.path[:0] = ['C:/Users/synchrite/AppData/Local/uv/cache/archive-v0/8kqu6SJzB6sMGUYa', 'C:/Users/synchrite/AppData/Local/uv/cache/archive-v0/9lTV-cB0ghnoB5BS']
from PIL import Image, ImageDraw, ImageFont
import numpy as np
ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'assets/source/pc'
HERE=Path(__file__).resolve().parent
RAW=OUT/'generated'
RAW.mkdir(exist_ok=True)
L=Image.Resampling.LANCZOS
N=Image.Resampling.NEAREST

def binary(im, threshold=160):
    a=np.array(im.convert('RGBA'))
    a[:,:,3]=np.where(a[:,:,3]>=threshold,255,0)
    a[a[:,:,3]==0,:3]=0
    return Image.fromarray(a)

def cut(im,box,points=None):
    part=im.crop(box)
    if points:
        mask=Image.new('L',part.size)
        ImageDraw.Draw(mask).polygon([(x-box[0],y-box[1]) for x,y in points],fill=255)
        a=np.array(part);a[:,:,3]=np.minimum(a[:,:,3],np.array(mask));part=Image.fromarray(a)
    return part

def putty(im):
    a=np.array(im).astype(float)
    # Neutralize the generated midtone plastic; retain saturated light accents.
    rgb=a[:,:,:3];lum=rgb.mean(2)
    use=(lum>70)&(lum<225)&(rgb[:,:,0]>rgb[:,:,1])&(rgb[:,:,1]>rgb[:,:,2])
    for c in range(3):
        rgb[:,:,c][use]=rgb[:,:,c][use]*.72+lum[use]*.28
    return Image.fromarray(np.uint8(np.clip(a,0,255)))

def desk(path):
    im=Image.open(path).convert('RGBA')
    scene=Image.new('RGBA',(800,600))
    # Clear golden oak from the unobstructed right side; preserve grain and front lip.
    wood=im.crop((1200,850,1448,1045)).resize((800,145),L)
    a=np.array(wood).astype(float)
    shade=np.linspace(.66,1.0,800)[None,:,None]
    a[:,:,:3]*=shade
    a[:,:,3]=255
    scene.paste(Image.fromarray(np.uint8(np.clip(a,0,255))),(0,440))
    scene.paste(im.crop((0,1045,1448,1086)).resize((800,15),L),(0,585))
    # Piecewise scale/shift the entire monitor, anchoring all four glass edges.
    sx=[200,290,1150,1245];tx=[120,160,640,680]
    sy=[8,75,565,665,682];ty=[8,36,340,376,384]
    monitor=Image.new('RGBA',(800,600))
    for j in range(len(sy)-1):
        for i in range(len(sx)-1):
            p=im.crop((sx[i],sy[j],sx[i+1],sy[j+1])).resize((tx[i+1]-tx[i],ty[j+1]-ty[j]),L)
            monitor.paste(p,(tx[i],ty[j]))
    # Exact half-open runtime rectangle: no shine, markings, or edge antialiasing.
    ImageDraw.Draw(monitor).rectangle((160,36,639,339),fill=(16,24,16,255))
    monitor=putty(monitor)
    md=ImageDraw.Draw(monitor)
    md.rectangle((647,360,655,363),fill=(37,47,28,255))
    md.rectangle((649,361,653,362),fill=(122,191,71,255))
    scene.alpha_composite(binary(monitor))
    case=cut(im,(239,682,1206,848),[(246,693),(285,682),(1160,682),(1204,701),(1204,826),(1191,847),(255,847),(240,830)])
    scene.alpha_composite(binary(putty(case.resize((540,62),L))),(130,384))
    ImageDraw.Draw(scene).rectangle((439,429,443,430),fill=(99,151,49,255))
    printer=cut(im,(8,724,238,857),[(8,780),(24,745),(46,729),(216,729),(232,775),(237,838),(226,852),(18,852),(8,840)])
    scene.alpha_composite(binary(putty(printer.resize((120,76),L))),(6,380))
    keyboard=cut(im,(322,865,1066,1026),[(322,1003),(349,885),(371,866),(1017,866),(1037,880),(1065,1004),(1060,1024),(331,1024)])
    scene.alpha_composite(binary(putty(keyboard.resize((372,80),L))),(214,496))
    # Thin cable follows the original curved path; all pixels remain equipment alpha.
    d=ImageDraw.Draw(scene)
    cable=[(601,445),(600,454),(606,462),(622,471),(627,481),(627,514)]
    d.line(cable,fill=(35,30,21,255),width=4)
    d.line([(x-1,y) for x,y in cable],fill=(148,140,109,255),width=2)
    mouse=cut(im,(1076,901,1181,1016),[(1077,931),(1087,906),(1128,901),(1145,912),(1179,981),(1177,1002),(1158,1015),(1113,1011),(1093,994)])
    scene.alpha_composite(binary(putty(mouse.resize((42,58),L))),(606,512))
    scene=binary(scene)
    # Guaranteed full desk coverage; front lip corner pixels must not reveal room.
    a=np.array(scene);a[440:,:,3]=255
    scene=Image.fromarray(a)
    scene.save(OUT/'pc_desk.png')
    layout={
      'screen':[160,36,480,304],
      'drive_slot':[435,418,103,5],
      'drive_led':[439,429,5,2],
      'power_button':[618,407,29,18],
      'power_lamp':[592,408,14,6],
      'printer_paper_slot':[35,387,74,9],
      'disk_area':[680,446,120,94]
    }
    (OUT/'pc_layout.json').write_text(json.dumps(layout,indent=2)+'\n')
    return scene

SIZES={'letter_corner':(48,48),'letter_border':(48,12),'letter_header':(220,44),
       'letter_stamp':(56,56),'letter_cat':(96,56),'letter_polaroid':(44,52),'letter_seal':(40,40)}

def small_palette(im,colors):
    a=np.array(binary(im,110))
    rgb=Image.fromarray(a[:,:,:3]).quantize(colors=colors,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE).convert('RGB')
    out=rgb.convert('RGBA');out.putalpha(Image.fromarray(a[:,:,3]))
    return binary(out)

def sprites():
    for name,size in SIZES.items():
        im=Image.open(RAW/(name+'.png')).convert('RGBA')
        # Remove pale paper fill from the ink postmark, retaining colored holly.
        if name=='letter_stamp':
            a=np.array(im);pale=a[:,:,:3].min(2)>205;a[pale,3]=0;im=Image.fromarray(a)
        im=binary(im)
        im=im.crop(im.getbbox())
        # Generated art is fit to registered output bounds without clipped tips.
        pad=0 if name=='letter_border' else 1
        canvas=Image.new('RGBA',size)
        if name=='letter_header':
            fitted=im.resize((size[0]-2,size[1]-2),L)
        else:
            im.thumbnail((size[0]-2*pad,size[1]-2*pad),L);fitted=im
        canvas.alpha_composite(fitted,((size[0]-fitted.width)//2,(size[1]-fitted.height)//2))
        canvas=small_palette(canvas,24 if name=='letter_cat' else 16)
        if name=='letter_header':
            a=np.array(canvas)
            upper=a[:17]
            upper[upper[:,:,3]>0,:3]=(37,39,27)
            canvas=Image.fromarray(a)
        if name=='letter_border':
            # Same straight gold ribbon at both edges makes horizontal repetition exact.
            d=ImageDraw.Draw(canvas)
            for x in (0,1,46,47):
                d.line((x,4,x,8),fill=(60,44,18,255))
                d.line((x,5,x,7),fill=(218,175,67,255))
        canvas.save(OUT/(name+'.png'))
    im=binary(Image.open(RAW/'pc_disks.png'))
    a=np.array(im);cols=(a[:,:,3]>0).any(0)
    edges=np.flatnonzero(np.diff(np.r_[False,cols,False].astype(int)))
    runs=[(int(x),int(y)) for x,y in zip(edges[::2],edges[1::2]) if y-x>30]
    assert len(runs)==5,runs
    strip=Image.new('RGBA',(230,42))
    for i,(x0,x1) in enumerate(runs):
        disk=im.crop((x0,0,x1,im.height));disk=disk.crop(disk.getbbox()).resize((44,40),L)
        cell=Image.new('RGBA',(46,42));cell.alpha_composite(small_palette(disk,24),(1,1))
        # Exact 34x14 writeable white label, free of generated marks/shading.
        ImageDraw.Draw(cell).rectangle((6,24,39,37),fill=(247,246,233,255))
        strip.alpha_composite(cell,(i*46,0))
    strip.save(OUT/'pc_disks.png')

def preview_and_verify():
    sizes={'pc_desk':(800,600),'pc_disks':(230,42),**SIZES}
    report={'rectangles':json.loads((OUT/'pc_layout.json').read_text()),'files':{}}
    for name,size in sizes.items():
        im=Image.open(OUT/(name+'.png'));a=np.array(im)
        assert im.size==size and im.mode=='RGBA'
        assert set(np.unique(a[:,:,3])).issubset({0,255})
        assert (a[a[:,:,3]==0,:3]==0).all()
        report['files'][name]={'size':list(size),'alpha_values':[int(v) for v in np.unique(a[:,:,3])],'opaque_pixels':int((a[:,:,3]==255).sum())}
    scene=Image.open(OUT/'pc_desk.png');a=np.array(scene)
    assert (a[36:340,160:640]==[16,24,16,255]).all()
    assert (a[440:,:,3]==255).all()
    assert (a[:380,:120,3]==0).all() and (a[:440,680:,3]==0).all()
    for i in range(5):
        disk=np.array(Image.open(OUT/'pc_disks.png'))
        assert (disk[24:38,i*46+6:i*46+40]==[247,246,233,255]).all()
    border=np.array(Image.open(OUT/'letter_border.png'))
    assert (border[:,0]==border[:,-1]).all()
    report['checks']=['Exact screen RGB and rectangle','Binary alpha and zero RGB in transparent pixels','Full opaque desk','Transparent space above and beside equipment','Five blank 34x14 disk labels','Matching border seam columns']
    (HERE/'pc_validation.json').write_text(json.dumps(report,indent=2)+'\n')
    contact=Image.new('RGB',(1000,1190),(112,112,112));d=ImageDraw.Draw(contact)
    room=Image.open(ROOT/'build/ref/room_lit.png').convert('RGBA').resize((800,600),L)
    room.alpha_composite(scene);contact.paste(room.convert('RGB'),(100,25))
    d.text((100,7),'DANDY PC | 800 x 600 over living room',fill='white')
    disks=Image.open(OUT/'pc_disks.png').resize((690,126),N)
    contact.paste(disks,(100,660),disks);d.text((100,640),'pc_disks | 5 x 46 x 42 | 3x',fill='white')
    positions={'letter_corner':(25,825),'letter_border':(185,825),'letter_header':(330,825),
               'letter_stamp':(25,1000),'letter_cat':(220,1000),'letter_polaroid':(545,1000),'letter_seal':(740,1000)}
    for name,(x,y) in positions.items():
        im=Image.open(OUT/(name+'.png')).resize(tuple(n*3 for n in SIZES[name]),N)
        contact.paste(im,(x,y),im);d.text((x,y-18),name+' | 3x',fill='white')
    contact.save(HERE/'preview_pc.png')
    print(json.dumps(report,indent=2))

if __name__=='__main__':
    m=json.loads((HERE/'pc_generation.json').read_text())
    for name,path in m['paths'].items():
        dest=RAW/(('pc_desk' if name=='deskGen' else name)+'.png')
        if not dest.exists():shutil.copy2(path,dest)
    desk(RAW/'pc_desk.png')
    sprites()
    preview_and_verify()
