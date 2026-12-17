"""The six downtown towers of the title, drawn from photographs, all to one scale.

933 feet of Columbia Center is 157 pixels, and every other tower is its real height
at that same scale.  Writes landmark2..7.png, and their sizes and pivots in manifest.json.
"""
from pathlib import Path
import json, math, random
from PIL import Image

ART = Path(__file__).resolve().parents[1] / 'assets/source/title/reference_city'
FEET = {2: 933, 3: 484, 4: 514, 5: 772, 6: 741, 7: 722}
def tall(k): return round(FEET[k] * 157 / 933)

COL = {'clear': (0, 0, 0), 'black': (4, 7, 11), 'glass': (16, 21, 26), 'floor': (53, 61, 68),
       'edge': (107, 122, 132), 'navy': (4, 9, 35), 'pane': (0, 33, 57), 'amber': (181, 90, 33),
       'warm': (255, 237, 120), 'cool': (135, 189, 206), 'dim': (87, 139, 167), 'white': (231, 247, 255),
       'sky': (165, 206, 231), 'gran1': (112, 92, 88), 'gran2': (76, 62, 64), 'gran3': (46, 38, 44),
       'blue1': (28, 66, 92), 'blue2': (14, 40, 62), 'stone1': (140, 146, 140), 'stone2': (92, 92, 90)}
KEY = list(COL)

class Tower:
    def __init__(s, k, w, seed):
        s.k, s.w, s.h = k, w, tall(k)
        s.im = Image.new('P', (s.w, s.h)); s.rng = random.Random(seed)
        s.im.putpalette([v for c in KEY for v in COL[c]] + [0] * (768 - 3 * len(KEY)))
    def put(s, x, y, c):
        if 0 <= x < s.w and 0 <= y < s.h: s.im.putpixel((x, y), KEY.index(c))
    def row(s, x0, x1, y, c):
        for x in range(x0, x1 + 1): s.put(x, y, c)
    def col(s, x, y0, y1, c):
        for y in range(y0, y1 + 1): s.put(x, y, c)
    def lights(s, xs, ys, off, some=0.18, busy=0.5, kinds=('warm', 'amber', 'amber', 'cool', 'dim')):
        """rooms along each floor: mostly dark, lit in runs, and now and then a whole floor at work"""
        for y in ys:
            p = busy if s.rng.random() < 0.2 else some; run = 0; kind = None
            for x in xs(y) if callable(xs) else xs:
                if run <= 0 and s.rng.random() < p: run = s.rng.randint(1, 4); kind = s.rng.choice(kinds)
                s.put(x, y, (kind if s.rng.random() < 0.8 else 'amber') if run > 0 else off); run -= 1
    def save(s): s.im.save(ART / f'landmark{s.k}.png', transparency=0)

def columbia():
    t = Tower(2, 49, 1985); H = t.h
    slabs = [(0, 20, lambda x: 12 if x < 4 else 2), (21, 32, lambda x: 33 + (0, 0, 1, 3)[max(0, x - 29)]),
             (33, 48, lambda x: 56 + (0, 0, 1, 2, 4)[max(0, x - 44)])]
    for n, (l, r, top) in enumerate(slabs):
        for x in range(l, r + 1):
            u = (x - l) / (r - l)
            for y in range(top(x), H):
                c = 'glass' if u < 0.7 else 'black'         # the curve turns away from the light
                if y % 4 == 0: c = 'floor' if u < 0.25 else 'glass' if u > 0.7 else 'pane'
                t.put(x, y, c)
            t.put(x, top(x), 'edge')
        t.lights(lambda y: [x for x in range(l + 2, r, 2) if y > top(x) + 5], range(2, H - 8, 4), 'black', 0.10, 0.5)
        t.col(l, top(l), H - 1, 'edge')                     # each slab's corner catches the moon
        if n < 2: t.col(r, top(r), H - 1, 'black')
        else: t.col(r, top(r), H - 1, 'floor')
    t.row(5, 19, 5, 'floor'); t.col(7, 0, 1, 'edge'); t.col(16, 0, 1, 'edge')
    t.row(0, 48, H - 7, 'gran1')
    for y in range(H - 6, H):
        for x in range(49): t.put(x, y, 'gran2' if x % 6 == 0 else 'warm' if y in (H - 4, H - 3) else 'gran3')
    t.save()

def smith():
    """white terracotta: a 21-storey block, the slim tower out of its right side, and the pyramid"""
    t = Tower(3, 29, 1914); H = t.h; block = 42; sl, sr = 14, 27; cx = 20; cap = 19
    for y in range(block, H):
        for x in range(0, 29): t.put(x, y, 'stone1' if x < 12 else 'stone2')
    for y in range(cap, H):
        for x in range(sl, sr + 1): t.put(x, y, 'stone1' if x < sl + 9 else 'stone2')
    t.col(sl - 1, block, H - 1, 'floor')
    for y in range(5, cap):                                 # the pyramid, floodlit down its left side
        w = (y - 4) * 7 / (cap - 5)
        for x in range(math.ceil(cx - w), int(cx + 1 + w) + 1): t.put(x, y, 'stone1' if x <= cx else 'stone2')
        if y in (10, 14): t.put(cx, y, 'warm')
    t.col(cx, 1, 4, 'edge'); t.put(cx, 0, 'warm'); t.put(cx, 3, 'white'); t.put(cx, 4, 'white')
    t.row(sl - 1, sr + 1, cap, 'white'); t.row(sl, sr, cap + 1, 'floor')
    t.lights([16, 18, 20, 22, 24, 26], range(cap + 3, H - 6, 3), 'glass', 0.25, 0.7, ('warm', 'warm', 'amber'))
    t.lights([2, 4, 6, 8, 10], range(block + 3, H - 6, 3), 'glass', 0.25, 0.7, ('warm', 'warm', 'amber'))
    t.row(0, 12, block, 'white'); t.row(0, 12, block + 1, 'stone2')
    for y in (H - 5, 59): t.row(0, 28, y, 'stone2')
    for x in range(29): t.put(x, H - 3, 'warm' if x % 4 in (1, 2) else 'stone2'); t.put(x, H - 2, 'glass' if x % 4 in (1, 2) else 'stone2')
    t.save()

def rainier():
    """a white box of thin ribs standing on a pedestal that curves in under it like a golf tee"""
    t = Tower(4, 31, 1977); H = t.h; ped = H - 22; face = 19
    for y in range(ped):
        for x in range(31):
            rib = x % 2 == 0
            t.put(x, y, ('stone1' if rib else 'glass') if x < face else ('stone2' if rib else 'black'))
    t.lights(range(1, face, 2), range(7, ped - 2, 2), 'glass', 0.13, 0.5)
    t.lights(range(face + 2, 30, 2), range(7, ped - 2, 2), 'black', 0.08, 0.4)
    for y in range(1, 5):
        for x in range(31): t.put(x, y, 'stone1' if x < face else 'stone2')
    t.row(0, 30, 0, 'edge'); t.row(0, 30, ped - 1, 'floor'); t.col(face, 0, ped - 1, 'floor')
    for y in range(ped, H):
        u = (y - ped) / (H - 1 - ped); inset = 8.5 * (1 - (1 - u) ** 2.2)
        l, r = round(inset), round(30 - inset); m = round(l + (r - l) * 0.62)
        for x in range(l, r + 1): t.put(x, y, 'stone2' if x < m else 'floor')
        t.put(l, y, 'stone1')
    t.save()

def third():
    """1201 Third: granite shoulders, blue glass bowed out between them, an arch, then the lit pyramid"""
    t = Tower(5, 35, 1988); H = t.h; roof = 14; step = 46
    def ends(y): return (2, 32) if y < step else (0, 34)
    for y in range(roof, H):
        l, r = ends(y)
        for x in range(l, r + 1):
            c = 'gran1' if x < 12 else 'blue1' if x < 16 else 'blue2' if x < 23 else 'gran2'
            if 12 <= x < 23 and y % 2: c = 'blue2' if x < 16 else 'pane'
            t.put(x, y, c)
        t.put(l, y, 'stone1' if y % 2 else 'gran1'); t.put(r, y, 'gran3')
    for xs, off in (([3, 5, 8, 10], 'pane'), ([24, 26, 29, 31], 'black')):
        t.lights(xs, range(roof + 8, H - 9, 2), off, 0.16, 0.5)
    t.lights([13, 14, 17, 18, 20, 21], range(roof + 11, H - 9, 2), 'pane', 0.10, 0.5, ('cool', 'dim', 'sky', 'warm'))
    for x in (12, 17 - 1, 19, 23): t.col(x, roof + 8, H - 8, 'gran2' if x in (12, 23) else 'blue1')
    for x in range(8, 27):                                  # the great arch over the glass
        y = roof + 9 - round(7 * math.sqrt(max(0, 1 - ((x - 17) / 9.5) ** 2)))
        for yy in range(y + 1, roof + 10): t.put(x, yy, 'blue2' if yy % 2 else 'dim')
        t.put(x, y, 'white'); 
    t.row(1, 33, roof, 'stone1'); t.row(1, 33, roof + 1, 'gran2')
    t.row(0, 34, step, 'stone1'); t.row(0, 34, step + 1, 'gran3')
    for y in range(4, roof):                                # stepped pyramid, floodlit at night
        w = (y - 3) * 11 / (roof - 4)
        for x in range(round(17 - w), round(17 + w) + 1):
            t.put(x, y, ('sky' if y % 2 else 'cool') if x <= 17 else ('dim' if y % 2 else 'blue1'))
    t.col(17, 0, 3, 'white'); t.put(16, 3, 'sky'); t.put(18, 3, 'dim')
    for y in range(H - 7, H):
        for x in range(35): t.put(x, y, 'gran1' if y == H - 7 or x % 5 == 0 else 'warm' if y in (H - 5, H - 4) else 'gran3')
    t.save()

def union():
    """Two Union Square: a dark flat flank, then a bowed silver face in fine level bands; curved crown"""
    t = Tower(6, 33, 1989); H = t.h
    def top(x): return 9 if x < 10 else 3 + round(2.2 * ((x - 20) / 12) ** 2) if x < 29 else 7 + (x - 29)
    for x in range(33):
        u = (x - 10) / 22
        for y in range(top(x), H):
            if x < 10: c = 'glass' if y % 3 else 'floor'
            elif y % 3 == 0: c = 'edge' if u < 0.3 else 'stone1' if u < 0.65 else 'edge' if u < 0.85 else 'floor'
            else: c = 'blue2' if u < 0.65 else 'pane' if u < 0.88 else 'navy'
            t.put(x, y, c)
        t.put(x, top(x), 'stone1' if x > 9 else 'edge')
    t.lights(range(2, 9, 2), range(14, H - 14, 3), 'black', 0.12, 0.5)
    t.lights(range(12, 31), range(13, H - 14, 3), 'blue2', 0.05, 0.22, ('cool', 'warm', 'amber', 'sky'))
    for y in range(6, 11):
        for x in range(11, 29): t.put(x, y, 'stone2' if x < 26 else 'floor')
    t.col(10, 5, H - 1, 'sky'); t.col(0, 9, H - 1, 'floor')
    t.col(20, 0, 3, 'edge'); t.put(21, 0, 'amber'); t.put(22, 0, 'amber')       # the flag on its roof
    for y in range(H - 13, H):
        for x in range(33): t.put(x, y, ('stone1' if x >= 10 else 'stone2') if y % 3 == 0 else 'glass')
    t.row(1, 31, H - 3, 'warm'); t.row(1, 31, H - 2, 'amber')
    t.save()

def municipal():
    """Seattle Municipal Tower: pale bands, corners cut off in facets, shoulders stepping in to a small cap"""
    t = Tower(7, 31, 1990); H = t.h
    def ends(y):
        if y < 4: return 11, 19
        if y < 9: return 8, 22
        if y < 16: return 5, 25
        if y < 24: return 2, 28
        return 0, 30
    for y in range(1, H):
        l, r = ends(y)
        for x in range(l, r + 1):
            f = 0 if x < 7 else 1 if x < 21 else 2          # three facets, the middle one to the light
            if y % 3 == 0: c = ('gran1', 'stone1', 'gran2')[f]
            elif f != 1 and x % 3 == 0: c = ('gran2', '', 'gran3')[f]
            else: c = ('glass', 'pane', 'black')[f]
            t.put(x, y, c)
        if l <= 7: t.put(7, y, 'gran1')
        if r >= 21: t.put(21, y, 'gran2')
        t.put(l, y, 'stone2'); t.put(r, y, 'gran3')
    for y in (1, 4, 9, 16, 24):
        l, r = ends(y)
        t.row(l, r, y, 'stone1')
    t.lights(lambda y: [x for x in range(9, 20) if x > ends(y)[0] and x < ends(y)[1]], range(7, H - 8, 3), 'pane', 0.07, 0.3, ('warm', 'warm', 'amber', 'cool'))
    t.lights(lambda y: [x for x in (1, 2, 4, 5) if x > ends(y)[0]], range(28, H - 8, 3), 'glass', 0.12, 0.4, ('warm', 'amber'))
    t.lights(lambda y: [x for x in (23, 25, 26, 28) if x < ends(y)[1]], range(28, H - 8, 3), 'black', 0.12, 0.4, ('warm', 'amber'))
    t.put(15, 0, 'edge')
    t.row(0, 30, H - 7, 'stone1')
    for y in range(H - 6, H):
        for x in range(31): t.put(x, y, 'gran1' if x % 6 in (0, 1) else 'warm' if y in (H - 4, H - 3) else 'gran3')
    t.save()

for f in (columbia, smith, rainier, third, union, municipal): f()
m = json.loads((ART / 'manifest.json').read_text())
for e in m['landmarks']:
    if e['id'] in FEET:
        w, h = Image.open(ART / f"landmark{e['id']}.png").size
        e['size'] = [w, h]; e['pivot'] = [w // 2, h]
(ART / 'manifest.json').write_text(json.dumps(m, indent=2) + '\n')

# The contact sheet: all nine as they stand, two pixels to one.
sheet = Image.new('RGB', (960, 360), (2, 8, 20)); x = 16
for k in (0, 8, 6, 4, 5, 7, 2, 3, 1):
    im = Image.open(ART / f'landmark{k}.png').convert('RGBA')
    im = im.resize((im.width * 2, im.height * 2), 0)
    sheet.paste(im, (x, 345 - im.height), im); x += im.width + 8
sheet.save(ART / 'contact_sheet.png')
