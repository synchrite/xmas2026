"""Paint Hazel the red squirrel's parts (squirrel_parts.png).

Shapes are drawn four times over-size, lit as rounded volumes from the upper
left, brought down to size and set in a few flat tones of the room's own warm
colours with a dark rim, like the cat. Rectangles and joints mirror the SQ
table in src/critters.c. Run: python paint_hazel.py [preview.png]
"""
import sys
from pathlib import Path
import numpy as np
import cv2
from PIL import Image, ImageDraw

S = 4
SHEET = (128, 72)
# name: rect on the sheet (x, y, w, h)
RECT = {
    'body': (1, 1, 42, 30), 'head': (46, 1, 30, 28), 'tail': (1, 34, 60, 30),
    'arm': (79, 1, 11, 16), 'hand': (93, 1, 16, 20),
    'thigh': (64, 34, 22, 24), 'foot': (89, 34, 26, 22),
}
# The tones by name, chosen among the colours the built program really shows (read off a DOS screenshot, 25 December
# 2026). The scene palette is made afresh by every build, so build_assets.py puts each at the nearest entry, undithered.
# The first set came from firelight_palette.bin, which is older: her red coat turned out tan-gold in DOS.
TONE = {
    'rim': (31, 13, 12), 'rim2': (110, 51, 42), 'limb': (85, 19, 3),
    'coat0': (116, 26, 9), 'coat1': (153, 47, 4), 'coat2': (197, 73, 7), 'coat3': (225, 103, 45), 'coat4': (252, 139, 79),
    'cream0': (208, 136, 89), 'cream1': (255, 202, 140), 'cream2': (255, 214, 150), 'cream3': (255, 226, 193),
    'ear0': (48, 24, 7), 'ear1': (166, 74, 46), 'paw1': (142, 66, 47), 'paw2': (184, 81, 47),
    'black': (1, 0, 1), 'white': (255, 253, 242),
}
NAMES = list(TONE)
PAL = np.array([TONE[n] for n in NAMES], np.uint8)


def T(*names):
    return tuple(NAMES.index(n) for n in names)


RIM, RIM2 = T('rim', 'rim2')
RAMP = {  # material: (thresholds, palette entries dark to light)
    'coat': ((.30, .50, .74, .92), T('coat0', 'coat1', 'coat2', 'coat3', 'coat4')),
    'cream': ((.34, .62, .86), T('cream0', 'cream1', 'cream2', 'cream3')),
    'core': ((.45, .75), T('limb', 'coat0', 'coat1')),
    'fringe': ((.40, .75), T('cream1', 'cream2', 'cream3')),
    'ear': ((.5,), T('ear0', 'ear1')),
    'dark': ((2,), T('rim')),
    'eye': ((2,), T('black')),
    'white': ((2,), T('white')),
    'paw': ((.45, .75), T('limb', 'paw1', 'paw2')),
}
MATS = list(RAMP)
RNG = np.random.default_rng(7)


class Part:
    def __init__(self, name):
        self.name = name
        _, _, self.w, self.h = RECT[name]
        self.mat = Image.new('L', (self.w*S, self.h*S), 0)
        self.d = ImageDraw.Draw(self.mat)
        self.keep = []      # (x, y, r): no rim here, the part runs on into its neighbour
        self.flat = None

    def e(self, m, cx, cy, rx, ry=None):
        ry = rx if ry is None else ry
        self.d.ellipse([(cx-rx)*S, (cy-ry)*S, (cx+rx)*S, (cy+ry)*S], fill=MATS.index(m)+1)

    def p(self, m, *pts):
        self.d.polygon([(x*S, y*S) for x, y in zip(pts[::2], pts[1::2])], fill=MATS.index(m)+1)

    def cap(self, m, x0, y0, x1, y1, r0, r1=None):
        r1 = r0 if r1 is None else r1
        for t in np.linspace(0, 1, 24):
            self.e(m, x0+(x1-x0)*t, y0+(y1-y0)*t, r0+(r1-r0)*t)

    def render(self, rim=RIM, ticks=0):
        big = np.array(self.mat)
        solid = (big > 0).astype(np.uint8)
        # a dome over the whole silhouette, then light from the upper left
        dist = cv2.distanceTransform(solid, cv2.DIST_L2, 5) / S
        height = np.sqrt(np.minimum(dist, 7.0)) * 2.6
        height = cv2.GaussianBlur(height, (0, 0), 1.1*S)
        gy, gx = np.gradient(height, 1.0/S)
        n = np.stack([-gx, -gy, np.ones_like(gx)], -1)
        n /= np.linalg.norm(n, axis=-1, keepdims=True)
        light = n @ (np.array([-.42, -.62, .66]) / np.linalg.norm([-.42, -.62, .66]))
        light = np.clip(light*1.05, 0, 1)
        h, w = self.h, self.w
        cover = solid.reshape(h, S, w, S).mean((1, 3))
        lit = (light*solid).reshape(h, S, w, S).sum((1, 3)) / np.maximum(solid.reshape(h, S, w, S).sum((1, 3)), 1)
        blocks = big.reshape(h, S, w, S).transpose(0, 2, 1, 3).reshape(h, w, S*S)
        mat = np.zeros((h, w), int)
        for y in range(h):
            for x in range(w):
                v = blocks[y, x][blocks[y, x] > 0]
                if cover[y, x] >= .5:
                    mat[y, x] = np.bincount(v).argmax()
        # fur: short streaks of lighter and darker value along the coat
        streak = cv2.GaussianBlur(RNG.normal(0, 1, (h, w)).astype(np.float32), (0, 0), sigmaX=1.6, sigmaY=.5)
        lit = lit + streak*ticks
        out = np.zeros((h, w, 4), np.uint8)
        idx = np.zeros((h, w), int)
        for y in range(h):
            for x in range(w):
                if mat[y, x]:
                    th, cols = RAMP[MATS[mat[y, x]-1]]
                    idx[y, x] = cols[int(np.searchsorted(th, lit[y, x]))]
        inside = np.pad(mat > 0, 1)
        edge = (mat > 0) & ~(inside[:-2, 1:-1] & inside[2:, 1:-1] & inside[1:-1, :-2] & inside[1:-1, 2:])
        for y, x in zip(*np.where(edge)):
            if any((x+.5-kx)**2 + (y+.5-ky)**2 < kr*kr for kx, ky, kr in self.keep):
                continue
            m = MATS[mat[y, x]-1]
            if rim is None or m in ('fringe', 'white'):
                continue
            idx[y, x] = RIM2 if m == 'cream' else rim
        out[..., :3] = PAL[idx]
        out[..., 3] = np.where(mat > 0, 255, 0)
        self.idx, self.matmap = idx, mat
        return out

    def put(self, out, x, y, entry):
        out[int(y), int(x), :3] = PAL[entry]
        out[int(y), int(x), 3] = 255


def body():
    p = Part('body')
    # haunch at the left, deep chest at the right, an arched back between
    p.e('coat', 14, 16, 12.5, 12)
    p.e('coat', 22, 14.5, 12, 10.5)
    p.e('coat', 30, 14, 10, 10)
    p.e('cream', 31, 21.5, 9, 4.6)
    p.e('cream', 22, 24.5, 11, 3.2)
    p.e('cream', 37.5, 16, 3.2, 6)
    # the cream must stay inside the coat's outline
    solid = Image.new('L', p.mat.size, 0)
    d = ImageDraw.Draw(solid)
    for cx, cy, rx, ry in [(14, 16, 12.5, 12), (22, 14.5, 12, 10.5), (30, 14, 10, 10)]:
        d.ellipse([(cx-rx)*S, (cy-ry)*S, (cx+rx)*S, (cy+ry)*S], fill=255)
    m = np.array(p.mat)
    m[np.array(solid) == 0] = 0
    p.mat = Image.fromarray(m)
    p.keep = [(36, 8, 7)]           # the neck runs on into the head
    return p.render(ticks=.07)


def head():
    p = Part('head')
    # far ear, then skull, short blunt muzzle, near ear with its tuft
    p.e('coat', 17.5, 7.5, 2.8, 4.6)
    p.p('coat', 16.5, 4, 18.6, .4, 19.6, 4.5)
    p.e('coat', 13.5, 16.5, 10.6, 9.4)
    p.e('coat', 22, 19.2, 5.4, 5.0)
    p.e('coat', 8, 20.5, 6, 6)
    p.e('coat', 10, 7.6, 3.4, 5.2)
    p.p('coat', 8.2, 4.4, 9.6, .2, 12, 4)
    p.e('ear', 10.3, 8.4, 1.5, 2.9)
    p.e('cream', 18.5, 23.2, 7.6, 3.4)
    p.e('cream', 24.2, 21, 2.9, 2.6)
    p.e('cream', 17.3, 14.6, 3.7, 3.8)     # the pale ring round the eye
    p.e('eye', 17.6, 14.8, 2.6, 2.75)
    p.e('dark', 26.6, 18.2, 1.4, 1.3)
    p.keep = [(5, 22, 7.5)]
    out = p.render(ticks=.06)
    p.put(out, 16, 13, T('white')[0])          # catch-light
    p.put(out, 25, 21, RIM2)         # a small smile
    p.put(out, 24, 22, RIM2)
    return out


def tail():
    p = Part('tail')
    # a long plume: base at (3,15), tip at (57,15); thin at the root
    def half(u):
        return 3.2 + 10.6*np.sin(np.clip(u, 0, 1)**.62 * np.pi*.5)**1.2 * (1 if u < .86 else np.sqrt(max(0, 1-((u-.86)/.14)**2)))
    xs = np.linspace(0, 1, 60)
    top = [(3+54*u, 15-half(u)) for u in xs]
    bot = [(3+54*u, 15+half(u)) for u in xs[::-1]]
    p.d.polygon([(x*S, y*S) for x, y in top+bot], fill=MATS.index('fringe')+1)
    for m, k in (('coat', .74), ('core', .34)):
        t2 = [(3+54*u*(.97 if m == 'coat' else .9), 15-half(u)*k) for u in xs]
        b2 = [(3+54*u*(.97 if m == 'coat' else .9), 15+half(u)*k) for u in xs[::-1]]
        p.d.polygon([(x*S, y*S) for x, y in t2+b2], fill=MATS.index(m)+1)
    out = p.render(rim=None, ticks=.10)
    # ragged fur: nibble the pale fringe and let coat hairs run out into it
    mat = p.matmap
    fr = MATS.index('fringe')+1
    for y in range(p.h):
        for x in range(p.w):
            if mat[y, x] != fr:
                continue
            edge = y == 0 or y == p.h-1 or mat[y-1, x] == 0 or mat[min(y+1, p.h-1), x] == 0
            if edge and (x*7 + y*3) % 5 == 0:
                out[y, x, 3] = 0
            elif (x*5 + y*11) % 7 == 0:
                out[y, x, :3] = TONE['coat3']
    return out


def limb(name):
    p = Part(name)
    if name == 'arm':           # shoulder (5,4) to elbow (5,12)
        p.cap('coat', 5, 4, 5, 12, 3.8, 3.0)
        p.keep = [(5, 3, 5.5)]
    elif name == 'hand':        # elbow (5,3) to wrist (5,14), a small paw forward
        p.cap('coat', 5, 3, 5, 13, 3.1, 2.4)
        p.cap('paw', 5, 15.5, 10.5, 16.6, 2.3, 1.9)
        p.keep = [(5, 2, 4.2)]
    elif name == 'thigh':       # hip (10,7) to knee (11,19): the round haunch
        p.e('coat', 11, 11, 9.6, 10.2)
        p.e('coat', 11.5, 17.5, 6, 5.4)
        p.keep = [(8, 3, 9.5)]
    else:                       # knee (6,3) to heel (6,17), the long hind foot forward
        p.cap('coat', 6, 3, 6, 15, 4.2, 3.0)
        p.cap('paw', 5.5, 18.4, 21, 19.2, 2.5, 2.0)
        p.keep = [(6, 2, 5.4)]
    out = p.render(rim=T('limb')[0], ticks=.06)
    if name in ('hand', 'foot'):    # toes
        y = 17 if name == 'hand' else 20
        for x in ((8, 10) if name == 'hand' else (14, 17, 20)):
            if out[y, x, 3]:
                p.put(out, x, y, RIM)
    return out


def paint():
    sheet = np.zeros((SHEET[1], SHEET[0], 4), np.uint8)
    for name, im in [('body', body()), ('head', head()), ('tail', tail()),
                     ('arm', limb('arm')), ('hand', limb('hand')),
                     ('thigh', limb('thigh')), ('foot', limb('foot'))]:
        x, y, w, h = RECT[name]
        sheet[y:y+h, x:x+w] = im
    return Image.fromarray(sheet, 'RGBA')


if __name__ == '__main__':
    im = paint()
    im.save(Path(__file__).with_name('squirrel_parts.png'))
    if len(sys.argv) > 1:
        big = Image.new('RGB', im.size, (120, 60, 40))
        big.paste(im, (0, 0), im)
        big.resize((im.width*6, im.height*6), Image.Resampling.NEAREST).save(sys.argv[1])
