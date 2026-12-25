"""Paint Ruby the cardinal's parts (bird_parts.png), the way paint_hazel.py paints Hazel.

Shapes are drawn four times over-size, lit as rounded volumes from the upper left, brought
down to size and set in a few flat tones with a dark rim. The tones are colours the scene
palette really holds (read off a screenshot of the built program: firelight_palette.bin is
older and differs), so the builder's quantizer has nothing to dither. Rectangles and joints
mirror the BD table in src/critters.c. Run: python paint_ruby.py [preview.png]
"""
import sys
from pathlib import Path
import numpy as np
import cv2
from PIL import Image, ImageDraw

S = 4
SHEET = (120, 72)
RECT = {  # name: rect on the sheet (x, y, w, h)
    'body': (1, 1, 38, 28), 'head': (42, 1, 30, 34), 'wing': (75, 1, 40, 46),
    'tail': (1, 32, 38, 14), 'face': (42, 37, 26, 34),
}
RIM, SEAM, INK = (36, 12, 4), (71, 12, 5), (8, 4, 5)
RAMP = {  # material: (thresholds, colours dark to light)
    'coat': ((.34, .56, .80, .95), ((129, 7, 5), (161, 11, 7), (197, 20, 7), (254, 38, 7), (255, 64, 25))),
    'belly': ((.34, .62, .88), ((197, 20, 7), (255, 64, 25), (255, 92, 49), (255, 117, 57))),
    'wing': ((.40, .82), ((129, 7, 5), (161, 11, 7), (197, 20, 7))),
    'quill': ((.42, .80), ((99, 4, 5), (129, 7, 5), (161, 11, 7))),
    'mask': ((.93,), ((8, 4, 5), (27, 8, 4))),
    'beak': ((.45, .74, .92), ((208, 77, 9), (255, 122, 13), (255, 142, 34), (255, 175, 48))),
    'ring': ((2,), ((255, 223, 155),)),
    'eye': ((2,), ((2, 1, 3),)),
}
MATS = list(RAMP)


class Part:
    def __init__(self, name):
        _, _, self.w, self.h = RECT[name]
        self.mat = Image.new('L', (self.w*S, self.h*S), 0)
        self.d = ImageDraw.Draw(self.mat)
        self.keep = []          # (x, y, r): no rim here, the part runs on into its neighbour
        self.seams = []         # dark lines between feathers, put on last

    def e(self, m, cx, cy, rx, ry=None):
        ry = rx if ry is None else ry
        self.d.ellipse([(cx-rx)*S, (cy-ry)*S, (cx+rx)*S, (cy+ry)*S], fill=MATS.index(m)+1)

    def p(self, m, *pts):
        self.d.polygon([(x*S, y*S) for x, y in zip(pts[::2], pts[1::2])], fill=MATS.index(m)+1)

    def inside(self, draw):
        """Paint only where there is something already: markings never leave the outline."""
        before = np.array(self.mat)
        draw()
        after = np.array(self.mat)
        after[before == 0] = 0
        self.mat = Image.fromarray(after)
        self.d = ImageDraw.Draw(self.mat)

    def seam(self, x0, y0, x1, y1, c=SEAM):
        self.seams.append((x0, y0, x1, y1, c))

    def render(self, round_=7.0):
        big = np.array(self.mat)
        solid = (big > 0).astype(np.uint8)
        dist = cv2.distanceTransform(solid, cv2.DIST_L2, 5) / S
        height = np.sqrt(np.minimum(dist, round_)) * 2.6
        height = cv2.GaussianBlur(height, (0, 0), 1.1*S)
        gy, gx = np.gradient(height, 1.0/S)
        n = np.stack([-gx, -gy, np.ones_like(gx)], -1)
        n /= np.linalg.norm(n, axis=-1, keepdims=True)
        light = np.clip(n @ (np.array([-.42, -.62, .66]) / np.linalg.norm([-.42, -.62, .66])) * 1.05, 0, 1)
        h, w = self.h, self.w
        cells = lambda a: a.reshape(h, S, w, S)
        cover = cells(solid).mean((1, 3))
        lit = cells(light*solid).sum((1, 3)) / np.maximum(cells(solid).sum((1, 3)), 1)
        blocks = cells(big).transpose(0, 2, 1, 3).reshape(h, w, S*S)
        out = np.zeros((h, w, 4), np.uint8)
        mat = np.zeros((h, w), int)
        for y in range(h):
            for x in range(w):
                if cover[y, x] >= .5:
                    v = blocks[y, x][blocks[y, x] > 0]
                    mat[y, x] = np.bincount(v).argmax()
                    th, cols = RAMP[MATS[mat[y, x]-1]]
                    out[y, x] = (*cols[int(np.searchsorted(th, lit[y, x]))], 255)
        for x0, y0, x1, y1, c in self.seams:
            k = int(max(abs(x1-x0), abs(y1-y0)))+1
            for i in range(k+1):
                x, y = int(x0+(x1-x0)*i/k), int(y0+(y1-y0)*i/k)
                if 0 <= x < w and 0 <= y < h and mat[y, x]:
                    out[y, x, :3] = c
        pad = np.pad(mat > 0, 1)
        edge = (mat > 0) & ~(pad[:-2, 1:-1] & pad[2:, 1:-1] & pad[1:-1, :-2] & pad[1:-1, 2:])
        for y, x in zip(*np.where(edge)):
            if not any((x+.5-kx)**2 + (y+.5-ky)**2 < r*r for kx, ky, r in self.keep):
                out[y, x, :3] = RIM
        return out


def put(out, x, y, c):
    out[y, x] = (*c, 255)


def body():
    p = Part('body')
    p.e('coat', 24.5, 12.8, 12.2, 11.4)         # the deep chest, a smooth back, the rump behind it
    p.e('coat', 18, 15, 13, 10.4)
    p.e('coat', 11.5, 17.4, 10, 7.6)
    p.inside(lambda: (p.e('belly', 28, 20, 9.5, 6.4), p.e('belly', 18, 24.2, 10, 3.6)))
    # the folded wing: three flat bands of feathers, each darker than the last
    p.p('quill', 14, 13, 24, 16, 13, 23.4, 1, 24.6, 3, 20.5)
    p.p('wing', 13, 7.6, 25, 9, 23, 17.4, 12, 21.4, 6.5, 18.6)
    p.e('wing', 20, 11.4, 7.6, 6.2)
    p.inside(lambda: p.e('coat', 22, 8.6, 6.4, 4.2))
    p.seam(4, 21.5, 14, 17.5)
    p.seam(4, 23.2, 16, 20)
    p.seam(9, 17.5, 20, 17.8)
    p.seam(13, 12.8, 25, 13.2)
    p.keep = [(31, 5, 8), (3, 14, 4)]           # the neck and the tail run on
    return p.render()


def head():
    p = Part('head')
    p.p('coat', 20.5, 13.5, 16, 7, 10, 3, 2.6, .5, 4.6, 5.6, 5.4, 10.5, 4.2, 18)       # the crest, swept up and back
    p.e('coat', 13, 20, 9.4, 9.2)
    p.e('coat', 11, 26.5, 7.6, 6)
    p.inside(lambda: (p.e('mask', 21.4, 21.6, 4.8, 6.4), p.e('mask', 18.6, 26, 4.6, 3.2)))
    p.p('beak', 20.4, 16.6, 24.5, 17.2, 29.6, 22.6, 24.6, 26.4, 20.6, 26)
    p.e('ring', 15.6, 18.6, 3.5, 3.6)
    p.e('eye', 15.9, 18.7, 2.6, 2.75)
    p.seam(21, 22.4, 28, 22.6, (133, 37, 4))
    p.keep = [(10, 30, 7.5)]
    out = p.render()
    put(out, 15, 17, (255, 255, 249))           # the catch-light
    put(out, 14, 17, (255, 255, 249))
    return out


def face():
    """Her head from the front: she turns to look at whoever is watching."""
    p = Part('face')
    p.p('coat', 7, 13, 11, 6, 13.6, .4, 16, 6, 19.4, 13)
    p.e('coat', 13, 20, 9.8, 9.4)
    p.e('coat', 13, 26.5, 8, 6)
    p.inside(lambda: (p.e('mask', 13, 23.6, 5.4, 5.6),))
    p.e('ring', 7.4, 18.4, 3.1, 3.4)
    p.e('ring', 18.6, 18.4, 3.1, 3.4)
    p.e('eye', 7.6, 18.5, 2.3, 2.6)
    p.e('eye', 18.4, 18.5, 2.3, 2.6)
    p.p('beak', 9.6, 20.6, 16.4, 20.6, 13, 28)
    p.seam(10, 23, 16, 23, (133, 37, 4))
    p.keep = [(13, 32, 7)]
    out = p.render()
    for x in (7, 18):
        put(out, x, 17, (255, 255, 249))
    return out


def wing():
    p = Part('wing')
    # shoulder at (30,6), tip at (9,43): flight feathers, the band above them, the bright shoulder
    p.p('quill', 33, 6, 32, 18, 27, 31, 19, 41, 9.5, 44.6, 8.6, 40.4, 4.4, 38, 5.4, 33.6,
        2, 30, 4.6, 26, 3, 21.4, 7.4, 19.4, 8, 14.4, 16, 9)
    p.p('wing', 33.5, 5, 32, 17, 26.6, 28, 20, 34, 14, 31, 11.4, 25, 12, 18, 18, 8)
    p.p('coat', 34.4, 6, 33, 14, 28.6, 21.6, 23, 23, 18.8, 18, 20.4, 9.6, 26, 3)
    p.e('coat', 28.6, 7.6, 6, 5.6)
    for x0, y0, x1, y1 in ((13, 31, 6, 37), (11.6, 26, 3.6, 30), (12, 21, 5, 24.6), (17, 34, 10, 41)):
        p.seam(x0, y0, x1, y1, RIM)
    for x0, y0, x1, y1 in ((20, 19, 13, 23), (24, 23, 17, 29), (28.4, 21.6, 23.6, 30)):
        p.seam(x0, y0, x1, y1)
    p.keep = [(30, 5, 6)]
    return p.render(4.0)


def tail():
    p = Part('tail')
    p.p('wing', 36, 1.6, 36, 8.4, 22, 11, 3.4, 13.4, 1, 10, 1.6, 6.6, 20, 3.2)
    p.inside(lambda: p.p('coat', 37, 0, 37, 5, 20, 6.4, 12, 6.6, 14, 3))
    p.seam(4, 9.4, 28, 6.4)
    p.seam(6, 11.4, 26, 8.6)
    p.keep = [(35, 5, 5)]
    return p.render(3.5)


def paint():
    sheet = np.zeros((SHEET[1], SHEET[0], 4), np.uint8)
    for name, make in (('body', body), ('head', head), ('wing', wing), ('tail', tail), ('face', face)):
        x, y, w, h = RECT[name]
        sheet[y:y+h, x:x+w] = make()
    return Image.fromarray(sheet, 'RGBA')


if __name__ == '__main__':
    im = paint()
    im.save(Path(__file__).with_name('bird_parts.png'))
    if len(sys.argv) > 1:
        big = Image.new('RGB', im.size, (120, 90, 70))
        big.paste(im, (0, 0), im)
        big.resize((im.width*8, im.height*8), Image.Resampling.NEAREST).save(sys.argv[1])
