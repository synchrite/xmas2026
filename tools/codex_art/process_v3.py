"""Reproducible source-art processing; no runtime assets or game code touched."""
from pathlib import Path
import sys, json, shutil, hashlib
sys.path[:0] = ['C:/Users/synchrite/AppData/Local/uv/cache/archive-v0/8kqu6SJzB6sMGUYa', 'C:/Users/synchrite/AppData/Local/uv/cache/archive-v0/9lTV-cB0ghnoB5BS']
from PIL import Image, ImageDraw, ImageFilter
import numpy as np

ROOT=Path(__file__).resolve().parents[2]
HERE=Path(__file__).resolve().parent
ROOM=ROOT/'assets/source/room'
RAW=ROOT/'assets/source/room/generated_v3'
RAW.mkdir(exist_ok=True)
manifest=json.loads((HERE/'prompts_v3.json').read_text())
for k,p in manifest['paths'].items():
    if not (RAW/(k+'.png')).exists(): shutil.copy2(p,RAW/(k+'.png'))

def wall():
    orig=Image.open(ROOT/'build/ref/room_lit.png').convert('RGB')
    gen=Image.open(RAW/'wall.png').convert('RGB').resize(orig.size,Image.Resampling.LANCZOS)
    a=np.array(orig).astype(float); b=np.array(gen).astype(float)
    # Match generated low-frequency illumination to the actual untouched plaster.
    samples=[(1040,50,1088,320),(548,185,576,315),(700,45,895,72)]
    offsets=[]
    for x0,y0,x1,y1 in samples: offsets.append((a[y0:y1,x0:x1]-b[y0:y1,x0:x1]).mean((0,1)))
    b+=np.median(offsets,axis=0)
    mask=Image.new('L',orig.size); d=ImageDraw.Draw(mask)
    d.rectangle((680,82,916,233),fill=255)
    d.polygon([(574,177),(1018,177),(1026,295),(950,309),(950,331),(875,340),(871,324),(803,324),(803,345),(692,350),(619,330),(571,263)],fill=255)
    # Complete the replacement string right to its original attachment points.
    d.line([(620,178),(636,199),(660,219),(690,240),(722,256),(755,268),(790,275),(826,275),(862,267),(895,252),(927,230),(955,204),(974,178)],fill=255,width=15)
    mask=mask.filter(ImageFilter.GaussianBlur(3))
    m=np.array(mask)/255.
    allowed=np.zeros(m.shape,bool); allowed[40:371,540:1131]=True; m[~allowed]=0
    # Recover fine grain lost by generation, using measured adjacent plaster residual.
    def residual(im): return np.array(im,dtype=float)-np.array(im.filter(ImageFilter.GaussianBlur(1)),dtype=float)
    ra=residual(orig); rb=residual(Image.fromarray(np.uint8(np.clip(b,0,255))))
    ref=ra[50:320,1040:1088]; target=float(ref.std())
    region=rb[100:210,700:890]; actual=float(region.std())
    rng=np.random.default_rng(2026)
    extra=max(0,target**2-actual**2)**.5
    grain=rng.normal(0,extra,(orig.height,orig.width,1))
    b+=grain
    out=np.uint8(np.clip(np.rint(a*(1-m[:,:,None])+b*m[:,:,None]),0,255))
    Image.fromarray(out).save(ROOM/'room_nowallcards.png')
    preview=Image.new('RGB',(1180,360),(40,40,40))
    for i,im in enumerate([orig,Image.fromarray(out)]): preview.paste(im.crop((540,30,1130,390)),(590*i,0))
    preview.save(HERE/'preview_wall.png')
    def blockstd(ar,box):
        x0,y0,x1,y1=box; v=[]
        for y in range(y0,y1-15,16):
            for x in range(x0,x1-15,16):
                v.append(float(ar[y:y+16,x:x+16].mean(2).std()))
        return float(np.mean(v))
    return dict(outside_box_changed_pixels=int(np.any(out!=a,2)[~allowed].sum()),reference_16px_std=blockstd(a,(1040,50,1088,322)),painted_16px_std=blockstd(out,(700,100,892,212)),grain_added_std=extra)

def keyed(im):
    ar=np.array(im.convert('RGB')).astype(float)
    # Key hue rather than brightness; dark edge spill is removed too.
    r,g,b=ar.transpose(2,0,1)
    bg=(r-g>35)&(b-g>35)&(b>r*.65)
    alpha=np.where(bg,0,255).astype('uint8')
    # Suppress residual magenta on partially mixed edge pixels.
    ar[:,:,2]=np.minimum(b,g+8)
    ar[:,:,0]=np.minimum(r,g+np.maximum(30,(r-b)*1.7))
    ar[bg]=0
    return Image.fromarray(np.dstack((ar.astype('uint8'),alpha)),'RGBA')

def opaque_box(im): return im.getchannel('A').getbbox()

def process(anim,n,cols):
    sheet=Image.open(RAW/(anim+'.png')); cw=sheet.width//cols; ch=sheet.height//2
    frames=[]; meta=[]
    for i in range(n):
        im=keyed(sheet.crop((i%cols*cw,i//cols*ch,(i%cols+1)*cw,(i//cols+1)*ch)))
        box=opaque_box(im); im=im.crop(box); ar=np.array(im); h,w=ar.shape[:2]
        if anim=='side':
            # Measured anatomical landmarks on this single generated sheet.
            # Tail root is x~127 in each 443px cell, nose x~412; back y~155.
            tailroot=[127,127,127,127,127,127,127,127][i]-box[0]
            nose=[414,414,414,414,414,414,414,414][i]-box[0]
            back=[154,154,154,154,154,154,154,154][i]+(i//4)*0-box[1]
            # Local coordinates are equal between the two sheet rows.
            sx=200/(nose-tailroot)
            sy=106/(h-1-back)
            outw=round((w-tailroot)*sx); outh=round(h*sy)
            # Fit long ringed tail to the remaining canvas space, separately
            # from the unchanged anatomical nose-to-tail-root measurement.
            tailw=49
            torso=im.crop((tailroot,0,w,h)).resize((outw,outh),Image.Resampling.LANCZOS)
            tail=im.crop((0,0,tailroot,h)).resize((tailw,outh),Image.Resampling.LANCZOS)
            xroot=28; out=Image.new('RGBA',(256,168))
            out.alpha_composite(tail,(xroot-tailw,160-(outh-1)))
            out.alpha_composite(torso,(xroot,160-(outh-1)))
            landmarks={'nose_x':228,'tail_root_x':28,'back_y':54,'body_center_x':128.,'nose_to_tail_base_px':200.,'back_above_floor_px':106.}
        else:
            # Body width measured at broad shoulder/rump, excluding tail.
            alpha=ar[:,:,3]>127
            widths=[]
            for y in range(int(h*.28),int(h*.60)):
                xs=np.where(alpha[y])[0]
                if len(xs): widths.append((len(xs),int(xs[0]),int(xs[-1])))
            width,left,right=max(widths)
            sx=90/(right-left+1); sy=116/(h-1)
            outw=round(w*sx); outh=117
            crop=im.resize((outw,outh),Image.Resampling.LANCZOS)
            x=round(128-(left+right)/2*sx)
            out=Image.new('RGBA',(256,168)); out.alpha_composite(crop,(x,44))
            landmarks={'ear_tip_y':44,'ears_above_floor_px':116.,'body_width_px':90.,'body_center_x':128.,'source_body_span':[left,right]}
        # Binary alpha suitable for indexed sprite conversion; no coloured hidden pixels.
        ar=np.array(out); ar[:,:,3]=np.where(ar[:,:,3]>=128,255,0); ar[ar[:,:,3]==0,:3]=0
        out=Image.fromarray(ar); frames.append(out); meta.append(landmarks)
    # Equalise mean fur RGB across each animation, with a shared muted reference target.
    target=np.array([105.,76.,53.])
    for i,im in enumerate(frames):
        ar=np.array(im); mask=ar[:,:,3]>0
        mean=ar[:,:,:3][mask].mean(0)
        rgb=ar[:,:,:3].astype(float)*target/mean
        ar[:,:,:3]=np.uint8(np.clip(np.rint(rgb),0,255)); ar[~mask,:3]=0
        frames[i]=Image.fromarray(ar)
    return frames,meta

def main():
    report={'wall':wall(),'animations':{},'limitations':[]}
    archive=ROOT/'assets/source/archive/codex_v2'; archive.mkdir(parents=True,exist_ok=True)
    archived=[]
    for pat in ['cat_walk_*.png','cat_carry_*.png','cat_walkfront_*.png','cat_walkback_*.png']:
        for p in ROOM.glob(pat):
            dest=archive/p.name
            if not dest.exists():
                shutil.move(str(p),str(dest)); archived.append(p.name)
    (HERE/'archive_v3.json').write_text(json.dumps(archived,indent=2))
    preview=Image.new('RGB',(256*8,190*4),(96,96,96)); pd=ImageDraw.Draw(preview)
    for row,(anim,n,cols,prefix) in enumerate([('side',8,4,'cat_walk'),('carry',8,4,'cat_carry'),('front',6,3,'cat_walkfront'),('back',6,3,'cat_walkback')]):
        if anim=='carry':
            frames=[im.copy() for im in sideframes]; meta=[m.copy() for m in sidemeta]
            for im in frames:
                d=ImageDraw.Draw(im)
                # Blank cream card held at top corner; only these pixels differ.
                d.polygon([(224,78),(244,82),(241,101),(221,97)],fill=(231,215,176,255),outline=(127,100,63,255))
                d.line([(224,79),(241,96)],fill=(203,185,147,255),width=1)
        else: frames,meta=process(anim,n,cols)
        if anim=='side': sideframes=frames; sidemeta=meta
        rows=[]
        for i,(im,landmarks) in enumerate(zip(frames,meta)):
            p=ROOM/f'{prefix}_{i}.png'; im.save(p)
            # Measurements below re-read final PNGs rather than working images.
            saved=Image.open(p); ar=np.array(saved); mask=ar[:,:,3]>0
            bb=saved.getbbox(); mean=ar[:,:,:3][mask].mean(0)
            rows.append(dict(file=p.name,canvas=list(saved.size),bbox=list(bb),bbox_height=bb[3]-bb[1],floor_y=bb[3]-1,mean_rgb=mean.round(3).tolist(),magenta_pixels=int(((ar[:,:,0]>ar[:,:,1]+35)&(ar[:,:,2]>ar[:,:,1]+35)&mask).sum()),**landmarks))
            tile=Image.new('RGBA',(256,168),(96,96,96,255)); tile.alpha_composite(saved)
            preview.paste(tile.convert('RGB'),(i*256,row*190))
            pd.line((i*256,row*190+161,(i+1)*256-1,row*190+161),fill=(110,180,130))
            pd.text((i*256+4,row*190+170),f'{prefix}_{i}',fill=(235,235,235))
        means=np.array([r['mean_rgb'] for r in rows]); heights=[r['bbox_height'] for r in rows]
        report['animations'][prefix]={'frames':rows,'height_spread_px':max(heights)-min(heights),'mean_rgb_max_relative_spread':float(np.max(np.ptp(means,axis=0)/means.mean(0)))}
    preview.save(HERE/'preview_catwalk.png')
    (HERE/'validation_v3.json').write_text(json.dumps(report,indent=2))
    print(json.dumps({k:{'height_spread':v['height_spread_px'],'colour_spread':v['mean_rgb_max_relative_spread']} for k,v in report['animations'].items()},indent=2))
    print(report['wall'])

if __name__=='__main__': main()
