"""The Kingdome at night, after the owner's photograph: floodlights along the rim throw
light up the shell, strongest at the eaves and spent before the crown; dark ribs run
radially to the crown; below, lit columns stand in front of the dim ramps.
Writes landmark1.png (105x34, pivot 52,32, index 0 transparent).  Every colour is one the towers
already use."""
from pathlib import Path
import math
from PIL import Image
ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / 'assets/source/title/reference_city'
REVIEW = ROOT / 'assets/source/title/dark_landmarks'
# the towers' own blues (landmarks 3-7), so that it belongs to the same city
BLACK, DARK, SHADE = (4, 9, 35), (0, 14, 50), (4, 40, 84)
BROWN, ORANGE, TAN, CREAM = (33, 78, 128), (181, 90, 33), (74, 118, 150), (255, 237, 120)      # mid blue, lamp glow, lit blue, lamp
EDGE, WHITE = (107, 122, 132), (231, 247, 255)
pal = [(0, 0, 0), BLACK, DARK, SHADE, BROWN, ORANGE, TAN, CREAM, EDGE, WHITE]
W, H, CX, RX = 105, 34, 52, 51
px = {}
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
NRIB = 16
def shell(r, a): return CX + RX * r * math.cos(a), 1.2 + 15.6 * r ** 2.2 + 3.6 * r * math.sin(a)
hits = {}
for ai in range(-260, 2261):                        # the front of the shell, and a little over the crown
    a = ai * math.pi / 2000
    for ri in range(0, 301):
        r = ri / 300
        x, y = shell(r, a)
        k = (int(round(x)), int(round(y)))
        hits.setdefault(k, []).append((r, a))
ramp = [SHADE, BROWN, TAN]
for (x, y), h in hits.items():
    if not (0 <= x < W and 0 <= y < H): continue
    r = sum(q[0] for q in h) / len(h); a = sum(q[1] for q in h) / len(h)
    sector = a / math.pi * NRIB
    f = sector - math.floor(sector)                 # across one panel, rib to rib
    wide = RX * r * math.pi / NRIB * max(.25, abs(math.sin(a)))      # its width here, in pixels
    side = 1 - .28 * max(0, math.cos(a))            # the far right is darker, as photographed
    lit = (.72 + 2.0 * r ** 1.9) * side * (1 - .3 * f)
    lit += (BAYER[y % 4][x % 4] - 7.5) / 16 * .34
    c = ramp[max(0, min(2, int(lit)))]
    px[x, y] = c
for k in range(1, NRIB):                            # the ribs, every one of them to the crown
    for q in range(40, 401):
        x, y = shell(q / 400, math.pi * k / NRIB); x, y = int(round(x)), int(round(y))
        if (x, y) in px: px[x, y] = BROWN if px[x, y] == TAN else DARK
for (x, y), c in list(px.items()):                  # the sky's edge of the roof catches a little light
    if (x, y - 1) not in px and y < 15: px[x, y] = BROWN
rim = {}
for x in range(1, W - 1):
    u = (x - CX) / RX
    rim[x] = int(round(16.8 + 3.6 * math.sqrt(max(0, 1 - u * u)))) if abs(u) <= 1 else 17
for x, y in rim.items():
    for yy in range(y + 1, 33): px[x, yy] = DARK if yy < 31 else BLACK
    px[x, y + 1] = BLACK
for yy, c in ((24, SHADE), (28, SHADE)):            # the ramps round it, sagging like the rim
    for x in range(4, W - 4): px[x, yy + (rim[x] - 17) // 2] = c
for k in range(NRIB + 1):                           # a lamp at the foot of every rib, and its column
    x = int(round(CX + (RX - 1) * math.cos(math.pi * k / NRIB)))
    if not 2 <= x < W - 2 or k in (1, NRIB - 1): continue
    y = rim[x]
    px[x, y] = CREAM; px[x, y - 1] = CREAM
    for q in (-1, 1): px[x + q, y] = ORANGE          # its glow on the eave
    for yy in range(y + 2, 31): px[x, yy] = TAN if yy < y + 4 else BROWN if yy < y + 8 else SHADE
for x in range(9, W - 6, 13): px[x, 29 if x % 2 else 26] = WHITE if x % 3 == 0 else CREAM      # street lamps and doorways
px[CX, 0] = WHITE; px[CX - 1, 1] = px[CX + 1, 1] = EDGE          # the lamp on the crown
im = Image.new('P', (W, H), 0)
im.putpalette([v for c in pal for v in c] + [0] * (768 - 3 * len(pal)))
for (x, y), c in px.items(): im.putpixel((x, y), pal.index(c))
im.save(ART / 'landmark1.png', transparency=0); im.save(REVIEW / 'kingdome.png', transparency=0)
