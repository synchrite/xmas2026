"""The program's icon: the Dandy PC with the lit Christmas tree on its screen.

Every small size is drawn on its own whole-pixel grid, the large ones are the 32 px
drawing enlarged, so nothing is blurred. Writes docs/xmas.ico (desktop shortcut, browser
tab) and docs/icon-180.png (phone home screens).   python tools/make_icon.py
"""
import os
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CASE, LIGHT, SHADE, EDGE = (226, 214, 184), (247, 240, 218), (176, 160, 126), (58, 46, 38)
NIGHT, DUSK, SNOW = (18, 24, 66), (38, 52, 112), (232, 240, 252)
FIR, FIRL, TRUNK, GOLD = (24, 112, 56), (52, 160, 80), (112, 72, 40), (255, 216, 72)
BULBS = [(240, 56, 48), (255, 208, 64), (72, 152, 255), (255, 120, 200)]


def draw(n):
    im = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    u = lambda v: int(round(v * n / 32.0))
    # monitor case
    x0, y0, x1, y1 = u(1), u(1), n - 1 - u(1), u(25) - 1
    d.rectangle((x0, y0, x1, y1), fill=CASE, outline=EDGE)
    d.line((x0 + 1, y0 + 1, x1 - 1, y0 + 1), fill=LIGHT)
    d.line((x0 + 1, y1 - 1, x1 - 1, y1 - 1), fill=SHADE)
    # the rounded corners of the plastic
    for x, y in ((x0, y0), (x1, y0), (x0, y1), (x1, y1)):
        im.putpixel((x, y), (0, 0, 0, 0))
    # glass
    b = max(2, u(3))
    sx0, sy0, sx1, sy1 = x0 + b, y0 + b, x1 - b, y1 - b - (1 if n >= 32 else 0)
    d.rectangle((sx0, sy0, sx1, sy1), fill=NIGHT)
    gy = sy1 - max(1, u(2)) + 1
    d.rectangle((sx0, (sy0 + gy) // 2, sx1, gy), fill=DUSK)
    d.rectangle((sx0, gy, sx1, sy1), fill=SNOW)
    # stars
    for i, (fx, fy) in enumerate(((.12, .15), (.85, .12), (.2, .48), (.9, .42), (.74, .3))):
        if n >= 32 or i < 2:
            im.putpixel((sx0 + int(fx * (sx1 - sx0)), sy0 + int(fy * (sy1 - sy0))), SNOW)
    # tree: three tiers, widening, each lit from the left
    cx, top, bot = (sx0 + sx1) // 2, sy0 + max(1, u(2)), gy - 1
    h, k = bot - top, 0
    half = max(3, u(6))
    for y in range(top, bot + 1):
        t = (y - top) / max(1, h)
        tier = (t * 3) % 1.0 if t < 1 else 1.0
        w = int(round(half * (0.30 * t * 2 + 0.40 * tier) + .3))
        d.line((cx - w, y, cx + w, y), fill=FIR)
        if w > 0:
            d.line((cx - w, y, cx - max(0, w - max(1, w // 2)), y), fill=FIRL)
        if w >= 2 and (y - top) % 2 == 0 or n <= 16 and w >= 1:
            for x in range(cx - w + 1 + (y // 2) % 2, cx + w, 3):
                im.putpixel((x, y), BULBS[k % 4]); k += 1
    d.rectangle((cx - max(0, u(1) - 1), gy, cx + max(0, u(1) - 1), gy), fill=TRUNK)
    im.putpixel((cx, top - 1), GOLD); im.putpixel((cx, top), GOLD)
    if n >= 24:
        for dx in (-1, 1):
            im.putpixel((cx + dx, top), GOLD)
    # power light and badge
    if n >= 32:
        im.putpixel((x1 - 3, y1 - 2), (64, 224, 80))
        d.line((x0 + 3, y1 - 2, x0 + 3 + u(4), y1 - 2), fill=(176, 48, 40))
    # neck and base with the floppy slot
    d.rectangle((u(11), y1 + 1, n - 1 - u(11), y1 + max(1, u(1))), fill=SHADE)
    by0 = y1 + 1 + max(1, u(1))
    d.rectangle((x0, by0, x1, n - 1 - (1 if n >= 32 else 0)), fill=CASE, outline=EDGE)
    d.line((x0 + 1, by0 + 1, x1 - 1, by0 + 1), fill=LIGHT)
    if n >= 24:
        d.line((n // 2 + u(1), by0 + u(2), x1 - 3, by0 + u(2)), fill=EDGE)
    return im


def main():
    small = [draw(n) for n in (16, 24, 32, 48)]
    big = [small[2].resize((s, s), Image.NEAREST) for s in (64, 128, 256)]
    out = os.path.join(ROOT, 'docs', 'xmas.ico')
    all_ = small + big
    all_[-1].save(out, sizes=[i.size for i in all_], append_images=all_[:-1])
    page = Image.new('RGB', (180, 180), NIGHT)
    b = small[2].resize((160, 160), Image.NEAREST)
    page.paste(b, (10, 10), b)
    page.save(os.path.join(ROOT, 'docs', 'icon-180.png'), optimize=True)
    return all_


if __name__ == '__main__':
    main()
