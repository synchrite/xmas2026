"""Paints Santa's plate of cookies and his milk for the living room, and writes them into src/cookies.h
between the art markers.   python tools/paint_cookies.py [room screenshot .BMP] [preview .png]

Drawn eight times too large, lit by the fire on the left, brought down and dithered to colours that are really in the
room's palette (read from an 8-bit screenshot), so pal_nearest() in the program finds each of them exactly.
"""
import os, sys, math
from PIL import Image, ImageDraw
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
K, W, H = 8, 74, 34                 # scale, sprite size; its top-left corner is on the screen at OX, OY
OX, OY = 458, 392
CW, CH, CX, CY = 17, 11, 12, 16     # the front cookie, the one that gets bitten
B4 = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5]
CHARS = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789'


def mix(a, b, t): return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


class Art:
    def __init__(s, w, h):
        s.w, s.h = w, h; s.im = Image.new('RGBA', (w * K, h * K), (0, 0, 0, 0)); s.shadow = [[0] * w for _ in range(h)]
    def shape(s, inside, box, col):
        """every fine pixel inside(x,y) gets col(x,y), in sprite pixels"""
        px = s.im.load()
        for y in range(max(0, int(box[1] * K)), min(s.h * K, int(box[3] * K) + 1)):
            for x in range(max(0, int(box[0] * K)), min(s.w * K, int(box[2] * K) + 1)):
                fx, fy = (x + .5) / K, (y + .5) / K
                if inside(fx, fy):
                    c = col(fx, fy)
                    if c: px[x, y] = tuple(int(max(0, min(255, v))) for v in c[:3]) + (255,)
    def ell(s, cx, cy, rx, ry, col):
        s.shape(lambda x, y: ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1, (cx - rx, cy - ry, cx + rx, cy + ry), col)
    def shade(s, cx, cy, rx, ry, d):
        for y in range(s.h):
            for x in range(s.w):
                e = ((x + .5 - cx) / rx) ** 2 + ((y + .5 - cy) / ry) ** 2
                if e < 1: s.shadow[y][x] = max(s.shadow[y][x], d * min(1, (1 - e) * 2.2))


DARK = (52, 18, 12)


def cookie(a, cx, cy, rx, ry, base, icing=None, chips=(), thick=1.7, outline=None):
    lit, dim = mix(base, (255, 222, 150), .45), mix(base, (90, 30, 14), .62)
    a.ell(cx, cy + thick, rx + .55, ry + .55, lambda x, y: DARK)                      # the dark line round it
    a.ell(cx, cy, rx + .55, ry + .55, lambda x, y: DARK)
    a.ell(cx, cy + thick, rx, ry, lambda x, y: mix(dim, base, .35 if x < cx else 0))  # its thickness
    f = lambda c0, c1: (lambda x, y: mix(c0, c1, max(0, min(1, .5 + (x - cx) / rx * .42 + (y - cy) / ry * .22))))
    a.ell(cx, cy, rx, ry, f(lit, mix(base, dim, .35)))
    if icing:
        a.ell(cx, cy - .15, rx * .74, ry * .72, f(mix(icing, (255, 245, 210), .5), mix(icing, (60, 14, 10), .35)))
    for x, y, c in chips:
        a.ell(cx + x, cy + y, .95, .62, lambda u, v, c=c: c)


CHOC, TAN = (74, 30, 16), (214, 122, 56)
RED, GREEN, CREAM, GOLD = (206, 34, 22), (44, 104, 44), (255, 236, 196), (255, 201, 60)


def plate(a):
    cx, cy = 20, 25
    a.shade(cx + 7, cy + 3.6, 21, 4.2, .8)
    a.ell(cx, cy + 1.2, 18.6, 5.6, lambda x, y: DARK)
    a.ell(cx, cy + .7, 18, 5.2, lambda x, y: mix((214, 150, 112), (116, 60, 44), min(1, max(0, (x - 2) / 34))))
    lip = lambda x, y: mix((255, 246, 218), (196, 134, 104), min(1, max(0, (x - 4) / 34)))
    a.ell(cx, cy, 18, 5, lip)
    a.shape(lambda x, y: .74 < ((x - cx) / 18) ** 2 + ((y - cy) / 5) ** 2 < .9, (0, 18, 40, 32),
            lambda x, y: mix((224, 44, 24), (124, 24, 16), min(1, max(0, (x - 4) / 34))))     # a red line round the rim
    a.ell(cx, cy + .2, 13, 3.3, lambda x, y: mix((198, 132, 98), (248, 214, 176), min(1, max(0, (x - 8) / 24))))


def glass(a, full):
    cx, r0, r1, top, bot = 47, 5.9, 4.7, 5.5, 26
    a.shade(cx + 7, bot + 1.2, 10, 2.9, .85)
    rad = lambda y: r0 + (r1 - r0) * (y - top) / (bot - top)
    body = lambda e: (lambda x, y: abs(x - cx) <= rad(y) + e and top <= y <= bot or ((x - cx) / (r1 + e)) ** 2 + ((y - bot) / (1.7 + e)) ** 2 <= 1 and y > bot
                      or ((x - cx) / (r0 + e)) ** 2 + ((y - top) / (1.8 + e)) ** 2 <= 1)
    box = (cx - 8, 2, cx + 8, bot + 4)
    a.shape(body(.65), box, lambda x, y: (70, 34, 28))
    side = lambda x, y: (x - cx) / rad(y)
    # the empty glass: dark room seen through it, light down both edges
    a.shape(body(0), box, lambda x, y: mix((94, 44, 34), (150, 84, 60), max(0, -side(x, y))) if abs(side(x, y)) < .8 else ((255, 206, 150) if x < cx else (190, 108, 78)))
    lvl = 9.4 if full else 23.6
    if full:
        a.shape(lambda x, y: body(-.75)(x, y) and y >= lvl, box,
                lambda x, y: mix((255, 252, 234), (206, 146, 118), max(0, min(1, .32 + side(x, y) * .62))))
        a.ell(cx, lvl, rad(lvl) - .8, 1.5, lambda x, y: mix((255, 255, 244), (240, 200, 168), max(0, min(1, .5 + side(x, y) * .5))))
    else:
        a.shape(lambda x, y: body(-.8)(x, y) and y >= lvl, box, lambda x, y: mix((248, 226, 196), (186, 128, 104), max(0, min(1, .4 + side(x, y) * .6))))
        a.shape(lambda x, y: abs(x - cx) < rad(y) - .8 and abs(y - 9.6 - 1.3 * math.sqrt(max(0, 1 - ((x - cx) / r0) ** 2))) < .55, box, lambda x, y: (236, 196, 164))   # where the milk stood
        a.shape(lambda x, y: abs(x - cx + 1.6 - .1 * math.sin(y)) < .5 and 11 < y < 20, box, lambda x, y: (206, 150, 122))
    a.shape(lambda x, y: .62 < ((x - cx) / r0) ** 2 + ((y - top) / 1.8) ** 2 <= 1, box, lambda x, y: mix((255, 240, 208), (206, 128, 92), max(0, min(1, .5 + (x - cx) / r0 * .5))))
    a.shape(lambda x, y: abs(x - (cx - rad(y) * .62)) < .5 and 11 < y < 22, box, lambda x, y: (255, 255, 246))     # the fire's glint


def note(a):
    a.shade(66, 27.4, 8, 2.2, .85)
    L, R = [(56.2, 27.4), (58.4, 14.6), (69.4, 13.4), (70.8, 26.4)], [(70.8, 26.4), (69.4, 13.4), (72.2, 15.8), (73.4, 27)]
    d = ImageDraw.Draw(a.im); q = lambda p, e=0: [(x * K, y * K) for x, y in p]
    for p in (L, R): d.polygon(q(p), fill=DARK + (255,)); d.line(q(p) + [q(p)[0]], fill=DARK + (255,), width=10)
    d.polygon(q(R), fill=(150, 92, 68, 255)); d.polygon(q(L), fill=(255, 238, 200, 255))
    d.polygon(q([(64, 14), (69.4, 13.4), (70.8, 26.4), (66, 27)]), fill=(240, 206, 164, 255))
    for i, (x0, x1) in enumerate(((60, 67.6), (59.8, 68.4), (59.6, 66.2))):
        y = 17 + i * 2.7; d.line([(x0 * K, y * K), (x1 * K, (y - .8) * K)], fill=(126, 40, 30, 255), width=8)
    d.ellipse([66.6 * K, 23 * K, 69 * K, 25.2 * K], fill=(214, 34, 22, 255))


def base(full):
    a = Art(W, H); plate(a); glass(a, full)
    if full:
        cookie(a, 11.5, 17.2, 6.6, 3.7, TAN, GREEN, [(-2, -.6, GOLD), (1.4, .6, RED), (2.2, -1.2, CREAM), (-.6, 1.3, CREAM)])
        cookie(a, 28.4, 17.6, 6.8, 3.8, TAN, CREAM, [(-2, -.4, RED), (1.6, -1, GREEN), (1, 1.1, RED), (-1, 1.5, GREEN)])
        cookie(a, 20, 13.6, 6.9, 3.7, TAN, RED, [(-2.6, 0, CREAM), (0, -1.2, CREAM), (2.4, .2, CREAM), (0, 1.3, CREAM)])
        cookie(a, 30.2, 22.6, 6.2, 3.3, TAN, None, [(-2.6, -.6, CHOC), (.4, 1.1, CHOC), (2, -.8, CHOC), (-.4, -1.6, CHOC)])
    else:
        import random; r = random.Random(5)
        for i in range(26):
            t, q = r.random() * 6.283, math.sqrt(r.random())
            x, y, s = 23 + math.cos(t) * q * 11, 25 + math.sin(t) * q * 2.9, .5 + r.random() * .6
            a.ell(x + .3, y + .4, s + .25, s * .75 + .2, lambda u, v: (96, 40, 20)); a.ell(x, y, s, s * .7, lambda u, v, c=(TAN if i % 3 else (150, 74, 34)): c)
        for x, y in ((41, 30.2), (36.5, 31.3), (3.5, 31.2)): a.ell(x, y, .8, .55, lambda u, v: (226, 150, 76))
        note(a)
    return a


def front(bites):
    a = Art(CW, CH)
    cookie(a, 8.2, 4.6, 7, 3.7, TAN, None, [(-4, -.4, CHOC), (-1.2, 1.5, CHOC), (1.2, -1.2, CHOC), (3.8, .5, CHOC), (-1.6, -1.8, CHOC), (.6, .4, CHOC)])
    px = a.im.load()
    for bx, by in ((15.2, 2.4), (13.2, 6.6), (10.6, 1.2))[:bites]:
        for y in range(CH * K):
            for x in range(CW * K):
                e = math.hypot((x + .5) / K - bx, ((y + .5) / K - by) * 1.25)
                if e < 3.1: px[x, y] = (0, 0, 0, 0)
                elif e < 3.9 and px[x, y][3]: px[x, y] = (112, 48, 22, 255)
                elif e < 4.7 and px[x, y][3]: px[x, y] = (248, 184, 104, 255)
    return a


def bring_down(a, pal, amp=15):
    """to sprite size, dithered to the palette: a list of rows of palette numbers, -1 clear"""
    out = []; px = a.im.load()
    for y in range(a.h):
        row = []
        for x in range(a.w):
            s, n = [0, 0, 0], 0
            for v in range(K):
                for u in range(K):
                    p = px[x * K + u, y * K + v]
                    if p[3]: n += 1; s[0] += p[0]; s[1] += p[1]; s[2] += p[2]
            th = (B4[(y & 3) * 4 + (x & 3)] + .5) / 16
            if n * 2 < K * K:
                row.append(near(pal, (57, 17, 12)) if a.shadow[y][x] > th else -1); continue
            d = (th - .5) * 2 * amp
            row.append(near(pal, tuple(c / n + d for c in s)))
        out.append(row)
    return out


_memo = {}
def near(pal, c):
    k = tuple(int(v) for v in c)
    if k not in _memo:
        _memo[k] = min(range(16, 256), key=lambda i: (pal[i][0] - k[0]) ** 2 * 3 + (pal[i][1] - k[1]) ** 2 * 4 + (pal[i][2] - k[2]) ** 2 * 2)
    return _memo[k]


def main():
    shot = Image.open(sys.argv[1]); p = shot.getpalette(); pal = [tuple(p[i * 3:i * 3 + 3]) for i in range(256)]
    arts = [bring_down(base(1), pal), bring_down(base(0), pal)] + [bring_down(front(b), pal, 12) for b in range(4)]
    from collections import Counter
    n = Counter(v for a in arts for r in a for v in r if v >= 0)
    keep = [v for v, _ in n.most_common(len(CHARS))]                 # the rarest go to their nearest neighbour among the rest
    to = {v: v if v in keep else min(keep, key=lambda i: sum((pal[i][k] - pal[v][k]) ** 2 for k in range(3))) for v in n}
    arts = [[[to.get(v, -1) for v in r] for r in a] for a in arts]
    used = sorted({v for a in arts for r in a for v in r if v >= 0}, key=lambda i: sum(pal[i]))
    print(len(used), 'colours'); assert len(used) <= len(CHARS)
    enc = lambda a: ''.join('    "' + ''.join('.' if v < 0 else CHARS[used.index(v)] for v in r) + '"\n' for r in a)
    t = '#define CK_W %d\n#define CK_H %d\n#define CK_X %d\n#define CK_Y %d\n#define CKF_W %d\n#define CKF_H %d\n#define CKF_X %d\n#define CKF_Y %d\n' % (W, H, OX, OY, CW, CH, CX, CY)
    t += 'static const unsigned char ck_rgb[%d][3] = {' % len(used) + ', '.join('{%d, %d, %d}' % pal[i] for i in used) + '};\n'
    t += 'static const char ck_full[] =\n' + enc(arts[0]).rstrip('\n') + ';\nstatic const char ck_eaten[] =\n' + enc(arts[1]).rstrip('\n') + ';\n'
    t += 'static const char ck_front[4][CKF_W * CKF_H + 1] = {\n' + ',\n'.join(enc(a).rstrip('\n') for a in arts[2:]) + '};\n'
    f = os.path.join(ROOT, 'src', 'cookies.h')
    if os.path.exists(f):
        s = open(f, encoding='utf8').read(); a, b = s.index('/* art */\n') + 10, s.index('/* end of art */')
        open(f, 'w', encoding='utf8', newline='\n').write(s[:a] + t + s[b:])
    if len(sys.argv) > 2:
        out = Image.new('RGB', (4 * 110 * 4, 70 * 4))
        for k, (b, bite) in enumerate(((0, 0), (0, 2), (0, 3), (1, 3))):
            im = shot.convert('RGB').copy()
            def put(a, ox, oy):
                for y, r in enumerate(a):
                    for x, v in enumerate(r):
                        if v >= 0: im.putpixel((ox + x, oy + y), pal[v])
            put(arts[b], OX, OY); put(arts[2 + bite], OX + CX, OY + CY)
            out.paste(im.crop((440, 370, 550, 440)).resize((440, 280), Image.NEAREST), (k * 440, 0))
        out.save(sys.argv[2])


if __name__ == '__main__':
    main()
