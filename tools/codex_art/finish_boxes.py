"""Fit generated source paintings to registered binary-alpha room sprites."""
from pathlib import Path
import shutil
import sys

sys.path[:0] = [
    'C:/Users/synchrite/AppData/Local/uv/cache/archive-v0/8kqu6SJzB6sMGUYa',
    'C:/Users/synchrite/AppData/Local/uv/cache/archive-v0/9lTV-cB0ghnoB5BS',
]
from PIL import Image
import numpy as np

ROOT = Path(__file__).resolve().parents[2]
RAW = Path('C:/Users/synchrite/.codex/generated_images/01a26a02-e474-7003-b211-705f7b2622aa')
OUT = ROOT / 'assets/source/room'
ARCHIVE = OUT / 'archive/boxes_20261212'
ARCHIVE.mkdir(parents=True, exist_ok=True)
NAMES = {
    'upright': 'exec-2d35d08b-575b-4e33-bdf1-df7604dadc4b.png',
    'side_back': 'exec-b9713627-6859-4b46-8dea-aefccd056597.png',
    'side_front': 'exec-231f54e7-ab91-462a-9051-80238829d25c.png',
}


def binary(im):
    p = np.array(im.convert('RGBA'))
    p[:, :, 3] = (p[:, :, 3] >= 160).astype('uint8') * 255
    p[p[:, :, 3] == 0] = 0
    return Image.fromarray(p)


def load(name):
    dst = ARCHIVE / (name + '_generated.png')
    if not dst.exists():
        shutil.copy2(RAW / NAMES[name], dst)
    return Image.open(dst).convert('RGBA')


upright_raw = binary(load('upright'))
upright = Image.new('RGBA', (216, 196))
upright.paste(binary(upright_raw.crop(upright_raw.getbbox()).resize(
    (212, 192), Image.Resampling.LANCZOS)), (2, 2))

# Register the painted mouth to the specified 320x160 opening, preserving
# the generated top, side flaps and interior floor as separate mesh strips.
back_raw = load('side_back')
p = np.array(back_raw)
interior = p[180:834, 142:1512]
holes = interior[:, :, 3] < 160
# Generated transparency must not cut holes through the dark cavity.
# Borrow the same columns from an intact dark interior row.
hy, hx = np.where(holes)
interior[hy, hx] = interior[200, hx]
interior[:, :, 3] = 255
back_raw = Image.fromarray(p)
back = Image.new('RGBA', (376, 216))
sx, tx = [0, 142, 1512, 1654], [0, 28, 348, 376]
sy, ty = [0, 180, 834, 895, 951], [0, 36, 182, 196, 202]
for yi in range(len(sy) - 1):
    for xi in range(len(sx) - 1):
        patch = back_raw.crop((sx[xi], sy[yi], sx[xi+1], sy[yi+1]))
        patch = patch.resize((tx[xi+1]-tx[xi], ty[yi+1]-ty[yi]), Image.Resampling.LANCZOS)
        back.paste(patch, (tx[xi], ty[yi]))
back = binary(back)
# Ensure the entire opening, including the inside floor, is opaque.
p = np.array(back)
p[36:196, 28:348, 3] = 255
# Suppress bright resampling fringes at the mouth's inner edge.
p[36:182, 28:348, :3] = np.minimum(p[36:182, 28:348, :3], [75, 35, 16])
back = Image.fromarray(p)

flap_raw = binary(load('side_front'))
front = Image.new('RGBA', (376, 216))
front.paste(binary(flap_raw.crop(flap_raw.getbbox()).resize(
    (374, 26), Image.Resampling.LANCZOS)), (1, 190))

sprites = {'upright': upright, 'side_back': back, 'side_front': front}
for name, im in sprites.items():
    dest = OUT / ('box_' + name + '.png')
    im.save(dest)
    assert set(np.unique(np.array(im)[:, :, 3])) == {0, 255}
    assert not np.any(np.array(im)[np.array(im)[:, :, 3] == 0])
    print(f'{dest.relative_to(ROOT)}: {im.width} x {im.height}, RGBA, alpha 0/255')
assert upright.size == (216, 196)
assert back.size == front.size == (376, 216)
assert np.all(np.array(back)[36:196, 28:348, 3] == 255)
assert np.max(np.array(back)[36:182, 28:348, :3]) < 100
assert not np.any(np.array(front)[:190, :, 3])
print('Opening: x=28..347, y=36..195, 320 x 160; dark interior and inside floor.')
print('Front: transparent above y=190; both side layers share origin (0,0).')

preview = Image.open(ROOT / 'build/ref/room_boxes_now.png').convert('RGBA')
assert preview.size == (800, 600)
for name, xy in [('upright', (6, 498)), ('side_back', (610, 490)), ('side_front', (610, 490))]:
    im = sprites[name]
    small = binary(im.resize((im.width//2, im.height//2), Image.Resampling.LANCZOS))
    preview.alpha_composite(small, xy)
preview.convert('RGB').save(ROOT / 'tools/codex_art/preview_boxes.png')
sheet = Image.new('RGBA', (800, 260), (55, 42, 48, 255))
sheet.alpha_composite(upright, (5, 30))
sheet.alpha_composite(back, (230, 20))
sheet.alpha_composite(front, (230, 20))
sheet.convert('RGB').save(ROOT / 'tools/codex_art/boxes_detail.png')
print('Preview: tools/codex_art/preview_boxes.png, 800 x 600, exact requested half-size placements.')
print('Issues: preview retains original screenshot placeholders behind transparent sprite areas.')
