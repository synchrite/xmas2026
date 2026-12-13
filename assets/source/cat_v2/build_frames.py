"""Rebuild the registered cat source frames. Run from the repository root.

Pillow/numpy only. Master artwork made with the built-in imagegen tool;
this stage registers, rigs, palettes and measures it. Does not build DOS assets.
"""
from pathlib import Path
import csv
import hashlib
import json
import math
import shutil
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parents[3]
ART = ROOT / 'assets/source/cat_v2'
DEST = ROOT / 'assets/source/room'
STAGE = ROOT / 'build/cat_redraw/frames'
STAGE.mkdir(parents=True, exist_ok=True)
SIDE_SIZE = (384, 176)
END_SIZE = (176, 176)
GROUND = 159
frames = {}

def hard(im):
    im = im.convert('RGBA')
    a = np.array(im)
    a[..., 3] = np.where(a[..., 3] > 100, 255, 0)
    a[a[..., 3] == 0] = 0
    return Image.fromarray(a)

def trim(im):
    im = hard(im)
    return im.crop(im.getchannel('A').getbbox())

def place(im, size, xy, dims):
    im = trim(im).resize(dims, Image.Resampling.LANCZOS)
    out = Image.new('RGBA', size)
    out.alpha_composite(hard(im), xy)
    return out

master = Image.open(ART / 'master_views_clean.png').convert('RGBA')
side = place(master.crop((0, 0, 1024, 460)), SIDE_SIZE, (20, 10), (345, 150))
front = place(master.crop((300, 460, 710, 970)), END_SIZE, (23, 10), (130, 150))
rear = place(Image.open(ART / 'rear_master.png'), END_SIZE, (23, 10), (130, 150))

# A single 128-colour palette for all poses; quantization happens AFTER sampling.
# Include the room reference to keep the curled body's original firelit colours.
ref = Image.open(ART / 'sleeping_reference.png').convert('RGB')
swatch = Image.new('RGB', (1024, 1748))
swatch.paste(master.convert('RGB'), (0, 0))
swatch.paste(ref, (0, 1536))
palette = swatch.quantize(colors=128, method=Image.Quantize.MEDIANCUT)

def finish(im):
    im = hard(im)
    alpha = im.getchannel('A')
    rgb = im.convert('RGB').quantize(palette=palette, dither=Image.Dither.FLOYDSTEINBERG).convert('RGB')
    rgb.putalpha(alpha)
    arr = np.array(rgb)
    arr[arr[..., 3] == 0] = 0
    return Image.fromarray(arr)

def leg_layer(base, lo, hi, anchor, phase, stride):
    """Deform only a lower limb. Root fixed; paw sweeps and lifts in swing phase."""
    arr = np.array(base)
    h, w = arr.shape[:2]
    part = arr.copy()
    part[:anchor, :] = 0
    part[:, :lo] = 0
    part[:, hi:] = 0
    yy, xx = np.mgrid[:h, :w].astype(float)
    lift = 7 * max(0, math.sin(phase))
    occupied = np.where(part[..., 3] > 100)[0]
    source_ground = int(occupied.max())
    sy = anchor + (yy - anchor) * (source_ground - anchor) / (GROUND - lift - anchor)
    weight = np.clip((sy - anchor) / (source_ground - anchor), 0, 1)
    sx = xx - stride * math.cos(phase) * weight - 3 * math.sin(phase) * np.sin(weight * math.pi)
    valid = (yy >= anchor) & (sx >= 0) & (sx < w) & (sy >= anchor) & (sy <= source_ground)
    out = np.zeros_like(arr)
    xi = np.clip(np.rint(sx).astype(int), 0, w-1)
    yi = np.clip(np.rint(sy).astype(int), 0, h-1)
    out[valid] = part[yi[valid], xi[valid]]
    return Image.fromarray(out)

def gait(base, phase, legs):
    body = np.array(base)
    for lo, hi, anchor, offset, stride in legs:
        body[anchor:, lo:hi] = 0
    out = Image.fromarray(body)
    # Far legs first, near legs last. All roots and all torso pixels stay fixed.
    for lo, hi, anchor, offset, stride in legs:
        out.alpha_composite(leg_layer(base, lo, hi, anchor, phase + offset, stride))
    return out

side_legs = [(140, 230, 128, math.pi, 15), (285, 384, 128, math.pi/2, 15),
             (0, 140, 128, 0, 15), (230, 285, 128, 3*math.pi/2, 15)]
front_legs = [(23, 56, 121, math.pi, 2), (119, 153, 121, 0, 2),
              (56, 88, 118, 0, 3), (88, 119, 118, math.pi, 3)]
rear_legs = [(23, 88, 121, 0, 3), (88, 153, 121, math.pi, 3)]

def lower_head(im):
    # Inverse map: exact same head size/markings, lowered four pixels for carrying.
    a = np.array(im)
    h, w = a.shape[:2]
    yy, xx = np.mgrid[:h, :w]
    weight = np.clip((xx - 276) / 37, 0, 1) * np.clip((116 - yy) / 25, 0, 1)
    sy = np.rint(yy - 4 * weight).astype(int)
    return Image.fromarray(a[np.clip(sy, 0, h-1), xx])

for n in range(8):
    walk = gait(side, n * math.tau/8, side_legs)
    frames[f'cat_walk_{n}.png'] = walk
    frames[f'cat_carry_{n}.png'] = lower_head(walk)
for n in range(6):
    frames[f'cat_walkfront_{n}.png'] = gait(front, n * math.tau/6, front_legs)
    frames[f'cat_walkback_{n}.png'] = gait(rear, n * math.tau/6, rear_legs)
frames['cat_stand.png'] = side

# Original-reference outline traced in reference coordinates, shared by both
# curled poses. Body/tail reference pixels remain identical in the two states.
outline = [(0,169),(3,145),(9,125),(17,107),(25,91),(39,76),(57,62),
           (78,48),(104,34),(133,24),(166,15),(198,9),(231,5),(263,8),
           (288,14),(318,26),(345,38),(370,50),(396,62),(421,69),
           (444,81),(460,84),(487,78),
           (480,98),(470,120),(462,143),(450,164),(433,182),(416,194),
           (399,203),(375,207),(347,205),(319,202),(285,205),(251,209),
           (211,211),(169,210),(126,207),(85,204),(48,200),(23,194),(8,185)]
mask = Image.new('L', ref.size)
ImageDraw.Draw(mask).polygon(outline, fill=255)
face_mask = Image.new('L', ref.size)
ImageDraw.Draw(face_mask).polygon([(300,30),(341,65),(393,68),(451,84),(488,76),
                                 (479,153),(438,190),(401,212),(319,212),
                                 (298,179),(287,147),(297,112)], fill=255)
face_mask = face_mask.filter(ImageFilter.GaussianBlur(5))
sleep_states = []
for name, fn in [('cat_eyesopen.png','curled_eyes_master.png'),
                 ('cat_headturn.png','curled_head_master.png')]:
    face = Image.open(ART / fn).convert('RGBA').resize(ref.size, Image.Resampling.LANCZOS)
    out = Image.composite(face.convert('RGB'), ref, face_mask).convert('RGBA')
    out.putalpha(mask)
    frames[name] = out
    sleep_states.append(out)

# Four states, bottom anchored. The generated transition sheet is pose research
# only: reusing the side master keeps its actual coat markings and head size.
# Upper body translates rigidly; the folded lower limbs occupy the remaining
# space down to the same planted ground line. No cross-fades between animals.
def crouch(drop):
    base = np.array(gait(side, math.pi/4, side_legs))
    yy, xx = np.mgrid[:SIDE_SIZE[1], :SIDE_SIZE[0]].astype(float)
    joint = 110
    sy = np.where(yy <= joint + drop, yy-drop,
                  joint + (yy-joint-drop)*(GROUND-joint)/(GROUND-joint-drop))
    valid = (sy >= 0) & (sy <= GROUND)
    out = np.zeros_like(base)
    iy = np.clip(np.rint(sy).astype(int),0,base.shape[0]-1)
    out[valid] = base[iy[valid],xx.astype(int)[valid]]
    return Image.fromarray(out)
rise = [place(sleep_states[0], SIDE_SIZE, (92, 51), (250, 109)),
        crouch(40),
        crouch(14),
        side]
for n in range(4):
    frames[f'cat_rise_{n}.png'] = rise[n]
    frames[f'cat_liedown_{n}.png'] = rise[3-n]

assert len(frames) == 39
for name, im in frames.items():
    frames[name] = finish(im)
    frames[name].save(STAGE / name)

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

# Never overwrite the previous archive. Save bytes before any replacement.
archive = ROOT / 'assets/source/archive/cat_v1'
archive.mkdir(parents=True, exist_ok=True)
manifest = {}
for name in sorted(frames):
    old = DEST / name
    target = archive / name
    if not target.exists():
        shutil.copy2(old, target)
    manifest[name] = digest(target)
    shutil.copy2(STAGE / name, old)
(archive / 'sha256.json').write_text(json.dumps(manifest, indent=2)+'\n')

rows = []
for name in sorted(frames):
    im = Image.open(DEST / name)
    assert im.mode == 'RGBA'
    a = np.array(im.getchannel('A'))
    assert set(np.unique(a)).issubset({0,255})
    b = im.getchannel('A').getbbox()
    rows.append(dict(file=name, canvas_width=im.width, canvas_height=im.height,
                     x0=b[0], y0=b[1], x1=b[2], y1=b[3], width=b[2]-b[0], height=b[3]-b[1],
                     ground_y=b[3]-1, sha256=digest(DEST/name)))
with (ART / 'measurements.csv').open('w', newline='') as f:
    writer = csv.DictWriter(f, fieldnames=rows[0].keys())
    writer.writeheader()
    writer.writerows(rows)

assert all(r['ground_y'] == GROUND for r in rows if r['file'] not in ('cat_eyesopen.png','cat_headturn.png'))
walk_base = np.array(frames['cat_walk_0.png'])[:128]
assert all(np.array_equal(np.array(frames[f'cat_walk_{i}.png'])[:128],walk_base) for i in range(8))
assert np.array_equal(np.array(frames['cat_eyesopen.png'])[...,3],np.array(frames['cat_headturn.png'])[...,3])
assert all((DEST/f'cat_rise_{i}.png').read_bytes()==(DEST/f'cat_liedown_{3-i}.png').read_bytes() for i in range(4))

# Re-read the delivered files for visual QA. The GIFs are review files, not assets.
sheet = Image.new('RGB', (1152, math.ceil(len(rows)/3)*198), (48,44,42))
draw = ImageDraw.Draw(sheet)
for i, row in enumerate(rows):
    im = Image.open(DEST / row['file'])
    im.thumbnail((364,176), Image.Resampling.NEAREST)
    x, y = (i%3)*384, (i//3)*198
    sheet.paste(im, (x+(384-im.width)//2, y), im)
    draw.text((x+10,y+178), f"{row['file']}  {row['width']}x{row['height']}", fill=(240,220,190))
sheet = sheet.crop((0,0,1152,math.ceil(len(rows)/3)*198))
sheet.save(STAGE.parent / 'contact_sheet.png')
for prefix, count in [('cat_walk_',8),('cat_carry_',8),('cat_walkfront_',6),
                      ('cat_walkback_',6),('cat_rise_',4),('cat_liedown_',4)]:
    gif = []
    for n in range(count):
        im = Image.open(DEST / f'{prefix}{n}.png')
        bg = Image.new('RGBA', im.size, (48,44,42,255))
        bg.alpha_composite(im)
        gif.append(bg.convert('RGB').resize((im.width*3, im.height*3), Image.Resampling.NEAREST))
    gif[0].save(STAGE.parent / (prefix.rstrip('_')+'.gif'), save_all=True, append_images=gif[1:],
                duration=140 if count>4 else 240, loop=0)

report = '''# Cat sprite redraw report

Replaced all 39 requested PNGs in `assets/source/room/`: walk 0–7,
carry 0–7, rise 0–3, liedown 0–3, walkfront 0–5, walkback 0–5,
stand, eyesopen and headturn. All are RGBA with hard transparent edges;
transparent pixels have zero RGB. White is confined to the warm ivory chest bib;
muzzles, paws and tail tips are brown. No photograph is painted into carry frames.

The original 39 files are preserved byte-for-byte under
`assets/source/archive/cat_v1/`, with SHA-256 hashes in `sha256.json`.
Their Git blob hashes were also checked against the original tracked files.
Neither `src/` nor `tools/build_assets.py` was changed.

## Registration and artwork

Built-in imagegen produced the master artwork; exact prompts are in `prompts.json`.
`build_frames.py` performs the deterministic registration and animation using
Pillow/numpy. Side-view canvases are 384 × 176; front/back canvases 176 × 176.
All moving and transition frames share ground y=159 (zero-based). Side walking
frames reuse exactly the same torso, head and tail pixels above the lower leg
roots at y=128. Only the lower limbs move. Carry frames reuse each walk frame
with the same head lowered four pixels; there is no photograph. Front/back cycles
each reuse one master with fixed upper body. Standing shares the side master.

Rise uses the curled pose, two crouches made from the side master, then standing.
The upper body translates without changing its size or stripe artwork; the lower
legs fold into the remaining space. Lie-down is the exact reverse of these four
files. The generated transition painting was retained as pose research, but was
not used in the final frames because its markings drifted.

Both curled files use the 488 × 212 reference canvas, the same traced outline,
and the original reference body/tail pixels with a locally repainted face and paws.
Their left body pixels and alpha masks are identical. All frames use one shared
128-entry colour palette, with Floyd–Steinberg dithering, saved as RGBA sources.
The existing asset builder still performs its own DOS palette conversion and
union crop: a standing-height set becomes 82 screen pixels high.

## Limits

The reference is an RGB crop containing rug, so its cutout outline was hand traced;
it is not a pixel-exact alpha extraction. The head turn is deliberately subtle to
retain that outline. Hidden-side markings in the front/back masters are an artistic
interpretation, not a reconstruction provable from one sleeping reference. Crouch
legs use a compact deformation rather than individually repainted bent joints.
The 4-frame uncurl transition is necessarily coarse. No in-game build was run.

Review contact sheet and six animated GIFs are in `build/cat_redraw/`.
The table below measures nonzero alpha (the same bounds also result at alpha>100).
Right/bottom bounds are exclusive; ground is the last occupied row.

## Every delivered frame

| File | Canvas | Alpha bounding box | Cat size | Ground y |
|---|---|---|---|---|
'''
for r in rows:
    report += f"| {r['file']} | {r['canvas_width']} × {r['canvas_height']} | ({r['x0']}, {r['y0']})–({r['x1']}, {r['y1']}) | {r['width']} × {r['height']} | {r['ground_y']} |\n"
(ART / 'REPORT.md').write_text(report, encoding='utf-8')
print(json.dumps(rows, indent=2))
