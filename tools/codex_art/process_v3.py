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
manifest['prompts']['wall']='Precise object edit of room_lit.png: remove the six greeting cards and framed lake painting including drop shadow. Reveal continuous peach plaster with matching warm fire-lit shading and fine plaster/dither grain. Keep continuous curved twine, both bows, mantel, stockings, vase and all other objects. Only change x540..1130 y40..370 in the original 1448x1086 composition. No added text or logos.'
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
    d.polygon([(574,177),(1018,177),(1026,295),(950,309),(950,337),(875,345),(803,345),(692,350),(619,330),(571,263)],fill=255)
    # Complete the replacement string right to its original attachment points.
    d.line([(620,178),(636,199),(660,219),(690,240),(722,256),(755,268),(790,275),(826,275),(862,267),(895,252),(927,230),(955,204),(974,178)],fill=255,width=15)
    mask=mask.filter(ImageFilter.GaussianBlur(3))
    m=np.array(mask)/255.
    keep=Image.new('L',orig.size)
    ImageDraw.Draw(keep).polygon([(838,328),(842,328),(846,339),(854,341),(859,347),(869,350),(869,385),(803,385),(803,350),(816,344),(821,341),(831,339)],fill=255)
    m[np.array(keep)>0]=0
    # Preserve original mantel, vase below mantel, and both stocking hooks.
    m[346:]=0
    m[315:346,615:639]=0
    m[322:346,930:947]=0
    allowed=np.zeros(m.shape,bool); allowed[40:371,540:1131]=True; m[~allowed]=0
    # Recover fine grain lost by generation, using measured adjacent plaster residual.
    def residual(im): return np.array(im,dtype=float)-np.array(im.filter(ImageFilter.GaussianBlur(1)),dtype=float)
    ra=residual(orig); rb=residual(Image.fromarray(np.uint8(np.clip(b,0,255))))
    ref=ra[50:320,1040:1088]; target=float(ref.std())
    region=rb[100:210,700:890]; actual=float(region.std())
    rng=np.random.default_rng(2026)
    extra=max(0,target**2-actual**2)**.5*1.3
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
            xroot=50; out=Image.new('RGBA',(256,168))
            out.alpha_composite(tail,(xroot-tailw,160-(outh-1)))
            out.alpha_composite(torso,(xroot,160-(outh-1)))
            landmarks={'nose_x':250,'tail_root_x':50,'back_y':54,'body_center_x':128.,'torso_span_x':[50,206],'nose_to_tail_base_px':200.,'back_above_floor_px':106.,'source_landmarks':{'tail_root_x':tailroot+box[0],'nose_x':nose+box[0],'back_y':back+box[1]},'landmark_method':'Anatomical landmarks annotated on generated sheet; transformed with measured crop and scale.'}
        else:
            # Body width measured at broad shoulder/rump, excluding tail.
            alpha=ar[:,:,3]>127
            widths=[]
            for y in range(int(h*.28),int(h*.60)):
                xs=np.where(alpha[y])[0]
                if len(xs): widths.append((len(xs),int(xs[0]),int(xs[-1])))
            width,left,right=max(widths)
            sx=91/(right-left+1); sy=116/(h-1)
            outw=round(w*sx); outh=117
            # Find an odd 91-pixel torso span so its pixel centre is exactly128.
            for candidate in range(outw-4,outw+5):
                trial=im.resize((candidate,outh),Image.Resampling.LANCZOS)
                ta=np.array(trial)[:,:,3]>=128
                spans=[]
                for yy in range(33,69):
                    xx=np.where(ta[yy])[0]
                    if len(xx): spans.append((int(xx[-1]-xx[0]+1),float((xx[0]+xx[-1])/2)))
                span,centre=max(spans)
                if span==91:
                    crop=trial; x=int(128-centre); break
            else: raise ValueError('Unable to register torso at 91px')
            out=Image.new('RGBA',(256,168)); out.alpha_composite(crop,(x,44))
            landmarks={'ear_tip_y':44,'ears_above_floor_px':116.,'body_width_px':91.,'body_center_x':128.,'source_body_span':[left,right]}
        # Binary alpha suitable for indexed sprite conversion; no coloured hidden pixels.
        ar=np.array(out); ar[:,:,3]=np.where(ar[:,:,3]>=128,255,0); ar[ar[:,:,3]==0,:3]=0
        out=Image.fromarray(ar); frames.append(out); meta.append(landmarks)
    # Equalise mean fur RGB across each animation, with a shared muted reference target.
    target=reference_fur_mean()
    for i,im in enumerate(frames):
        ar=np.array(im); mask=ar[:,:,3]>0
        mean=ar[:,:,:3][mask].mean(0)
        rgb=ar[:,:,:3].astype(float)*target/mean
        ar[:,:,:3]=np.uint8(np.clip(np.rint(rgb),0,255)); ar[~mask,:3]=0
        frames[i]=Image.fromarray(ar)
    return frames,meta

def reference_fur_mean():
    im=Image.open(ROOT/'build/ref/cat_ref.png').convert('RGB')
    m=Image.new('L',im.size)
    ImageDraw.Draw(m).polygon([(73,133),(78,97),(121,70),(167,52),(210,54),(249,73),(283,84),(308,82),(296,112),(286,149),(252,162),(210,162),(143,167),(86,154)],fill=255)
    return np.array(im)[np.array(m)>0].mean(0)

def main():
    report={'wall':wall(),'animations':{},'reference_fur_mean_rgb':reference_fur_mean().tolist(),'limitations':['Anatomical landmark measurements use manually annotated source-sheet landmarks. Pixel bounds, colour, baseline and transparency are measured from saved PNGs.','Generated painted artwork has subtle stripe-detail variation; not a rigged model. Runtime indexed palette conversion remains a separate build step.']}
    archive=ROOT/'assets/source/archive/codex_v2'; archive.mkdir(parents=True,exist_ok=True)
    archived=[]
    for pat in ['cat_walk_*.png','cat_carry_*.png','cat_walkfront_*.png','cat_walkback_*.png']:
        for p in ROOM.glob(pat):
            dest=archive/p.name
            if not dest.exists():
                shutil.move(str(p),str(dest)); archived.append(p.name)
    if archived: (HERE/'archive_v3.json').write_text(json.dumps(archived,indent=2))
    preview=Image.new('RGB',(256*8,190*4),(96,96,96)); pd=ImageDraw.Draw(preview)
    for row,(anim,n,cols,prefix) in enumerate([('side',8,4,'cat_walk'),('carry',8,4,'cat_carry'),('front',6,3,'cat_walkfront'),('back',6,3,'cat_walkback')]):
        if anim=='carry':
            frames=[im.copy() for im in sideframes]; meta=[m.copy() for m in sidemeta]
            for im in frames:
                d=ImageDraw.Draw(im)
                # Blank cream card held at top corner; only these pixels differ.
                d.polygon([(244,84),(253,88),(250,105),(232,100),(235,82)],fill=(231,215,176,255))
        else: frames,meta=process(anim,n,cols)
        if anim=='side': sideframes=frames; sidemeta=meta
        rows=[]
        for i,(im,landmarks) in enumerate(zip(frames,meta)):
            p=ROOM/f'{prefix}_{i}.png'; im.save(p)
            # Measurements below re-read final PNGs rather than working images.
            saved=Image.open(p); ar=np.array(saved); mask=ar[:,:,3]>0
            bb=saved.getbbox(); mean=ar[:,:,:3][mask].mean(0)
            rgb=ar[:,:,:3].astype(int)
            record=dict(file=p.name,canvas=list(saved.size),bbox=list(bb),bbox_height=bb[3]-bb[1],floor_y=bb[3]-1,mean_rgb=mean.round(3).tolist(),magenta_pixels=int(((rgb[:,:,0]>rgb[:,:,1]+35)&(rgb[:,:,2]>rgb[:,:,1]+35)&mask).sum()),**landmarks)
            furmean=mean
            if anim=='carry':
                base=np.array(sideframes[i]); diff=np.any(base!=ar,axis=2)
                cardmask=Image.new('L',(256,168)); ImageDraw.Draw(cardmask).polygon([(244,84),(253,88),(250,105),(232,100),(235,82)],fill=255,outline=255)
                record['changed_pixels_outside_card']=int((diff&(np.array(cardmask)==0)).sum())
                furmean=base[:,:,:3][base[:,:,3]>0].mean(0)
            record['mean_fur_rgb']=furmean.round(3).tolist()
            record['fur_mean_relative_error_to_reference']=float(np.max(np.abs(furmean-reference_fur_mean())/reference_fur_mean()))
            if anim in ('front','back'):
                spans=[]
                for y in range(77,113):
                    xs=np.where(mask[y])[0]
                    if len(xs): spans.append((int(xs[-1]-xs[0]+1),float((xs[0]+xs[-1])/2)))
                record['measured_body_width_px'],record['measured_body_center_x']=max(spans)
            if anim=='side':
                ys=[]
                for x in range(65,125):
                    z=np.where(mask[:,x])[0]
                    if len(z): ys.append(int(z[0]))
                record['measured_back_above_floor_px']=160-float(np.median(ys))
            rows.append(record)
            tile=Image.new('RGBA',(256,168),(96,96,96,255)); tile.alpha_composite(saved)
            preview.paste(tile.convert('RGB'),(i*256,row*190))
            pd.line((i*256,row*190+161,(i+1)*256-1,row*190+161),fill=(110,180,130))
            pd.text((i*256+4,row*190+170),f'{prefix}_{i}',fill=(235,235,235))
        means=np.array([r['mean_rgb'] for r in rows]); heights=[r['bbox_height'] for r in rows]
        report['animations'][prefix]={'frames':rows,'height_spread_px':max(heights)-min(heights),'mean_rgb_max_relative_spread':float(np.max(np.ptp(means,axis=0)/means.mean(0)))}
        assert max(heights)-min(heights)<=4
        assert np.max(np.ptp(means,axis=0)/means.mean(0))<.06
        assert all(r['floor_y']==160 and r['magenta_pixels']==0 for r in rows)
        assert all(r['fur_mean_relative_error_to_reference']<.06 for r in rows)
        if anim=='carry': assert all(r['changed_pixels_outside_card']==0 for r in rows)
        if anim in ('front','back'):
            assert all(84<=r['measured_body_width_px']<=96 and r['measured_body_center_x']==128 for r in rows)
        if anim=='side': assert all(104<=r['measured_back_above_floor_px']<=110 for r in rows)
    preview.save(HERE/'preview_catwalk.png')
    (HERE/'validation_v3.json').write_text(json.dumps(report,indent=2))
    (RAW/'prompts.json').write_text(json.dumps(manifest,indent=2))
    print(json.dumps({k:{'height_spread':v['height_spread_px'],'colour_spread':v['mean_rgb_max_relative_spread']} for k,v in report['animations'].items()},indent=2))
    print(report['wall'])

if __name__=='__main__': main()




