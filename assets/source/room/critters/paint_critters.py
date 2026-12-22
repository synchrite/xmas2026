"""Paint Hazel and Ruby at 3x, then LANCZOS downsample to source RGBA.

No palette conversion here. Rectangles and joint coordinates below mirror the
Part tables in src/critters.c. Coordinates are local to each rectangle, at 1x.
Tail is a longitudinal coat strip: base (2,12), tip (40,12).
Run: python paint_critters.py. Only squirrel_parts.png is written; Ruby stays approved.
"""
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

S = 3
SQ = {  # rect; proximal and distal bone joints (paw joint is the heel)
    'body': ((1, 1, 32, 24), (9, 13), (25, 11)),
    'head': ((35, 1, 24, 24), (7, 17), (20, 17)),
    'tail': ((1, 28, 42, 25), (2, 12), (40, 12)),
    'arm': ((62, 1, 9, 14), (4, 3), (4, 11)),
    'hand': ((73, 1, 15, 16), (4, 2), (4, 12)),
    'thigh': ((46, 29, 16, 18), (7, 4), (8, 14)),
    'foot': ((65, 29, 19, 18), (4, 2), (5, 14)),
}
BIRD = {
    'body': ((1, 1, 26, 22), (8, 13), (22, 8)),
    'head': ((30, 1, 22, 25), (7, 19), (19, 16)),
    'tail': ((1, 26, 27, 10), (24, 4), (2, 6)),
    'wing': ((55, 1, 30, 36), (23, 6), (9, 32)),
}
RNG = np.random.default_rng(2026)


class Paint:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.im = Image.new('RGBA', (w*S, h*S))

    def layer(self, shapes, color, fur=0, direction=0, shine=1):
        mask = Image.new('L', self.im.size)
        d = ImageDraw.Draw(mask)
        for kind, box in shapes:
            coords = [int(v*S) for v in box]
            if kind == 'e':
                d.ellipse(coords, fill=255)
            else:
                d.polygon(list(zip(coords[::2], coords[1::2])), fill=255)
        mask = mask.filter(ImageFilter.GaussianBlur(.32*S))
        yy, xx = np.mgrid[:self.h*S, :self.w*S].astype(float)
        xx /= self.w*S
        yy /= self.h*S
        # Rounded volume, upper-left key, restrained amber right rim.
        light = .64 + .35*(1-yy) + .19*np.exp(-((xx-.3)/.30)**2)
        light -= .12*np.exp(-((yy-.86)/.18)**2)
        noise = RNG.normal(0, 1.5, light.shape)
        rgb = np.stack([np.clip(c*light + noise, 0, 255) for c in color], -1)
        rim = np.exp(-((xx-.94)/.10)**2)*shine
        rgb += rim[..., None]*np.array([20, 9, 0])
        rgb = np.uint8(np.clip(rgb, 0, 255))
        coat = Image.fromarray(rgb, 'RGB').convert('RGBA')
        # Fine tapered broken strokes, inside the soft silhouette, never outlines.
        strokes = ImageDraw.Draw(coat)
        for _ in range(fur):
            x, y = RNG.uniform(0, self.w), RNG.uniform(0, self.h)
            a = direction + RNG.normal(0, .32)
            length = RNG.uniform(.6, 2.7)
            value = RNG.uniform(.73, 1.23)
            c = tuple(int(np.clip(v*value, 0, 255)) for v in color)
            strokes.line((x*S, y*S, (x+np.cos(a)*length)*S,
                          (y+np.sin(a)*length)*S), fill=c, width=1)
        coat.putalpha(mask)
        self.im.alpha_composite(coat)

    def e(self, box, c, fur=0, direction=0):
        self.layer([('e', box)], c, fur, direction)

    def p(self, points, c, fur=0, direction=0):
        self.layer([('p', points)], c, fur, direction)


def squirrel():
    parts = {}
    grey, light, brown, cream = (124, 93, 78), (173, 125, 96), (137, 69, 43), (255, 231, 203)
    p = Paint(32, 24)
    p.layer([('e', (2, 3, 25, 22)), ('e', (11, 4, 31, 19))], grey, 140, .1)
    p.e((9, 13, 29, 22), cream, 45)
    p.e((1, 7, 19, 23), brown, 190, .8)
    p.e((2, 5, 17, 21), brown, 90, .7)
    p.e((5, 4, 23, 11), (100, 65, 64), 170, .12)
    parts['body'] = p.im
    p = Paint(24, 24)
    p.e((4, 1, 10, 12), grey, 90, -1.5)
    p.e((6, 3, 9, 10), (76, 36, 35), 30, -1.5)
    p.layer([('e', (2, 8, 19, 23)), ('e', (12, 13, 22, 21))], grey, 100, .25)
    p.e((11, 14, 22, 21), brown, 90, .1)
    p.e((8, 18, 21, 22), cream, 60)
    p.e((3, 8, 13, 15), (162, 100, 73), 80, .2)
    p.e((13.1, 11.8, 16.7, 15.5), (39, 29, 21))
    p.e((14.1, 12.2, 15.4, 13.4), (229, 213, 179))
    p.e((20, 16, 23, 18.5), (47, 33, 25))
    p.p((17, 20, 21, 19.4, 20, 20.4), (90, 64, 44))
    parts['head'] = p.im
    p = Paint(42, 25)
    # Deliberately long-axis strip, bent by the runtime, with pale guard hairs.
    p.p((1, 10, 8, 6, 16, 2, 29, 1, 38, 5, 41, 12,
         38, 20, 29, 24, 16, 22, 8, 18, 1, 14), (205, 153, 132), 210, .12)
    p.layer([('e', (7, 4, 39, 21)), ('e', (1, 8, 22, 18))], (100, 65, 64), 240, .08)
    p.e((14, 8, 37, 20), brown, 240)
    p.e((12, 5, 35, 15), (124, 93, 78), 180)
    parts['tail'] = p.im
    for name, w, h, end in [('arm', 9, 14, 11), ('hand', 15, 16, 12),
                             ('thigh', 16, 18, 14), ('foot', 19, 18, 14)]:
        p = Paint(w, h)
        if name == 'thigh':
            p.e((1, 1, 15, 17), brown, 170, 1)
            p.e((2, 1, 13, 14), grey, 180, .9)
            p.e((3, 2, 9, 11), light, 80, .8)
        else:
            p.e((1, 0, 8, end+1), grey, 140, 1.2)
            p.e((1, 1, 5, end), light, 55, 1.2)
            if name != 'arm':
                p.e((2, end-1, w-1, h-1), brown, 90, .1)
                p.e((3, end-1, w-2, h-2), grey, 80, .1)
        parts[name] = p.im
    return parts


def cardinal():
    red, bright, dark = (189, 39, 27), (222, 58, 33), (112, 30, 23)
    p = Paint(26, 22)
    p.layer([('e', (2, 5, 25, 21)), ('e', (11, 1, 25, 18))], red, 300, .6)
    p.e((14, 5, 25, 19), bright, 160, .8)
    p.p((3, 8, 12, 5, 20, 8, 17, 14, 5, 18), dark, 110, .65)
    for i in range(5):
        p.p((5+i*1.7, 8, 8+i*1.7, 8, 7+i*1.7, 16-i*.5), (162+i*7, 44, 30), 20, .8)
    body = p.im
    p = Paint(22, 25)
    p.layer([('p', (2, 13, 6, 1, 9, 5, 13, 10)),
             ('e', (2, 8, 17, 24))], red, 230, .9)
    p.p((5, 5, 6, 1, 10, 10, 8, 14), bright, 60, 1.3)
    p.e((3, 10, 10, 19), bright, 90, .8)
    p.layer([('e', (10, 12, 17, 22)), ('e', (9, 10, 16, 17))], (34, 26, 23), 60)
    p.p((15, 13, 21, 16.4, 15, 20), (239, 85, 28))
    p.p((15, 13, 21, 16.4, 16, 16), (255, 132, 43))
    p.e((11, 12, 13.5, 14.5), (13, 12, 11))
    p.e((11.4, 12.1, 12.4, 13.1), (239, 217, 173))
    head = p.im
    p = Paint(27, 10)
    for i in range(4):
        p.p((25, 2+i*.6, 3+i, 1+i*1.3, 1+i, 4+i*1.4, 25, 7),
            (130+i*13, 34+i*3, 25), 75)
    tail = p.im
    p = Paint(30, 36)
    # Individually rounded primary feathers, fanned from the shoulder.
    for i in range(9):
        x, y = 2+i*2.65, 24+9*np.sin(i/8*np.pi)
        p.p((23, 4, x+4, y-5, x+3, y+1, x, y+2, x-.8, y-2, 19, 5),
            (121+i*6, 30+i*2, 24), 55, 1.5)
    p.e((12, 1, 28, 19), red, 190, 1.8)
    p.e((16, 2, 26, 12), bright, 100, 1.8)
    return dict(body=body, head=head, tail=tail, wing=p.im)


def firelight_finish(im, name):
    """Dark turning edge and palette-native brush values, before FS quantizing.

    No ordered dither. The room has warm taupe/brown steps, no neutral grey
    ramp. Retain smooth masses by choosing those actual general-palette RGBs.
    The frozen ramp also makes source art reproducible without a build folder.
    """
    ramp = np.array([
        (8,4,4), (34,17,19), (53,26,20), (58,33,39), (74,30,23),
        (84,44,36), (105,49,38), (100,65,64), (127,62,53), (135,75,75),
        (146,104,90), (162,77,58), (181,94,73),
        (203,109,77), (209,135,89), (205,153,132), (230,179,160),
        (255,203,135), (255,219,170), (255,231,203)
    ], dtype=np.float32)
    a = np.array(im).astype(np.float32)
    mask = im.getchannel('A').point(lambda v: 255 if v >= 128 else 0)
    inner = np.array(mask.filter(ImageFilter.MinFilter(3))) > 0
    edge = (np.array(mask) > 0) & ~inner
    # Silvery tail fringe stays pale; the body has the cat's dark turning rim.
    if name != 'tail':
        a[edge, :3] = a[edge, :3]*.34 + np.array([53,26,20])*.66
    if name == 'tail':
        yy, xx = np.mgrid[:im.height, :im.width]
        # Long, subdued guard-hair strokes through the shaded core.
        hairs = 9*np.sin(yy*2.1 + xx*.13) + 3*np.sin(yy*3.7-xx*.21)
        a[..., :3] = np.clip(a[..., :3] + hairs[..., None], 0, 255)
    rgb = a[..., :3]
    distance = ((rgb[..., None, :] - ramp)**2 * [3,4,2]).sum(axis=-1)
    a[..., :3] = ramp[distance.argmin(axis=-1)]
    return Image.fromarray(a.astype(np.uint8), 'RGBA')


def save(parts, table, size, filename):
    sheet = Image.new('RGBA', size)
    for name, im in parts.items():
        x, y, w, h = table[name][0]
        assert im.size == (w*S, h*S)
        # Resize parts separately: LANCZOS ringing cannot leak into a neighbour.
        small = im.resize((w, h), Image.Resampling.LANCZOS)
        if filename == 'squirrel_parts.png':
            small = firelight_finish(small, name)
        sheet.paste(small, (x, y))
    sheet.save(Path(__file__).with_name(filename))


if __name__ == '__main__':
    save(squirrel(), SQ, (96, 56), 'squirrel_parts.png')
    # Ruby's approved source is deliberately left byte-for-byte untouched.
