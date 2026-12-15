"""Register the approved patch-based tabby in the DOS scene palette.

Source patches replace their rectangles, including transparent erasures. Never
alpha-composite them: doing so leaves old limbs and eyes behind.
"""
import json
import re
from pathlib import Path
import numpy as np
from PIL import Image


def compose(root, clip):
    meta = json.loads((root / 'animations.json').read_text())
    anim = meta['animations'][clip]
    base = meta.get('base') or meta['bases'][anim['base']]
    frames = anim.get('frames', [[p] for p in anim.get('patches', [])])
    pivot = anim.get('pivot_px', meta['pivot_px'])
    for k, patches in enumerate(frames):
        im = Image.open(root / base['png']).convert('RGBA')
        for key in patches:
            if key is None:
                continue  # legacy transition manifest: unchanged base frame
            p = meta['patches'][key]
            im.paste(Image.open(root / p['png']).convert('RGBA'), (p['x'], p['y']))
        off = anim.get('offsets_px', [[0, 0]] * len(frames))[k]
        yield im, (pivot[0] - off[0], pivot[1] - off[1])


def contrast_fur(im):
    """Separate the tabby from the orange rug without moving any pixels.

    A pointwise transform keeps all unchanged body/eye pixels consistent across
    patches. The general scene palette still receives the room's warm light.
    """
    rgba = np.asarray(im.convert('RGBA')).copy()
    lum = rgba[..., :3].astype(np.float32) @ np.array([.299, .587, .114])
    value = np.clip((lum - 75) * 1.45 + 105, 8, 242)
    rgba[..., :3] = np.clip(np.stack((value * 1.025, value, value * .94), axis=-1), 0, 255).astype(np.uint8)
    return Image.fromarray(rgba, 'RGBA')


def replace_cat(assets, hot, pal_cat, quantize, Asset, source):
    root = Path(source) / 'cat_v2'
    box = next(b for n, b in hot if n == 'cat_box')
    anchor = (box[0] + box[2] // 2, box[1] + box[3] - 2)
    # Keep original paintings and legacy generation in Git; omit superseded
    # runtime pixels so the floppy does not pay for two different cats.
    assets[:] = [a for a in assets if not (
        re.fullmatch(r'cat_\d+|c[wcrlbf]_\d+|cat_standp', a.name))]

    def emit(family, clip, prefix, reverse=False, first=False):
        frames = list(compose(root / family / '96', clip))
        if reverse:
            frames.reverse()
        if first:
            frames = frames[:1]
        for k, (im, pivot) in enumerate(frames):
            # The original art is pixel art: one nearest-neighbour scale only.
            im = im.resize((144, 144), Image.Resampling.NEAREST)
            bb = im.getchannel('A').getbbox()
            im = im.crop(bb)
            im = contrast_fur(im)
            px, py = round(pivot[0] * 1.5) - bb[0], round(pivot[1] * 1.5) - bb[1]
            # Stable colour lookup preserves identical body pixels between
            # micro-animation frames; no frame-dependent error diffusion.
            idx = quantize(im, pal_cat, np.asarray(im.getchannel('A')), dither=False)
            name = prefix if first else prefix + str(k)
            assets.append(Asset(name, idx, anchor[0] - px, anchor[1] - py, px=px, py=py))

    emit('sleep', 'sleep_breathe_ear', 'cat_')
    emit('active', 'walk', 'cw_')
    emit('active', 'standing_still', 'cat_standp', first=True)
    emit('transitions', 'lie_down', 'cl_')
    emit('transitions', 'lie_down', 'cr_', reverse=True)
    emit('active', 'run', 'cv_run')
    emit('transitions', 'turn_circle', 'cv_turn')
    emit('active', 'ground_eat', 'cv_eat')
    # Sanity checks run on every asset build, before packing.
    for a in assets:
        if a.name.startswith(('cat_', 'cw_', 'cl_', 'cr_', 'cv_')) and a.name != 'cat_bg':
            assert a.img.dtype == np.uint8 and a.img.max() <= 255
            assert a.img.shape[0] <= 144 and a.img.shape[1] <= 144
    print('cat v2: registered sleep, walk, run, rise/lie and ground eating')
