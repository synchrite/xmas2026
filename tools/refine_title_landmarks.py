"""Author registered, indexed skyline sprites at their actual DOS pixel size."""
from pathlib import Path
import math
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / 'assets/source/title/reference_city'
REVIEW = ROOT / 'assets/source/title/dark_landmarks'
palette = [(0, 0, 0)]
for k in range(2, 9):
    im = Image.open(ART / f'landmark{k}.png')
    pl = im.getpalette()
    for i in sorted(set(im.get_flattened_data()) - {0}):
        rgb = tuple(pl[i*3:i*3+3])
        if rgb not in palette:
            palette.append(rgb)
for rgb in [(130, 36, 30), (255, 70, 48)]:
    if rgb not in palette:
        palette.append(rgb)

def c(rgb):
    return palette.index(rgb)

dark = c((16, 21, 26))
shade = c((53, 61, 68))
edge = c((107, 122, 132))
cool = c((165, 206, 231))
warm = c((255, 237, 120))

def save(im, k, name):
    im.putpalette([v for rgb in palette for v in rgb] + [0]*(768-3*len(palette)))
    im.save(ART / f'landmark{k}.png', transparency=0)
    im.save(REVIEW / f'{name}.png', transparency=0)

# Needle: slender mast, shallow lens-shaped top house, narrow high waist,
# and three separate supporting legs. No broad solid conical roof or ladder bars.
im = Image.new('P', (41, 110)); d = ImageDraw.Draw(im)
d.line([(20, 3), (20, 13)], fill=edge)
d.polygon([(20, 11), (25, 12), (31, 14), (35, 17), (5, 17), (9, 14), (15, 12)], fill=shade)
d.line([(9, 15), (15, 13), (23, 13), (30, 15)], fill=edge)
d.polygon([(5, 18), (35, 18), (32, 22), (27, 25), (13, 25), (8, 22)], fill=dark)
d.line([(5, 17), (35, 17)], fill=edge)
for x in range(9, 33, 3):
    d.line([(x, 19), (x, 21)], fill=warm if (x//3)%3 else cool)
d.line([(10, 23), (30, 23)], fill=shade)
d.line([(14, 26), (17, 48), (18, 62), (14, 87), (8, 109)], fill=edge, width=1)
d.line([(26, 26), (23, 48), (22, 62), (26, 87), (32, 109)], fill=shade, width=2)
d.line([(27, 29), (24, 48), (23, 61), (27, 87), (33, 109)], fill=edge)
d.line([(20, 26), (20, 109)], fill=shade)
for y in range(33, 99, 13):
    d.point((20, y), fill=cool)
d.line([(13, 94), (27, 94)], fill=shade)
d.line([(7, 109), (12, 109)], fill=edge)
d.line([(29, 109), (34, 109)], fill=edge)
# Compact pixel halo, bright red core, no blur/transparency dependency.
d.line([(18, 2), (22, 2)], fill=c((130, 36, 30)))
d.line([(20, 0), (20, 4)], fill=c((130, 36, 30)))
d.line([(19, 2), (21, 2)], fill=c((255, 70, 48)))
d.point((20, 1), fill=c((255, 70, 48)))
save(im, 0, 'space_needle')

# Kingdome: projected radial shell sectors; every seam reaches the crown.
im = Image.new('P', (105, 34)); d = ImageDraw.Draw(im)
def roof(r, angle):
    return (round(52+48*r*math.cos(angle)), round(2+14*r*r+4*r*math.sin(angle)))
for j in sorted(range(32), key=lambda j: math.sin((j+.5)*math.tau/32)):
    a, b = j*math.tau/32, (j+1)*math.tau/32
    for step in range(12):
        r0, r1 = step/12, (step+1)/12
        color = shade if j%4 else c((58, 64, 68))
        d.polygon([roof(r0,a), roof(r1,a), roof(r1,b), roof(r0,b)], fill=color)
for j in sorted(range(24), key=lambda j: math.sin(j*math.tau/24)):
    a = j*math.tau/24
    d.line([roof(step/24,a) for step in range(25)], fill=edge if math.sin(a)>0 else shade)
d.ellipse((50, 1, 54, 3), fill=edge)
for y in [22, 26, 30]:
    d.line([(7, y-2), (22, y), (52, y+1), (82, y), (97, y-2)], fill=shade)
    for x in range(14,96,10):
        d.line([(x,y), (x,y+3)], fill=dark)
for x in [20,34,48,62,76,90]:
    d.point((x,25), fill=c((181,90,33)))
d.line([(1,32), (103,32)], fill=dark)
# superseded by tools/title_kingdome.py, the floodlit roof: not saved over it
assert len(palette)-1 <= 26
print('Registered sprites authored; palette budget:', len(palette)-1, '/26')
