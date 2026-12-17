"""The six downtown towers of the title, drawn from photographs, all to one scale.

933 feet of Columbia Center is 157 pixels, and every other tower is its real height
at that same scale.  Columbia Center is black, as it is; the other five share one set of
evening blues, with lilac, pale blue and amber windows, taken from near.png.  Writes landmark2..7.png, and their sizes and pivots in manifest.json.
"""
from pathlib import Path
import json, math, random
from PIL import Image

ART = Path(__file__).resolve().parents[1] / 'assets/source/title/reference_city'
FEET = {2: 933, 3: 484, 4: 514, 5: 772, 6: 741, 7: 722}
def tall(k): return round(FEET[k] * 157 / 933)

COL = {'clear': (0, 0, 0), 'black': (4, 7, 11), 'glass': (16, 21, 26), 'floor': (53, 61, 68),
       'edge': (107, 122, 132), 'navy': (4, 9, 35), 'pane': (0, 33, 57), 'amber': (181, 90, 33),
       'warm': (255, 237, 120), 'dim': (87, 139, 167), 'white': (231, 247, 255),
       'sky': (165, 206, 231), 'lilac': (222, 173, 231), 'glow': (107, 173, 247),
       # the evening walls, light to dark.  Blue stays at 150 or under: city_lights() in title.c
       # takes anything bluer for a window and makes it flicker.
       'stone1': (74, 118, 150), 'stone2': (33, 78, 128), 'gran1': (14, 62, 112), 'gran2': (4, 40, 84),
       'gran3': (0, 14, 50), 'blue1': (8, 74, 115), 'blue2': (0, 41, 92)}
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
    def lights(s, xs, ys, off, some=0.18, busy=0.5, kinds=('lilac', 'lilac', 'sky', 'white', 'amber')):
        """rooms along each floor: mostly dark, lit in runs, and now and then a whole floor at work"""
        for y in ys:
            p = busy if s.rng.random() < 0.2 else some; run = 0; kind = None
            for x in xs(y) if callable(xs) else xs:
                if run <= 0 and s.rng.random() < p: run = s.rng.randint(1, 4); kind = s.rng.choice(kinds)
                s.put(x, y, kind if run > 0 else off); run -= 1
    def save(s): s.im.save(ART / f'landmark{s.k}.png', transparency=0)

def columbia():
    """One black building, from the owner's model of it.  A single shaft with a bowed front; the top
    third is drawn in from the right, and one lower piece is joined to its right flank.  The left
    wall and the floors run unbroken through all of it, so nothing reads as a second tower."""
    t = Tower(2, 38, 1985); H = t.h
    mid, low = 39, 79                                       # where the shaft widens, and the side piece's roof
    def top(x): return 4 if x < 8 else 4 + round(3 * ((x - 8) / 15) ** 2) if x < 24 else mid + 1 if x < 34 else low
    for x in range(38):
        for y in range(top(x), H):
            if x < 8: c = 'glass'                           # the left wall, ground to roof in one plane
            elif y < mid: c = 'floor' if 13 <= x < 17 and y % 2 else 'glass' if x < 20 else 'black'
            elif x < 27:                                    # the bowed front, with the sheen down its middle
                c = 'floor' if 14 <= x < 21 else 'glass'
            elif y >= low and x >= 31: c = 'glass'
            else: c = 'black'
            if y % 3 == 0: c = 'black' if c != 'black' else 'glass'         # floors: level right across
            elif x % 3 == 2 and c == 'floor' and y % 3 == 1: c = 'glass'
            t.put(x, y, c)
    # roofs: each a thin lit line, and the plant room set in from the edge
    for x in range(3, 21): t.put(x, 2, 'floor'); t.put(x, 3, 'glass')
    for x in range(5, 17): t.put(x, 0, 'edge'); t.put(x, 1, 'glass')
    for x in range(24): t.put(x, top(x), 'edge')
    t.row(10, 30, mid - 2, 'floor'); t.row(10, 30, mid - 1, 'glass')
    t.row(8, 33, mid, 'edge'); t.row(34, 37, low, 'edge')
    t.row(31, 33, low, 'floor')
    t.col(0, 5, H - 1, 'floor'); t.col(8, 5, H - 1, 'floor')                # the two corners of the left wall
    t.col(23, 8, mid - 3, 'glass'); t.col(37, low + 1, H - 1, 'glass')      # the far edges, just clear of the sky
    t.col(33, mid + 1, low - 1, 'glass'); t.col(31, low + 1, H - 1, 'floor')
    lit = ('warm', 'amber', 'amber', 'dim', 'sky')
    t.lights(lambda y: [x for x in (2, 4, 6)], range(10, H - 9, 3), 'black', 0.09, 0.35, lit)
    t.lights(lambda y: range(10, 22 if y < mid else 26, 2), [y for y in range(10, H - 9, 3) if abs(y - mid) > 4], 'black', 0.07, 0.35, lit)
    t.lights(lambda y: [x for x in (28, 30, 33, 35) if y > top(x) + 3], range(46, H - 9, 3), 'black', 0.10, 0.35, lit)
    for y in range(H - 7, H):
        for x in range(38): t.put(x, y, 'floor' if y == H - 7 or x % 6 == 0 else 'warm' if y in (H - 4, H - 3) else 'glass')
    t.save()

def foot(t):
    """the street's light coming up the bottom of a wall, the way the original's towers have it"""
    up = {'gran3': 'gran2', 'gran2': 'gran1', 'gran1': 'stone2', 'blue2': 'blue1', 'pane': 'blue2', 'blue1': 'stone2', 'stone2': 'stone1'}
    for y in range(t.h - 22, t.h - 7):
        for x in range(t.w):
            k = KEY[t.im.getpixel((x, y))]
            if k in up and (y > t.h - 14 or (x + y) % 2): t.put(x, y, up[k])

def smith():
    """white terracotta: a 21-storey block, the slim tower out of its right side, and the pyramid"""
    t = Tower(3, 29, 1914); H = t.h; block = 42; sl, sr = 14, 27; cx = 20; cap = 19
    for y in range(block, H):
        for x in range(0, 29): t.put(x, y, 'stone1' if x < 12 else 'stone2')
    for y in range(cap, H):
        for x in range(sl, sr + 1): t.put(x, y, 'stone1' if x < sl + 9 else 'stone2')
    t.col(sl - 1, block, H - 1, 'gran2')
    for y in range(5, cap):                                 # the pyramid, floodlit down its left side
        w = (y - 4) * 7 / (cap - 5)
        for x in range(math.ceil(cx - w), int(cx + 1 + w) + 1): t.put(x, y, 'stone1' if x <= cx else 'stone2')
        if y in (10, 14): t.put(cx, y, 'glow')
    t.col(cx, 1, 4, 'stone1'); t.put(cx, 0, 'glow'); t.put(cx, 3, 'white'); t.put(cx, 4, 'white')
    t.row(sl - 1, sr + 1, cap, 'white'); t.row(sl, sr, cap + 1, 'gran2')
    t.lights([16, 18, 20, 22, 24, 26], range(cap + 3, H - 6, 3), 'gran3', 0.25, 0.7, ('lilac', 'lilac', 'white', 'amber'))
    t.lights([2, 4, 6, 8, 10], range(block + 3, H - 6, 3), 'gran3', 0.25, 0.7, ('lilac', 'lilac', 'white', 'amber'))
    t.row(0, 12, block, 'white'); t.row(0, 12, block + 1, 'stone2')
    for y in (H - 5, 59): t.row(0, 28, y, 'stone2')
    for x in range(29): t.put(x, H - 3, 'glow' if x % 4 in (1, 2) else 'stone2'); t.put(x, H - 2, 'gran3' if x % 4 in (1, 2) else 'stone2')
    foot(t)
    t.save()

def rainier():
    """a pale box of thin ribs standing on a pedestal that curves in under it like a golf tee"""
    t = Tower(4, 31, 1977); H = t.h; ped = H - 22; face = 19
    for y in range(ped):
        for x in range(31):
            rib = x % 2 == 0
            t.put(x, y, ('stone1' if rib else 'gran3') if x < face else ('stone2' if rib else 'gran3'))
    t.lights(range(1, face, 2), range(7, ped - 2, 2), 'gran3', 0.13, 0.5)
    t.lights(range(face + 2, 30, 2), range(7, ped - 2, 2), 'gran3', 0.08, 0.4)
    for y in range(1, 5):
        for x in range(31): t.put(x, y, 'stone1' if x < face else 'stone2')
    t.row(0, 30, 0, 'stone1'); t.row(0, 30, ped - 1, 'gran2'); t.col(face, 0, ped - 1, 'gran2')
    for y in range(ped, H):
        u = (y - ped) / (H - 1 - ped); inset = 8.5 * (1 - (1 - u) ** 2.2)
        l, r = round(inset), round(30 - inset); m = round(l + (r - l) * 0.62)
        for x in range(l, r + 1): t.put(x, y, 'stone2' if x < m else 'gran2')
        t.put(l, y, 'stone1')
    foot(t)
    t.save()

def third():
    """1201 Third: solid shoulders, blue glass bowed out between them, an arch, then the lit pyramid"""
    t = Tower(5, 35, 1988); H = t.h; roof = 14; step = 46
    def ends(y): return (2, 32) if y < step else (0, 34)
    for y in range(roof, H):
        l, r = ends(y)
        for x in range(l, r + 1):
            c = 'gran1' if x < 12 else 'blue1' if x < 16 else 'blue2' if x < 23 else 'gran2'
            if 12 <= x < 23 and y % 2: c = 'blue2' if x < 16 else 'pane'
            t.put(x, y, c)
        t.put(l, y, 'stone1' if y % 2 else 'gran1'); t.put(r, y, 'gran3')
    for xs, off in (([3, 5, 8, 10], 'pane'), ([24, 26, 29, 31], 'gran3')):
        t.lights(xs, range(roof + 8, H - 9, 2), off, 0.16, 0.5)
    t.lights([13, 14, 17, 18, 20, 21], range(roof + 11, H - 9, 2), 'pane', 0.10, 0.5, ('sky', 'white', 'lilac'))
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
            t.put(x, y, ('sky' if y % 2 else 'glow') if x <= 17 else ('dim' if y % 2 else 'blue1'))
    t.col(17, 0, 3, 'white'); t.put(16, 3, 'sky'); t.put(18, 3, 'dim')
    for y in range(H - 7, H):
        for x in range(35): t.put(x, y, 'gran1' if y == H - 7 or x % 5 == 0 else 'glow' if y in (H - 5, H - 4) else 'gran3')
    foot(t)
    t.save()

def union():
    """Two Union Square: a dark flat flank, then a bowed silver face in fine level bands; curved crown"""
    t = Tower(6, 33, 1989); H = t.h
    def top(x): return 9 if x < 10 else 3 + round(2.2 * ((x - 20) / 12) ** 2) if x < 29 else 7 + (x - 29)
    for x in range(33):
        u = (x - 10) / 22
        for y in range(top(x), H):
            if x < 10: c = 'gran3' if y % 3 else 'gran2'
            elif y % 3 == 0: c = 'stone1' if u < 0.3 else 'stone1' if u < 0.65 else 'stone1' if u < 0.85 else 'gran2'
            else: c = 'blue2' if u < 0.65 else 'pane' if u < 0.88 else 'navy'
            t.put(x, y, c)
        t.put(x, top(x), 'stone1' if x > 9 else 'stone1')
    t.lights(range(2, 9, 2), range(14, H - 14, 3), 'gran3', 0.12, 0.5)
    t.lights(range(12, 31), range(13, H - 14, 3), 'blue2', 0.05, 0.22, ('sky', 'white', 'lilac', 'amber'))
    for y in range(6, 11):
        for x in range(11, 29): t.put(x, y, 'stone2' if x < 26 else 'gran2')
    t.col(10, 5, H - 1, 'sky'); t.col(0, 9, H - 1, 'gran2')
    t.col(20, 0, 3, 'stone1'); t.put(21, 0, 'amber'); t.put(22, 0, 'amber')       # the flag on its roof
    for y in range(H - 13, H):
        for x in range(33): t.put(x, y, ('stone1' if x >= 10 else 'stone2') if y % 3 == 0 else 'gran3')
    t.row(1, 31, H - 3, 'glow'); t.row(1, 31, H - 2, 'amber')
    foot(t)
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
            else: c = ('gran3', 'pane', 'gran3')[f]
            t.put(x, y, c)
        if l <= 7: t.put(7, y, 'gran1')
        if r >= 21: t.put(21, y, 'gran2')
        t.put(l, y, 'stone2'); t.put(r, y, 'gran3')
    for y in (1, 4, 9, 16, 24):
        l, r = ends(y)
        t.row(l, r, y, 'stone1')
    t.lights(lambda y: [x for x in range(9, 20) if x > ends(y)[0] and x < ends(y)[1]], range(7, H - 8, 3), 'pane', 0.07, 0.3, ('lilac', 'sky', 'white', 'amber'))
    t.lights(lambda y: [x for x in (1, 2, 4, 5) if x > ends(y)[0]], range(28, H - 8, 3), 'gran3', 0.12, 0.4, ('lilac', 'sky', 'amber'))
    t.lights(lambda y: [x for x in (23, 25, 26, 28) if x < ends(y)[1]], range(28, H - 8, 3), 'gran3', 0.12, 0.4, ('lilac', 'sky', 'amber'))
    t.put(15, 0, 'stone1')
    t.row(0, 30, H - 7, 'stone1')
    for y in range(H - 6, H):
        for x in range(31): t.put(x, y, 'gran1' if x % 6 in (0, 1) else 'glow' if y in (H - 4, H - 3) else 'gran3')
    foot(t)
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
