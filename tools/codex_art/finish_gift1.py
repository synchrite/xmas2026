"""Prepare the opened gift source sprite and its 800x600 placement check."""
from pathlib import Path
import sys

sys.path[:0] = [
    'C:/Users/synchrite/AppData/Local/uv/cache/archive-v0/8kqu6SJzB6sMGUYa',
    'C:/Users/synchrite/AppData/Local/uv/cache/archive-v0/9lTV-cB0ghnoB5BS',
]
from PIL import Image
import numpy as np

ROOT = Path(__file__).resolve().parents[2]
source = Image.open(sys.argv[1]).convert('RGBA')
pixels = np.array(source)
mask = pixels[:, :, 3] >= 128
# Keep only the connected box, excluding stray generated specks.
seen = np.zeros(mask.shape, dtype=bool)
seed = tuple(np.argwhere(mask)[len(np.argwhere(mask)) // 2])
stack = [seed]
while stack:
    y, x = stack.pop()
    if y < 0 or x < 0 or y >= mask.shape[0] or x >= mask.shape[1]:
        continue
    if seen[y, x] or not mask[y, x]:
        continue
    seen[y, x] = True
    stack.extend(((y-1, x), (y+1, x), (y, x-1), (y, x+1)))
pixels[:, :, 3] = seen.astype('uint8') * 255
pixels[~seen] = 0
cutout = Image.fromarray(pixels)
cutout = cutout.crop(cutout.getbbox()).resize((196, 166), Image.Resampling.LANCZOS)
pixels = np.array(cutout)
pixels[:, :, 3] = (pixels[:, :, 3] >= 128).astype('uint8') * 255
pixels[pixels[:, :, 3] == 0] = 0
sprite = Image.new('RGBA', (200, 170))
sprite.paste(Image.fromarray(pixels), (2, 2))
destination = ROOT / 'assets/source/room/gift1_open.png'
sprite.save(destination)
preview = Image.open(ROOT / 'build/ref/room_lit.png').convert('RGBA')
preview = preview.resize((800, 600), Image.Resampling.LANCZOS)
small = sprite.resize((86, round(170 * 86 / 200)), Image.Resampling.LANCZOS)
preview.alpha_composite(small, (599, 502 - small.height))
preview.convert('RGB').save(ROOT / 'tools/codex_art/preview_gift1.png')
assert sprite.getbbox() == (2, 2, 198, 168), sprite.getbbox()
assert set(np.unique(np.array(sprite.getchannel('A')))) == {0, 255}
print(f'{destination}: {sprite.size}, {sprite.mode}; 2-pixel transparent margin; binary alpha')
print(f'Preview: 800x600, sprite {small.size}, left=599, bottom=502')
