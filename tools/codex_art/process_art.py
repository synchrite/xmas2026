"""Non-destructive magenta key, sprite registration and review sheet.

Run from repository root with: py tools/codex_art/process_art.py
Source originals and generation prompts are retained beside this script.
Existing outputs are never overwritten.
"""
from pathlib import Path
import json
import shutil
import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
MANIFEST = json.loads((HERE / 'generation_manifest.json').read_text())

def key_magenta(image):
    a = np.array(image.convert('RGBA'))
    rgb = a[:, :, :3].astype(np.int16)
    # Includes near-magenta compression/edge pixels, without eating warm fur.
    key = (rgb[:,:,0] > 150) & (rgb[:,:,2] > 140) & (rgb[:,:,1] < 110) & (rgb[:,:,2] - rgb[:,:,1] > 75)
    a[key] = 0
    # Remove residual magenta spill only along the keyed silhouette boundary.
    edge = np.zeros(key.shape, dtype=bool)
    edge[1:] |= key[:-1]
    edge[:-1] |= key[1:]
    edge[:,1:] |= key[:,:-1]
    edge[:,:-1] |= key[:,1:]
    spill = edge & ~key & (rgb[:,:,2] > rgb[:,:,1] + 25)
    a[:,:,2][spill] = np.minimum(a[:,:,2][spill], a[:,:,1][spill] + 15)
    return Image.fromarray(a)

def save_new(image, path):
    if path.exists():
        prior = Image.open(path)
        if prior.mode == image.mode and prior.size == image.size and prior.tobytes() == image.tobytes():
            return
        raise FileExistsError(f'Refusing to overwrite different content: {path}')
    path.parent.mkdir(parents=True, exist_ok=True)
    image.save(path)

def registered(im, size, sx, sy, baseline, left=8):
    box = im.getbbox()
    crop = im.crop(box)
    crop = crop.resize((round(crop.width*sx), round(crop.height*sy)), Image.Resampling.LANCZOS)
    # Remove extremely faint resampling fringes.
    alpha = crop.getchannel('A').point(lambda x: 0 if x < 24 else x)
    crop.putalpha(alpha)
    out = Image.new('RGBA', size)
    out.alpha_composite(crop, (left, baseline-crop.height))
    return out

def main():
    # An interrupted run can resume, but existing files must match byte for byte.
    raw = HERE / 'generated'
    raw.mkdir(exist_ok=True)
    keyed = {}
    for item in MANIFEST['assets']:
        p = raw / (item['name']+'_magenta.png')
        if not p.exists():
            shutil.copyfile(item['source'], p)
        keyed[item['name']] = key_magenta(Image.open(p))
    report = []
    sprites = {}
    for name, im in keyed.items():
        if name.startswith(('cat_walk_', 'cat_carry_')) or name == 'cat_stand':
            # Common scale, source-space tail anchor, and contact baseline.
            # Standing cat approx 230 x 150; walking body naturally lower.
            box = im.getbbox()
            im = registered(im, (256,168), 230/1338, 150/633, 160,
                            left=8+round((box[0]-80)*230/1338))
        elif name.startswith('cat_'):
            # Width locked to room curl; raised head retains extra height.
            crop = im.crop(im.getbbox())
            scale = 240/crop.width
            im = registered(im, (256,164), scale, scale, 156)
        elif name == 'present_open':
            crop = im.crop(im.getbbox())
            scale = 160/crop.width
            im = crop.resize((160, round(crop.height*scale)), Image.Resampling.LANCZOS)
        elif name == 'snackbag':
            crop = im.crop(im.getbbox())
            im = crop.resize((60, round(crop.height*60/crop.width)), Image.Resampling.LANCZOS)
        else:
            # Preserve full-canvas registration and independently transparent opening.
            assert im.size == (1448,1086)
            assert im.getpixel((500,470))[3] == 0
            assert im.getpixel((310,400))[3] > 0
        folder = 'deck' if name == 'door_window_closed' else 'room'
        dest = ROOT/'assets/source'/folder/(name+'.png')
        save_new(im, dest)
        sprites[name] = im
        box = im.getbbox()
        assert box and 0 <= box[0] < box[2] <= im.width
        assert im.getchannel('A').getextrema()[0] == 0
        report.append({'file':str(dest.relative_to(ROOT)), 'canvas':list(im.size),
                       'alpha_bbox':list(box), 'pivot': [8,160] if name.startswith(('cat_walk_','cat_carry_')) or name=='cat_stand' else None})
    # True-size sprites on mid-grey. Door shown both at original scale and in registration context.
    sheet = Image.new('RGB', (1120,1430), '#808080')
    d = ImageDraw.Draw(sheet)
    d.text((18,12), 'XMAS 2026 | Original generated source art | sprites at room-reference scale', fill='white')
    names = [f'cat_walk_{i}' for i in range(6)] + [f'cat_carry_{i}' for i in range(6)]
    names += ['cat_stand','cat_eyesopen','cat_headturn','present_open','snackbag']
    for i,name in enumerate(names):
        x,y = 16+(i%4)*276, 42+(i//4)*202
        d.text((x,y),name+'.png',fill='white')
        sheet.paste(sprites[name], (x,y+22), sprites[name])
    door = sprites['door_window_closed']
    d.text((570,860),'Door at original pixel size (transparent window)',fill='white')
    cut = door.crop((289,319,730,625))
    sheet.paste(cut,(585,887),cut)
    ref = Image.open(ROOT/'build/ref/deck_ref.png').convert('RGBA')
    ref.alpha_composite(door)
    context = ref.crop((270,305,748,635)).resize((478,330))
    sheet.paste(context,(22,1070))
    d.text((22,1048),'Alignment on deck reference (detail)',fill='white')
    d.text((570,1220),'Door canvas: 1448 x 1086; no glass layer.',fill='white')
    d.text((570,1242),'Walk/carry/stand: 256 x 168; baseline y=160.',fill='white')
    d.text((570,1264),'Curl states: 256 x 164; baseline y=156.',fill='white')
    save_new(sheet, HERE/'preview.png')
    (HERE/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__ == '__main__':
    main()
