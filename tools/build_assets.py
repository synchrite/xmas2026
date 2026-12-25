"""XMAS 2026 asset converter.

Turns the approved source artwork in assets/source into DOS-ready indexed
runtime assets: one shared 256-colour palette, LZ-compressed (raw deflate)
images, sprite frames and hotspot rectangles, packed into assets/build/XMAS.DAT.

Source art is never modified.  Preview PNGs of every converted asset are written
to assets/build/preview for review.

Palette layout (must match src/pal.h):
    0         transparent / black
    1..15     UI colours (fixed)
    16..47    fire ramp (procedural flames)
    48..63    ember ramp (log embers, DAC-cycled)
    64..87    tree bulbs: 4 chase groups x 6 hues
    88..95    spare light slots (ornament glints)
    96..111   TV screen (rewritten per channel)
    112..255  shared scene colours (144), with per-index lighting weights
"""
import os, re, sys, struct, zlib, math, lzma
import numpy as np
import cv2
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'assets', 'source')
OUT = os.path.join(ROOT, 'assets', 'build')
PREV = os.path.join(OUT, 'preview')
os.makedirs(PREV, exist_ok=True)

SCREEN_W, SCREEN_H = 800, 600
# cartridge palette (must match gpal in src/games.c), TV palette slots 96..111
NES_PAL = [(0, 0, 0), (18, 22, 70), (92, 148, 252), (252, 252, 252), (176, 180, 196), (220, 40, 20), (130, 20, 10),
           (20, 170, 40), (0, 84, 24), (140, 82, 30), (252, 190, 150), (248, 216, 20), (248, 124, 30), (30, 90, 240),
           (90, 210, 252), (150, 70, 210)]
GEN0, NGEN = 112, 144
TREE_KEEP = (548, 18, 256, 406)   # the tree: its bulbs are meant to be pink

FIRE0, EMBER0, BULB0, TV0 = 16, 48, 64, 96

def src(name):
    return Image.open(os.path.join(SRC, name))

def rgb(name):
    return np.asarray(src(name).convert('RGB')).astype(np.float32)

def clean_knob_ticks(arr):
    """The painted deck's dial ticks are drawn long: the one at nine o'clock runs into
    the label beside it, and the six o'clock tick of one knob meets the twelve o'clock
    tick of the next, so the three small knobs look threaded on a rod.  Take the old
    ticks out - they are thin dark lines, so a median of the panel around each one is
    what should have been there - and lay down a proper scale instead: eleven ticks over
    the 270 degrees a real potentiometer turns through, which leaves the bottom clear."""
    import math
    for nm, (cx, cy, r) in KNOBS.items():
        if nm == 'volume': continue                 # the big one stands clear of everything
        R = int(r * 1.34)
        x0, y0, x1, y1 = cx - R, cy - R, cx + R + 1, cy + R + 1
        patch = arr[y0:y1, x0:x1]
        med = patch
        for _ in range(3):                          # three passes: the ticks are wide near the rim
            med = np.asarray(Image.fromarray(np.clip(med, 0, 255).astype(np.uint8))
                             .filter(ImageFilter.MedianFilter(9))).astype(np.float32)
        yy, xx = np.mgrid[y0:y1, x0:x1]
        d2 = (xx - cx) ** 2 + (yy - cy) ** 2
        ring = (d2 >= (r * 1.02) ** 2) & (d2 <= R * R)      # only outside the knob itself
        patch[ring] = med[ring]
        for i in range(11):                         # the scale, longer ticks at its ends and centre
            a_ = math.radians(-135.0 + 270.0 * i / 10 - 90.0)
            ca, sa = math.cos(a_), math.sin(a_)
            long_ = i in (0, 5, 10)
            for k in range(int(r * (1.04 if long_ else 1.10)), int(r * 1.21) + 1):
                for ox in (0, 1):
                    X, Y = int(cx + ca * k + 0.5) + ox, int(cy + sa * k + 0.5)
                    arr[Y, X] = arr[Y, X] * 0.40 + 16.0

# ---------------------------------------------------------------- room ----
ROOM_LIT = 'Nine festive cassette cases.png'          # fire-lit, rack, deck, cat
ROOM_EMPTY = 'Snowy window, clear navy night.png'     # empty firebox, clear window
SCALE = SCREEN_W / 1448.0
# The cat's frames are all drawn on one canvas with one ground line, so the room's own scale
# is the right scale for them: she stands 82 pixels tall, worked out from the sleeping cat on
# the rug.  But the artist drew the moving poses a size small -- the walking cat about an
# eighth shorter than the one standing, and the head-on walk a quarter -- so those sets get a
# correction on top of SCALE and she is one animal whatever she is doing.
CAT_SET_K = {'cw': 1.15, 'cf': 1.25, 'cb': 1.25}

def feather_mask(shape, box, feather):
    m = Image.new('L', (shape[1], shape[0]), 0)
    ImageDraw.Draw(m).rectangle(box, fill=255)
    if feather:
        m = m.filter(ImageFilter.GaussianBlur(feather))
    return np.asarray(m).astype(np.float32)[..., None] / 255.0

def blur_norm(img, w, radius):
    """Normalised (masked) gaussian blur of an HxWx3 float image."""
    h_, w_ = w.shape
    out = np.zeros_like(img)
    wb = np.asarray(Image.fromarray((w * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(radius))).astype(np.float32) / 255 + 1e-4
    for c in range(3):
        ch = np.clip(img[..., c] * w / 2, 0, 255).astype(np.uint8)   # /2 keeps headroom in 8 bits
        b = np.asarray(Image.fromarray(ch).filter(ImageFilter.GaussianBlur(radius))).astype(np.float32) * 2 / 255
        out[..., c] = b / wb * 255
    return out

RACK_SRC_BOX = (6, 656, 176, 892)
DECKTV_SRC_BOX = (96, 424, 348, 512)

def build_room():
    """Empty room (no cat, rack or stereo) relit to match the fire-lit render."""
    lit = rgb(ROOM_LIT)
    empty = rgb(ROOM_EMPTY)
    h_, w_ = empty.shape[:2]
    # lighting ratio field estimated where both renders show the same things
    w = np.ones((h_, w_), np.float32)
    cm = Image.new('L', (w_, h_), 0)
    dr = ImageDraw.Draw(cm)
    dr.polygon(CAT_POLY, fill=255)
    for b in (RACK_SRC_BOX, DECKTV_SRC_BOX, (642, 528, 928, 742), (104, 58, 410, 378), (170, 530, 410, 752)):
        dr.rectangle(b, fill=255)
    cmask = np.asarray(cm.filter(ImageFilter.MaxFilter(15))) > 0
    w[cmask] = 0
    rad = 28
    lb = blur_norm(lit, w, rad)
    eb = blur_norm(empty, w, rad)
    ratio = np.clip((lb + 4) / (eb + 4), 0.4, 3.5)
    relit = np.clip(empty * ratio, 0, 255)
    # The fire-lit render is the base: it is much cleaner than the relit empty room.
    # The relit empty room is used only under the cat (seen when she gets up).
    out = lit.copy()
    cm2 = Image.new('L', (w_, h_), 0)
    ImageDraw.Draw(cm2).polygon(CAT_POLY, fill=255)
    cmask = np.asarray(cm2.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(3))).astype(np.float32)[..., None] / 255
    out = out * (1 - cmask) + relit * cmask
    # Approved cat-free carpet replaces the full painted fur/shadow halo.
    # This source patch includes clean surrounding carpet, not a blurred cat.
    clean_floor = Image.open(os.path.join(SRC, 'room', 'cat_floor_clean.png')).convert('RGB')
    assert clean_floor.size == (340, 205)
    out[780:985, 550:890] = np.asarray(clean_floor, np.float32)
    # window keeps the clear cool night sky (snow is coded)
    m = feather_mask(lit.shape, (104, 58, 410, 378), 2)
    out = out * (1 - m) + empty * m
    # firebox: empty interior with a little warm cast so it reads as lit by the coded flames
    m = feather_mask(lit.shape, (642, 528, 928, 742), 3)
    out = out * (1 - m) + np.clip(empty * np.array([1.25, 1.0, 0.85], np.float32), 0, 255) * m
    full = Image.fromarray(np.clip(out, 0, 255).astype(np.uint8))
    full.save(os.path.join(PREV, 'room_nocat_full.png'))
    global ROOM_LIT_ARR
    ROOM_LIT_ARR = lit
    return full.resize((SCREEN_W, SCREEN_H), Image.LANCZOS)

def _old_build_room():
    lit = rgb(ROOM_LIT)
    empty = rgb(ROOM_EMPTY)
    # firebox interior (src coords) - empty and dark, flames are procedural
    fire_box = (642, 528, 928, 742)
    # window glass (src coords) - clear night sky, snow is procedural
    win_box = (104, 58, 410, 378)
    out = lit.copy()
    for box, f in ((fire_box, 3), (win_box, 2)):
        m = feather_mask(lit.shape, box, f)
        patch = empty
        if box is fire_box:
            # keep a little of the warm cast so the box reads as lit by flames
            patch = empty * np.array([1.25, 1.0, 0.85], np.float32)
        out = out * (1 - m) + np.clip(patch, 0, 255) * m
    img = Image.fromarray(np.clip(out, 0, 255).astype(np.uint8))
    return img.resize((SCREEN_W, SCREEN_H), Image.LANCZOS)

def s(v):
    return int(round(v * SCALE))

def sbox(b):
    return (s(b[0]), s(b[1]), s(b[2]) - s(b[0]), s(b[3]) - s(b[1]))

# hotspots in room space, defined in source pixels then scaled
ROOM_HOT = {
    'tv':       (165, 525, 410, 755),
    'tvscreen': (178, 538, 398, 742),
    'deck':     (100, 428, 342, 508),
    'rack':     (8, 660, 172, 888),
    'fire':     (650, 540, 920, 735),
    'window':   (104, 58, 410, 378),
    'cat':      (588, 832, 832, 938),
    'nes':      (218, 842, 404, 944),
    'pad':      (302, 946, 424, 1010),
    'stock_l':  (572, 322, 670, 506),
    'stock_r':  (890, 336, 984, 512),
    'frame':    (684, 86, 904, 218),
    'bow_l':    (564, 26, 682, 172),
    'bow_r':    (910, 26, 1027, 177),
    'card0':    (583, 192, 657, 258),
    'card1':    (627, 236, 703, 318),
    'card2':    (700, 262, 780, 346),
    'card3':    (803, 266, 868, 332),
    'card4':    (873, 243, 947, 327),
    'card5':    (928, 195, 1010, 278),
    'jar':      (810, 322, 868, 388),
    'bowl':     (350, 442, 447, 502),
    'tools':    (526, 518, 627, 752),
    'gift0':    (938, 728, 1062, 868),
    'gift1':    (1093, 798, 1230, 908),
    'gift2':    (1270, 778, 1402, 908),
    'gift3':    (1316, 728, 1448, 862),
    'santa':    (1030, 608, 1180, 872),
    'snowman':  (1180, 655, 1292, 885),
    'tree':     (1000, 40, 1448, 760),
    'star1':    (1238, 120, 1300, 188),
    'orn_red':  (1168, 430, 1212, 478),
    'orn_appl': (1132, 495, 1172, 540),
    'orn_slvr': (1075, 500, 1118, 545),
    'orn_plad': (1338, 352, 1386, 400),
    'orn_fu':   (1235, 392, 1328, 440),
    'orn_lamp': (1245, 438, 1300, 538),
}


# cat outline (src coords on the lit room render), eyes and front paws
CAT_POLY = [(594, 905), (597, 875), (615, 852), (645, 837), (685, 832), (720, 837), (737, 850), (742, 846),
            (760, 866), (805, 872), (829, 866), (818, 890), (811, 915), (796, 933), (770, 939), (735, 933),
            (695, 941), (645, 944), (610, 939), (596, 922)]
CAT_EYES = [(752, 895), (781, 902)]
CAT_PAW = (770, 926)
# extra tree ornaments that animate (src coords)
ROOM_HOT_EXTRA = {
    'orn_star_a': (1108, 385, 1151, 440),
    'orn_star_b': (1307, 516, 1357, 570),
    'orn_bell':   (1151, 575, 1186, 612),
    'orn_icicle': (1238, 489, 1263, 570),
    'orn_house':  (1245, 271, 1285, 330),
    'orn_appl2':  (1158, 203, 1198, 244),
    'orn_red2':   (1327, 603, 1361, 643),
}
ORNAMENTS = ['orn_red', 'orn_appl', 'orn_slvr', 'orn_plad', 'orn_lamp', 'orn_fu', 'star1'] + list(ROOM_HOT_EXTRA)
WALL_ITEMS = ['card0', 'card1', 'card2', 'card3', 'card4', 'card5', 'frame']

# ---------------------------------------------------------------- deck ----
DECK_OFF = 'Dandy radio with power off.png'
DECK_ON = 'Dandy radio with warm cassette backlight.png'
DECK_DARK = 'Dandy cassette radio with lights off.png'
DECK_OPEN = 'Dandy Radio deck with open cassette door.png'
DECK_CROP = (26, 238, 1424, 842)           # src coords of whole unit
DECK_W = 774
DSCALE = DECK_W / (DECK_CROP[2] - DECK_CROP[0])
DECK_H = int(round((DECK_CROP[3] - DECK_CROP[1]) * DSCALE))
DECK_X, DECK_Y = (SCREEN_W - DECK_W) // 2, 26      # at the top: the two sides of the cassette lie below it

def dpt(x, y):
    return (DECK_X + int(round((x - DECK_CROP[0]) * DSCALE)),
            DECK_Y + int(round((y - DECK_CROP[1]) * DSCALE)))

def dbox(b):
    x0, y0 = dpt(b[0], b[1]); x1, y1 = dpt(b[2], b[3])
    return (x0, y0, x1 - x0, y1 - y0)

DECK_PARTS = {               # src coords on the deck renders
    'counter':  (138, 378, 252, 428),
    'lamp':     (168, 543, 212, 588),
    'lever':    (168, 596, 214, 716),
    'door':     (296, 326, 722, 612),
    'dooropen': (274, 326, 740, 634),
    'reelwin':  (356, 428, 664, 504),
    'meters':   (776, 328, 1318, 458),
    'vu_l':     (780, 333, 1036, 452),
    'vu_r':     (1058, 333, 1314, 452),
}
KEYS = ['eject', 'stop', 'rew', 'play', 'ffwd', 'pause']
KEY_X = [(290, 362), (364, 436), (438, 510), (512, 584), (586, 658), (660, 733)]
KEY_Y = (690, 754)
KNOBS = {'bass': (935, 520, 40), 'treble': (935, 618, 40), 'balance': (935, 716, 40),
         'volume': (1177, 646, 104)}
REELS = [(428, 467), (593, 467)]
REEL_R = 37
DIGITS_X = [(150, 182), (184, 214), (216, 246)]
# enlarged cassette window cut into the closed door (src coords on the deck render)
DOOR_WIN = (338, 374, 680, 530)
CASS_SRC = 'Dandy 1970s Silver Walnut Cassette Deck.png'
CASS_CROP = (172, 428, 654, 672)                 # cassette face in that render
CASS_HUBS = [(133, 122), (346, 122)]             # hub centres, local to CASS_CROP
CASS_HUB_R = 46
CASS_CLEAN = [(28, 24, 454, 74), (386, 140, 452, 170)]   # printed text to blank out
CASS_LABEL = (30, 24, 452, 100)                  # writable label area (local)
DIGITS_Y = (384, 422)

# ---------------------------------------------------------------- rack ----
RACK_SRC = 'Retro Christmas cassette rack with pixel Santas.png'
RACK_CROP = (186, 0, 1262, 1086)
RACK_H = 500
RSCALE = RACK_H / (RACK_CROP[3] - RACK_CROP[1])
RACK_W = int(round((RACK_CROP[2] - RACK_CROP[0]) * RSCALE))
RACK_X, RACK_Y = (SCREEN_W - RACK_W) // 2, (SCREEN_H - RACK_H) // 2
SPINE_Y = [(62, 158), (176, 274), (291, 390), (406, 507), (522, 620),
           (636, 718), (732, 815), (832, 918), (932, 1018)]
SPINE_X = (232, 1214)

def rbox(b):
    return (RACK_X + int(round((b[0] - RACK_CROP[0]) * RSCALE)),
            RACK_Y + int(round((b[1] - RACK_CROP[1]) * RSCALE)),
            int(round((b[2] - b[0]) * RSCALE)), int(round((b[3] - b[1]) * RSCALE)))

# ------------------------------------------------------------ helpers -----
class Asset:
    def __init__(self, name, img, x=0, y=0, alpha=None, px=0, py=0, kind=0):
        self.name, self.img, self.x, self.y = name, img, x, y
        self.alpha, self.px, self.py, self.kind = alpha, px, py, kind
        self.idx = None

def crop_scale(arr, box, scale):
    im = Image.fromarray(arr.astype(np.uint8)).crop(box)
    w = max(1, int(round((box[2] - box[0]) * scale)))
    h = max(1, int(round((box[3] - box[1]) * scale)))
    return im.resize((w, h), Image.LANCZOS)

def ui_palette():
    return [(0, 0, 0), (0, 0, 0), (40, 40, 40), (96, 96, 96), (170, 170, 170),
            (255, 255, 255), (255, 40, 30), (255, 176, 40), (150, 90, 20),
            (60, 200, 80), (20, 20, 20), (240, 244, 255), (176, 188, 220),
            (255, 230, 120), (60, 90, 220), (90, 220, 230)]

def fire_palette():
    pts = [(0, (0, 0, 0)), (6, (90, 8, 2)), (12, (190, 30, 4)), (18, (240, 100, 10)),
           (24, (255, 180, 40)), (29, (255, 236, 140)), (31, (255, 255, 230))]
    out = []
    for i in range(32):
        for (a, ca), (b, cb) in zip(pts, pts[1:]):
            if a <= i <= b:
                t = (i - a) / max(1, b - a)
                out.append(tuple(int(ca[k] + (cb[k] - ca[k]) * t) for k in range(3)))
                break
    return out

def ember_palette():
    return [(int(70 + 185 * t), int(10 + 110 * t * t), int(2 + 30 * t ** 3))
            for t in (i / 15 for i in range(16))]

BULB_HUES = [(255, 50, 40), (60, 230, 70), (60, 110, 255), (255, 200, 40),
             (255, 70, 200), (255, 140, 30)]

def bulb_palette():
    return [BULB_HUES[c] for g in range(4) for c in range(6)] + [(255, 255, 220)] * 8

def tv_palette():
    return [(int(10 + 16 * i), int(14 + 15 * i), int(40 + 14 * i)) for i in range(16)]

def kmeans(samples, k, iters=14, seed=1):
    rng = np.random.default_rng(seed)
    # kmeans++-lite init: spread over luminance-sorted samples
    order = np.argsort(samples @ np.array([0.3, 0.59, 0.11], np.float32))
    cent = samples[order[np.linspace(0, len(order) - 1, k).astype(int)]].copy()
    for _ in range(iters):
        d = ((samples[:, None, :] - cent[None, :, :]) ** 2).sum(2)
        lab = d.argmin(1)
        for j in range(k):
            sel = samples[lab == j]
            cent[j] = sel.mean(0) if len(sel) else samples[rng.integers(len(samples))]
    return cent

# A speck is a pixel the dither sent somewhere absurd.  Floyd-Steinberg carries its
# error forward, and over a wide flat area of a colour the palette does not hold -- the
# carpet -- that error piles up until some far-off saturated entry wins on one channel.
# One magenta pixel in fifty of mauve carpet is what that looks like, and it reads as
# damage rather than as dither.  Ordinary dithering alternates between entries that
# bracket the wanted colour, so the colour it picks is about as far off as the nearest
# entry in the palette; a speck is many times worse than the nearest.  That ratio is the
# test, and it needs no threshold on the image itself.
# The painted source art carries its own speckle: lone violet and hot-pink pixels
# scattered over the carpet, the wallpaper and the panelling, left there by whatever
# drew it.  Those are not dither -- they are in the artwork before we touch it, so
# despeckle() below cannot see them, and quantizing reproduces them faithfully.  On
# screen they read as damage, and the eye finds them at once because nothing else in
# the room is that colour.  The test is hue, not brightness: a pixel that reads magenta
# where its surroundings do not.  Replacing it with the 3x3 median leaves anything
# genuinely pink that is more than a pixel wide -- a tree bulb, a glint -- untouched,
# because there the median is pink as well.  Three passes clear two-pixel clumps too.
def magenta_mask(arr):
    r, g, b = arr[..., 0], arr[..., 1], arr[..., 2]
    return (g < r * 0.74) & (g < b * 0.93) & (b > 80) & ((r + b) > 180)

DEMAG = [0]

def demagenta(arr, keep=None, passes=3):
    """Take the source art's stray magenta specks out.  Takes an ndarray (cleaned in
    place) or a PIL image (a cleaned copy comes back).  keep: a rect (x, y, w, h)
    left alone, for the tree, where pink is meant to be there."""
    if isinstance(arr, Image.Image):
        a_ = np.asarray(arr.convert('RGB')).astype(np.float32)
        demagenta(a_, keep, passes)
        return Image.fromarray(np.clip(a_, 0, 255).astype(np.uint8))
    for _ in range(passes):
        im = Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8))
        m5 = np.asarray(im.filter(ImageFilter.MedianFilter(5))).astype(np.float32)
        m3 = np.asarray(im.filter(ImageFilter.MedianFilter(3))).astype(np.float32)
        bad = magenta_mask(arr) & ~magenta_mask(m5)
        if keep:
            kx, ky, kw, kh = keep
            bad[ky:ky + kh, kx:kx + kw] = False
        n = int(bad.sum())
        if not n:
            break
        arr[bad] = m3[bad]
        DEMAG[0] += n
    return arr

SPECK_FAR, SPECK_RATIO = 30.0, 1.7      # how wrong, and how much worse than the best available
SPECKS = [0]

def despeckle(idx, near, src, cols):
    c = np.asarray(cols, np.float32)
    w = np.array([0.9, 1.1, 0.7], np.float32)       # the eye's weighting, as pal_nearest has it
    d_got = np.sqrt((((c[idx] - src) * w) ** 2).sum(2))
    d_best = np.sqrt((((c[near] - src) * w) ** 2).sum(2))
    bad = (d_got > SPECK_FAR) & (d_got > d_best * SPECK_RATIO)
    idx[bad] = near[bad]
    return int(bad.sum())

PAL_BLACK_IDX = 1
HOLES = [0]
def quantize(img, pal_img, alpha=None, dither=True):
    """Map RGB image to general palette indices 112..255 (0 where transparent)."""
    dmode = Image.Dither.FLOYDSTEINBERG if dither else Image.Dither.NONE
    rgb = img.convert('RGB')
    if isinstance(pal_img, tuple):          # (colours, first index): one group of the scene palette
        cols, off = pal_img
        pi = Image.new('P', (1, 1))
        pi.putpalette([v for c in cols for v in c] + list(cols[0]) * (256 - len(cols)))
        idx = np.asarray(rgb.quantize(palette=pi, dither=dmode)).astype(np.int32)
        idx[idx >= len(cols)] = 0
        if dither:
            near = np.asarray(rgb.quantize(palette=pi, dither=Image.Dither.NONE)).astype(np.int32)
            near[near >= len(cols)] = 0
            SPECKS[0] += despeckle(idx, near, np.asarray(rgb, np.float32), cols)
        idx += GEN0 + off
    else:                                   # the whole scene palette: close-ups and sprites
        idx = np.asarray(rgb.quantize(palette=pal_img, dither=dmode)).astype(np.int32)
        if dither:
            cols = np.asarray(pal_img.getpalette()[:768], np.float32).reshape(256, 3)
            near = np.asarray(rgb.quantize(palette=pal_img, dither=Image.Dither.NONE)).astype(np.int32)
            SPECKS[0] += despeckle(idx, near, np.asarray(rgb, np.float32), cols)
        # The palette image is padded out to 256 entries with black, and the darkest pixels picked
        # the padding: GEN0 on top of that ran past 255 and came round to 0, which is the
        # see-through index.  That is what ate holes in the black lettering on the deck.
        padding = idx >= 256 - GEN0
        idx += GEN0
        idx[padding] = PAL_BLACK_IDX
        HOLES[0] += int(padding.sum())
    if alpha is not None:
        idx[alpha < 128] = 0
    return idx.astype(np.uint8)

def components(mask):
    """4-connected components of a boolean mask -> list of (ys, xs)."""
    h, w = mask.shape
    lab = np.zeros((h, w), np.int32)
    comps = []
    cur = 0
    for y0, x0 in zip(*np.nonzero(mask)):
        if lab[y0, x0]:
            continue
        cur += 1
        stack = [(y0, x0)]; lab[y0, x0] = cur; pts = []
        while stack:
            y, x = stack.pop(); pts.append((y, x))
            for ny, nx in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1)):
                if 0 <= ny < h and 0 <= nx < w and mask[ny, nx] and not lab[ny, nx]:
                    lab[ny, nx] = cur; stack.append((ny, nx))
        ys, xs = zip(*pts)
        comps.append((np.array(ys), np.array(xs)))
    return comps

def alpha_split(im, thresh=40):
    """Split an RGBA sheet into objects by alpha and brightness."""
    a = np.asarray(im.convert('RGBA')).astype(np.int32)
    lum = a[..., :3].max(2)
    m = (a[..., 3] > 128) & (lum > thresh)
    small = Image.fromarray((m * 255).astype(np.uint8)).resize((a.shape[1] // 8, a.shape[0] // 8))
    sm = np.asarray(small) > 60
    boxes = []
    for ys, xs in components(sm):
        if len(ys) < 6:
            continue
        boxes.append((xs.min() * 8, ys.min() * 8, (xs.max() + 1) * 8, (ys.max() + 1) * 8))
    return sorted(boxes)

# -------------------------------------------------------------- build -----
def inpaint(region, mask, iters=300):
    """Diffusion fill of mask==True pixels from their surroundings."""
    out = region.copy()
    m = mask.copy()
    known = ~m
    if known.any():
        out[m] = region[known].mean(0)
    for _ in range(iters):
        avg = (np.roll(out, 1, 0) + np.roll(out, -1, 0) + np.roll(out, 1, 1) + np.roll(out, -1, 1)) / 4
        out[m] = avg[m]
    return out

PAL_WHITE_IDX = 5

# ---------------------------------------------------------------- room window
# Opening (both casement sashes) in screen pixels, and the edges of the painted
# curtains where they overlap it (the window's runtime drawing never covers them).
WIN_OPEN = (88, 30, 229, 213)
WIN_SASH_SPLIT = 157
CURTAIN_L = [(99, 20), (93, 40), (88, 60), (84, 70), (60, 120)]       # curtain is left of this line
CURTAIN_R = [(204, 20), (208, 30), (210, 40), (212, 50), (215, 60), (218, 70),
             (222, 80), (225, 90), (228, 100), (232, 110), (240, 130)]  # curtain is right of this line
SNOWMAN_AT = (177, 204)            # screen x centre, y of the snow line under him

def _edge_x(pts, y):
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        if y0 <= y <= y1:
            return x0 + (x1 - x0) * (y - y0) / max(1, y1 - y0)
    return pts[0][0] if y < pts[0][1] else pts[-1][0]

def draw_snowman(ss=6, scale=1.35):
    """An original little snowman in moonlight, drawn at ss x and reduced."""
    W, H = 22, 32
    im = Image.new('RGBA', (W * ss, H * ss), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    def ball(cx, cy, r):
        # moonlit from the upper left: bright rim, blue shadow on the lower right
        for k in range(int(r * ss), 0, -1):
            t = k / (r * ss)
            ox, oy = -(1 - t) * r * ss * 0.35, -(1 - t) * r * ss * 0.35
            c = (int(120 + 110 * (1 - t) ** 0.7), int(140 + 100 * (1 - t) ** 0.7), int(200 + 55 * (1 - t) ** 0.5), 255)
            d.ellipse([cx * ss + ox - k, cy * ss + oy - k, cx * ss + ox + k, cy * ss + oy + k], fill=c)
    d.ellipse([2 * ss, 28.5 * ss, 20 * ss, 31.5 * ss], fill=(40, 60, 120, 150))       # shadow on the snow
    d.line([(4 * ss, 14 * ss), (0.5 * ss, 10 * ss)], fill=(70, 45, 35, 255), width=ss)  # stick arms
    d.line([(1.5 * ss, 11.2 * ss), (0.5 * ss, 12.5 * ss)], fill=(70, 45, 35, 255), width=ss // 2 + 1)
    d.line([(18 * ss, 14 * ss), (21.5 * ss, 9.5 * ss)], fill=(70, 45, 35, 255), width=ss)
    ball(11, 24, 6.2); ball(11, 15, 4.6); ball(11, 8, 3.4)
    for by in (13.2, 15.6, 18.0):                                                       # coal buttons
        d.ellipse([10.3 * ss, by * ss, 11.7 * ss, (by + 1.3) * ss], fill=(20, 20, 30, 255))
    d.ellipse([9.0 * ss, 6.9 * ss, 10.2 * ss, 8.1 * ss], fill=(20, 20, 30, 255))        # eyes
    d.ellipse([11.8 * ss, 6.9 * ss, 13.0 * ss, 8.1 * ss], fill=(20, 20, 30, 255))
    d.polygon([(11.2 * ss, 8.6 * ss), (15.5 * ss, 9.4 * ss), (11.2 * ss, 9.8 * ss)], fill=(210, 110, 45, 255))  # carrot
    d.rectangle([7.2 * ss, 10.6 * ss, 14.8 * ss, 12.2 * ss], fill=(150, 30, 45, 255))  # scarf
    d.polygon([(12.5 * ss, 11.5 * ss), (14.6 * ss, 11.5 * ss), (15.4 * ss, 16 * ss), (13.4 * ss, 16 * ss)], fill=(130, 25, 40, 255))
    d.rectangle([7.6 * ss, 4.2 * ss, 14.4 * ss, 5.0 * ss], fill=(25, 25, 35, 255))     # hat brim
    d.rectangle([8.8 * ss, 0.5 * ss, 13.2 * ss, 4.4 * ss], fill=(30, 30, 42, 255))     # hat
    d.rectangle([8.8 * ss, 3.2 * ss, 13.2 * ss, 3.9 * ss], fill=(120, 30, 40, 255))   # hat band
    return im.resize((int(W * scale), int(H * scale)), Image.LANCZOS)

TREE_STAR_AT = (696, 16)           # screen centre of the star on the tip of the tree

def draw_tree_star(ss=8, size=30):
    """An original five-pointed gold star for the top of the tree."""
    im = Image.new('RGBA', (size * ss, size * ss), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    c = size * ss / 2
    def pts(ro, ri):
        return [(c + (ro if k % 2 == 0 else ri) * math.sin(k * math.pi / 5), c - (ro if k % 2 == 0 else ri) * math.cos(k * math.pi / 5)) for k in range(10)]
    d.polygon(pts(size * ss * 0.48, size * ss * 0.21), fill=(120, 70, 10, 255))        # dark gold edge
    d.polygon(pts(size * ss * 0.42, size * ss * 0.17), fill=(250, 190, 40, 255))
    d.polygon(pts(size * ss * 0.26, size * ss * 0.105), fill=(255, 235, 130, 255))     # bright heart
    d.ellipse([c - ss * 2.2, c - ss * 2.2, c + ss * 2.2, c + ss * 2.2], fill=(255, 252, 225, 255))
    return im.resize((size, size), Image.LANCZOS)

def build_room_window(room):
    """Bake the snowman into the window glass and build what the opening window needs:
    the view outside with the sash bars removed, a mask of where drawing is allowed,
    and small sleigh frames for Santa's fly-by."""
    a = np.asarray(room).astype(np.int32).copy()
    r_, g_, b_ = a[..., 0], a[..., 1], a[..., 2]
    glass = ((b_ > r_ + 12) & (b_ >= g_)) | ((r_ > 150) & (g_ > 165) & (b_ > 200) & (b_ >= r_))
    x0, y0, x1, y1 = WIN_OPEN
    ow, oh = x1 - x0, y1 - y0
    # where the window may draw: the opening minus the painted curtains
    m = np.zeros((oh, ow), np.uint8)
    for yy in range(oh):
        y = yy + y0
        lx, rx = _edge_x(CURTAIN_L, y), _edge_x(CURTAIN_R, y)
        for xx in range(ow):
            x = xx + x0
            m[yy, xx] = 255 if lx + 0.5 <= x < rx - 0.5 else 0
    # outside view: the glass as painted, with the sash bars, handle and curtains filled in
    crop = a[y0:y1, x0:x1].astype(np.uint8)
    hole = ((~glass[y0:y1, x0:x1]) | (m == 0)).astype(np.uint8) * 255
    hole = cv2.dilate(hole, np.ones((3, 3), np.uint8))
    outside = cv2.inpaint(np.ascontiguousarray(crop), hole, 6, cv2.INPAINT_TELEA)
    sm = draw_snowman()
    sx, sy = SNOWMAN_AT[0] - sm.size[0] // 2, SNOWMAN_AT[1] - sm.size[1] + 3
    out_im = Image.fromarray(outside); out_im.paste(sm, (sx - x0, sy - y0), sm)
    # in the closed window the snowman is only seen through the glass
    lay = Image.new('RGBA', room.size, (0, 0, 0, 0)); lay.paste(sm, (sx, sy), sm)
    la = np.asarray(lay).astype(np.float32)
    al = la[..., 3:4] / 255 * glass[..., None]
    room = Image.fromarray(np.clip(a * (1 - al) + la[..., :3] * al, 0, 255).astype(np.uint8))
    mask = Image.fromarray(np.dstack([np.full((oh, ow, 3), 200, np.uint8), m]), 'RGBA')
    assets = [Asset('w_outside', out_im, x0, y0), Asset('w_mask', mask, x0, y0)]
    # Santa's sleigh: the atlas silhouette, lifted to a moonlit blue-grey so it reads against the night sky
    for i, f in enumerate(atlas_frames(EVE_ATLAS, 0, 0.18)):
        fa = np.asarray(f).astype(np.float32)
        lum = fa[..., :3].mean(2, keepdims=True) / 255
        rgb_ = np.array([150, 160, 225], np.float32) * (0.55 + 0.9 * lum)
        assets.append(Asset(f's_sleigh{i}', Image.fromarray(np.dstack([np.clip(rgb_, 0, 255), fa[..., 3:]]).astype(np.uint8), 'RGBA'), 0, 0))
    star = draw_tree_star()
    assets.append(Asset('treestar', star, TREE_STAR_AT[0] - star.size[0] // 2, TREE_STAR_AT[1] - star.size[1] // 2))
    hot = [('w_open', (x0, y0, ow, oh)), ('w_sashl', (x0, y0, WIN_SASH_SPLIT - x0, oh)),
           ('w_sashr', (WIN_SASH_SPLIT, y0, x1 - WIN_SASH_SPLIT, oh))]
    return room, assets, hot

def pc_samples(rng):
    """colour samples from the Dandy PC art (opaque pixels only), if it exists"""
    out = []
    for fn, n in (('pc_desk.png', 10000), ('pc_disks.png', 1500), ('letter_header.png', 800), ('letter_cat.png', 800)):
        fp = os.path.join(SRC, 'pc', fn)
        if not os.path.exists(fp): continue
        a = np.asarray(Image.open(fp).convert('RGBA')).reshape(-1, 4)
        a = a[a[:, 3] > 127][:, :3].astype(np.float32)
        if len(a): out.append(a[rng.integers(0, len(a), n)])
    return out

def build_photos_dat(pal_img, palette):
    """The owner's two polaroids for the wall rotation and the cat's gifts
    (assets/source/room/photo_a.png, photo_b.png), packed as w_photoa and w_photob.
    Without them the gift photos fall back to the kitten and pine-tree snapshots."""
    d = os.path.join(SRC, 'room')
    assets = []
    for nm, fn in (('w_photoa', 'photo_a.png'), ('w_photob', 'photo_b.png')):
        fp = os.path.join(d, fn)
        if not os.path.exists(fp): continue
        im = Image.open(fp).convert('RGBA')
        if np.asarray(im.split()[-1]).min() == 255:        # no transparency: the photo sits on black, key that out from the edges
            rgb_ = np.asarray(im.convert('RGB')).astype(int)
            dark = rgb_.sum(2) < 60
            lab_, _n = __import__('scipy.ndimage', fromlist=['label']).label(dark)
            edge = set(lab_[0, :]) | set(lab_[-1, :]) | set(lab_[:, 0]) | set(lab_[:, -1])
            edge.discard(0)
            al_ = np.where(np.isin(lab_, list(edge)), 0, 255).astype(np.uint8)
            im.putalpha(Image.fromarray(al_))
        bb = im.split()[-1].point(lambda v: 255 if v > 127 else 0).getbbox() or (0, 0) + im.size
        im = im.crop(bb)
        im = im.resize((44, int(im.size[1] * 44 / im.size[0])), Image.LANCZOS)
        al = np.asarray(im.split()[-1])
        a_ = Asset(nm, quantize(im.convert('RGB'), pal_img, al, dither=False), 0, 0)
        a_.px, a_.py = im.size[0] // 2, im.size[1] // 2
        assets.append(a_)
    if assets: print('room art: photo_a.png, photo_b.png (the cat\'s presents)')
    return assets

def build_pc_dat(pal_img, palette):
    """PC.DAT: the painted Dandy PC (Codex art in assets/source/pc).  Optional at run time:
    without it the program draws the PC with plain shapes."""
    import json
    d = os.path.join(SRC, 'pc')
    if not os.path.exists(os.path.join(d, 'pc_desk.png')):
        return
    assets, hot = [], []
    def add(name, im, x=0, y=0, dither=True):
        im = im.convert('RGBA')
        al = np.asarray(im.split()[-1])
        assets.append(Asset(name, quantize(im.convert('RGB'), pal_img, al, dither=dither), x, y))
    desk = Image.open(os.path.join(d, 'pc_desk.png')).convert('RGBA')
    bb = desk.split()[-1].point(lambda v: 255 if v > 127 else 0).getbbox()
    add('pc_desk', desk.crop(bb), bb[0], bb[1], dither=False)     # undithered: 20 KB smaller, looks the same
    disks = Image.open(os.path.join(d, 'pc_disks.png')).convert('RGBA')
    for i in range(5):
        add(f'pc_disk{i}', disks.crop((i * 46, 0, i * 46 + 46, 42)), dither=False)
    L = lambda fn: Image.open(os.path.join(d, fn)).convert('RGBA')
    c = L('letter_corner.png')
    add('lt_c0', c, dither=False); add('lt_c2', c.transpose(Image.FLIP_TOP_BOTTOM), dither=False)
    add('lt_c3', c.transpose(Image.FLIP_TOP_BOTTOM).transpose(Image.FLIP_LEFT_RIGHT), dither=False)
    b = L('letter_border.png')
    add('lt_bh', b, dither=False); add('lt_bv', b.transpose(Image.ROTATE_90), dither=False)
    for nm, fn in (('lt_header', 'letter_header.png'), ('lt_stamp', 'letter_stamp.png'), ('lt_cat', 'letter_cat.png'),
                   ('lt_polaroid', 'letter_polaroid.png'), ('lt_seal', 'letter_seal.png')):
        add(nm, L(fn), dither=False)
    lay = json.load(open(os.path.join(d, 'pc_layout.json')))
    for key, nm in (('drive_slot', 'pc_slot'), ('drive_led', 'pc_led'), ('power_button', 'pc_pwr'), ('printer_paper_slot', 'pc_paper'),
                    ('turbo_button', 'pc_turbo'), ('turbo_led', 'pc_tled'), ('speed_display', 'pc_speed'), ('hdd_led', 'pc_hdd'),
                    ('keyboard', 'pc_kbd'), ('mouse', 'pc_mouse'), ('case', 'pc_case'),
                    ('monitor_power', 'pc_mpwr'), ('monitor_lamp', 'pc_mlamp')):
        if key in lay: hot.append((nm, tuple(lay[key])))
    write_dat(assets, hot, palette, np.zeros((256, 4), np.uint8), os.path.join(OUT, 'PC.DAT'))
    write_previews(assets, palette, 'pc_')

# The TV glass, in source-art pixels.  The set stands at a slight angle, so the glass is a quad:
# corners top-left, top-right, bottom-right, bottom-left; how far the top, bottom, left and right
# edges bow outward; and the roundness of the corners (|2u-1|^n + |2v-1|^n <= 1 across the glass).
# Measured on the painting.  The program masks and warps everything shown on the TV to this shape.
TV_QUAD = ((177, 548), (389, 547), (388, 722), (179, 731), 8, 6, 2, 1, 8)

def tv_fwd(u, v):
    (ax, ay), (bx, by), (cx, cy), (dx, dy), bt, bb, bl, br, n = TV_QUAD
    e, f = 4 * v * (1 - v), 4 * u * (1 - u)
    x = (ax * (1 - u) + bx * u) * (1 - v) + (dx * (1 - u) + cx * u) * v - bl * e * (1 - u) + br * e * u
    y = (ay * (1 - u) + by * u) * (1 - v) + (dy * (1 - u) + cy * u) * v - bt * f * (1 - v) + bb * f * v
    return x, y

def main():
    ROOM_HOT.update(ROOM_HOT_EXTRA)
    edge = [tv_fwd(u, v) for k in range(101) for u, v in ((k / 100, 0), (k / 100, 1), (0, k / 100), (1, k / 100))]
    ROOM_HOT['tvscreen'] = (int(min(p[0] for p in edge)) - 1, int(min(p[1] for p in edge)) - 1,
                            int(math.ceil(max(p[0] for p in edge))) + 1, int(math.ceil(max(p[1] for p in edge))) + 1)
    assets = []
    hot = []
    room = build_room()
    room, win_assets, win_hot = build_room_window(room)
    # the wall above the mantel is the painted bare wall; cards and painting are sprites
    bare_im = Image.open(os.path.join(SRC, 'room', 'room_nowallcards.png')).convert('RGB').resize((SCREEN_W, SCREEN_H), Image.LANCZOS)
    wm = feather_mask((SCREEN_H, SCREEN_W, 3), (296, 20, 628, 208), 3)
    room = Image.fromarray(np.clip(np.asarray(room).astype(np.float32) * (1 - wm) + np.asarray(bare_im).astype(np.float32) * wm, 0, 255).astype(np.uint8))
    hot += win_hot
    room_arr = np.asarray(room).astype(np.float32)
    demagenta(room_arr, keep=TREE_KEEP)                 # the tree's own bulbs stay pink
    room = Image.fromarray(np.clip(room_arr, 0, 255).astype(np.uint8))

    # ---- deck renders, cropped and scaled to overlay size
    d_off, d_on, d_open = rgb(DECK_OFF), rgb(DECK_ON), rgb(DECK_OPEN)
    for a_ in (d_off, d_on, d_open): clean_knob_ticks(a_)
    deck_base = demagenta(crop_scale(d_on, DECK_CROP, DSCALE))
    # The painted "DANDY RADIO CORP" badge comes out only 14 px tall once the deck is scaled
    # down, and dithering it into the shared palette chews the italic strokes into speckle.
    # Lift it off the panel here; deck.c draws it in code, where it stays crisp whatever the
    # firelight does.  Rows 22 and 39 are clean panel either side of it, so the gap is filled
    # by blending between them: that keeps both the brushed streaks and the vertical gradient.
    _db = np.asarray(deck_base).astype(np.float32).copy()
    _lx0, _ly0, _lx1, _ly1 = 556, 23, 702, 37
    _top, _bot = _db[_ly0 - 1, _lx0:_lx1], _db[_ly1 + 2, _lx0:_lx1]
    for _y in range(_ly0, _ly1 + 1):
        _f = (_y - (_ly0 - 1)) / float((_ly1 + 2) - (_ly0 - 1))
        _db[_y, _lx0:_lx1] = _top * (1 - _f) + _bot * _f
    deck_base = Image.fromarray(_db.astype(np.uint8))
    # transparency: unit body + feet only, the patterned backdrop is dropped
    dm = Image.new('L', (DECK_CROP[2] - DECK_CROP[0], DECK_CROP[3] - DECK_CROP[1]), 0)
    dd = ImageDraw.Draw(dm)
    ox, oy = DECK_CROP[0], DECK_CROP[1]
    dd.rounded_rectangle((30 - ox, 244 - oy, 1420 - ox, 808 - oy), radius=10, fill=255)
    for fx0, fx1 in ((104, 210), (1238, 1345)):
        dd.rectangle((fx0 - ox, 806 - oy, fx1 - ox, 838 - oy), fill=255)
    deck_alpha = np.asarray(dm.resize(deck_base.size, Image.NEAREST))

    def deck_part(arr, box):
        im = crop_scale(arr, box, DSCALE)
        x, y = dpt(box[0], box[1])
        return im, x, y

    deck_parts = []
    for name, arr, key in (('d_meters_off', d_off, 'meters'), ('d_lamp_off', d_off, 'lamp'),
                           ('d_dooropen', d_open, 'dooropen'), ('d_lever_up', d_on, 'lever')):
        im, x, y = deck_part(arr, DECK_PARTS[key])
        deck_parts.append((name, im, x, y))
    lev = [p for p in deck_parts if p[0] == 'd_lever_up'][0]
    deck_parts.append(('d_lever_dn', lev[1].transpose(Image.FLIP_TOP_BOTTOM), lev[2], lev[3]))

    # ---- closed door with a large window, and the cassette seen through it
    global DOOR_WIN
    door_box = DECK_PARTS['door']
    cdoor = os.path.join(SRC, 'deck', 'door_window_closed.png')
    if os.path.exists(cdoor):     # painted door: take the window opening from its transparency
        al_ = np.asarray(Image.open(cdoor).convert('RGBA'))[..., 3]
        sub = al_[door_box[1] + 20:door_box[3] - 20, door_box[0] + 20:door_box[2] - 20] < 128
        ys_, xs_ = np.nonzero(sub)
        if len(ys_):
            DOOR_WIN = (door_box[0] + 20 + xs_.min(), door_box[1] + 20 + ys_.min(),
                        door_box[0] + 21 + xs_.max(), door_box[1] + 21 + ys_.max())
            print('door window from painted door:', DOOR_WIN)
    door_full = Image.fromarray(d_on.astype(np.uint8)).crop(door_box)
    da_ = np.asarray(door_full).astype(np.float32)
    wx0, wy0 = DOOR_WIN[0] - door_box[0], DOOR_WIN[1] - door_box[1]
    wx1, wy1 = DOOR_WIN[2] - door_box[0], DOOR_WIN[3] - door_box[1]
    bev = 7
    da_[wy0 - bev:wy1 + bev, wx0 - bev:wx1 + bev] *= 0.62           # recessed bezel
    da_[wy0 - bev:wy0 - bev + 2, wx0 - bev:wx1 + bev] = da_[wy0 - bev:wy0 - bev + 2, wx0 - bev:wx1 + bev] * 0.5
    da_[wy1 + bev - 3:wy1 + bev, wx0 - bev:wx1 + bev] = np.minimum(da_[wy1 + bev - 3:wy1 + bev, wx0 - bev:wx1 + bev] * 1.9, 255)
    da_[wy0 - 3:wy1 + 3, wx0 - 3:wx1 + 3] = 18                        # black gasket
    door_alpha_full = np.full(da_.shape[:2], 255, np.uint8)
    door_alpha_full[wy0:wy1, wx0:wx1] = 0

    door_im = Image.fromarray(np.clip(da_, 0, 255).astype(np.uint8)).resize(
        (int(round((door_box[2] - door_box[0]) * DSCALE)), int(round((door_box[3] - door_box[1]) * DSCALE))), Image.LANCZOS)
    door_alpha = np.asarray(Image.fromarray(door_alpha_full).resize(door_im.size, Image.NEAREST))
    dx_, dy_ = dpt(door_box[0], door_box[1])
    deck_parts.append(('d_doorwin', door_im, dx_, dy_))
    hx0, hy0 = dpt(DOOR_WIN[0], DOOR_WIN[1]); hx1, hy1 = dpt(DOOR_WIN[2], DOOR_WIN[3])
    hole = (hx0, hy0, hx1 - hx0, hy1 - hy0)
    hot.append(('d_window', hole))

    cass = Image.open(os.path.join(SRC, CASS_SRC)).convert('RGB').crop(CASS_CROP)
    ca = np.asarray(cass).astype(np.float32)
    lab = ca[30:70, 180:240].reshape(-1, 3)
    lab = np.median(lab[lab.sum(1) > 480], 0)
    for b in CASS_CLEAN:
        ca[b[1]:b[3], b[0]:b[2]] = lab
    # the cassette fills the bay behind the door; the window shows only its middle
    # (label strip and both reels), the rest of the shell is hidden by the door
    door_w = int(round((door_box[2] - door_box[0]) * DSCALE))
    cscale = door_w * 0.92 / cass.size[0]
    csz = (int(round(cass.size[0] * cscale)), int(round(cass.size[1] * cscale)))
    cx_ = hole[0] + (hole[2] - csz[0]) // 2
    cy_ = hole[1] - int(round(46 * cscale))          # window top sits just above the label strip
    cass_on = Image.fromarray(np.clip(ca * np.array([1.08, 1.0, 0.86]), 0, 255).astype(np.uint8)).resize(csz, Image.LANCZOS)
    cass_off = Image.fromarray(np.clip(ca * 0.5, 0, 255).astype(np.uint8)).resize(csz, Image.LANCZOS)
    # The painted shell is not built any more.  There was one of it and every tape wore it;
    # src/cass.c draws a shell per tape instead, after the owner's references, which gives
    # fourteen designs for the length of that file and hands back the 19,362 bytes this pair
    # cost.  cass_on/cass_off are still prepared above in case the art is ever wanted back.
    (void_cass_on, void_cass_off) = (cass_on, cass_off)
    # empty bay view (door closed, no tape): the open-door render's bay, shrunk into the window
    bay = Image.fromarray(d_open.astype(np.uint8)).crop((306, 338, 712, 520)).resize((hole[2], hole[3]), Image.LANCZOS)
    deck_parts.append(('d_bayview', bay, hole[0], hole[1]))
    hub_d = int(round(2 * CASS_HUB_R * cscale)) | 1
    for i, (lx, ly) in enumerate(CASS_HUBS):
        hot.append((f'hub{i}', (cx_ + int(round(lx * cscale)) - hub_d // 2, cy_ + int(round(ly * cscale)) - hub_d // 2, hub_d, hub_d)))
    lb = CASS_LABEL
    hot.append(('d_label', (cx_ + int(lb[0] * cscale), cy_ + int(lb[1] * cscale),
                            int((lb[2] - lb[0]) * cscale), int((lb[3] - lb[1]) * cscale))))
    win_label_w = int((lb[2] - lb[0]) * cscale) - 4

    keys = []
    for i, k in enumerate(KEYS):
        box = (KEY_X[i][0], KEY_Y[0], KEY_X[i][1], KEY_Y[1])
        up, x, y = deck_part(d_on, box)      # raised keys (lit render)
        dn, _, _ = deck_part(d_off, box)     # depressed keys (power-off render)
        keys.append((f'k_{k}_up', up, x, y))
        keys.append((f'k_{k}_dn', dn, x, y))
        hot.append((f'k_{k}', (x, y, up.size[0], up.size[1])))

    knobs = []
    for name, (cx, cy, r) in KNOBS.items():
        box = (cx - r, cy - r, cx + r, cy + r)
        base = Image.fromarray(d_on.astype(np.uint8)).crop(box)
        w = int(round(2 * r * DSCALE))
        x, y = dpt(box[0], box[1])
        # the knob itself is drawn in code now (src/knob.c): a turned knob is perfectly
        # symmetric, so sixteen painted rotations of it were sixteen copies of one picture.
        # Only the hotspot is kept, and it also tells the engine where and how big to draw.
        hot.append((f'nk_{name}', (x, y, w, w)))

    # the reel hubs are drawn in code now (src/knob.c); the painted sheet is still read,
    # because the shared palette is sampled from it and every other asset depends on that
    reel_sheet = src('Twin copper cassette reel hubs.png').convert('RGBA')
    hub = reel_sheet.crop(alpha_split(reel_sheet)[0])
    reels = []


    # counter digits: whole digits and half-rolled frames
    dsheet = src('Vintage Cassette Counter Digit Sprites.png').convert('RGBA')
    # ten evenly spaced digit tiles in one row: split the lit area into equal columns
    da = np.asarray(dsheet).astype(np.int32)
    lit = (da[..., 3] > 128) & (da[..., :3].max(2) > 25)
    ys, xs = np.nonzero(lit)
    x0, x1, y0, y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
    cw = (x1 - x0) / 10
    dboxes = [(int(x0 + i * cw + 2), int(y0), int(x0 + (i + 1) * cw - 2), int(y1)) for i in range(10)]
    dw = int(round((DIGITS_X[0][1] - DIGITS_X[0][0]) * DSCALE))
    dh = int(round((DIGITS_Y[1] - DIGITS_Y[0]) * DSCALE))
    dig_full = [dsheet.crop(b).convert('RGB').resize((dw, dh), Image.LANCZOS) for b in dboxes]
    digits = []
    for i in range(10):
        digits.append((f'g_{i}', dig_full[i]))
        tall = Image.new('RGB', (dw, dh * 2))
        tall.paste(dig_full[i], (0, 0)); tall.paste(dig_full[(i + 1) % 10], (0, dh))
        digits.append((f'g_{i}h', tall.crop((0, dh // 2, dw, dh // 2 + dh))))
    for i, (x0, x1) in enumerate(DIGITS_X):
        x, y = dpt(x0, DIGITS_Y[0])
        hot.append((f'digit{i}', (x, y, dw, dh)))

    # rack overlay
    rack_arr = rgb(RACK_SRC)
    rack = demagenta(crop_scale(rack_arr, RACK_CROP, RSCALE))
    for i, (y0, y1) in enumerate(SPINE_Y):
        hot.append((f'tape{i}', rbox((SPINE_X[0], y0, SPINE_X[1], y1))))
    # The loaded cassette's label is drawn by src/deck.c from the tape's own name.  The painted
    # spines shipped here until 16 Dec 2026: 28 KB packed, and the names on them were out of date.

    # logs (static, in front of the procedural flames)
    logs_im = src('Charred Firewood and Glowing Embers.png').convert('RGBA')
    logs_im = logs_im.crop(logs_im.split()[-1].point(lambda v: 255 if v > 128 else 0).getbbox())
    fx, fy, fw, fh = sbox(ROOM_HOT['fire'])
    lw = int(fw * 0.92)
    logs_im = logs_im.resize((lw, int(lw * logs_im.size[1] / logs_im.size[0])), Image.LANCZOS)
    logs_x = fx + (fw - lw) // 2
    logs_y = fy + fh - logs_im.size[1] + 2

    # ---- palette from weighted samples of everything shown at runtime
    rng = np.random.default_rng(7)
    # ---- light zones.  Pixels near the hearth (two rings) and the wall behind the treetop star get
    # their own palette entries, so the program can make firelight and starlight flicker just by
    # rewriting those entries: no pixel is ever redrawn.  Ring edges are blended with a fixed
    # ordered-dither mask so the light falls off smoothly.
    fx_, fy_, fw_, fh_ = sbox(ROOM_HOT['fire'])
    yy, xx = np.mgrid[0:SCREEN_H, 0:SCREEN_W]
    bayer = np.array([[0, 32, 8, 40, 2, 34, 10, 42], [48, 16, 56, 24, 50, 18, 58, 26], [12, 44, 4, 36, 14, 46, 6, 38],
                      [60, 28, 52, 20, 62, 30, 54, 22], [3, 35, 11, 43, 1, 33, 9, 41], [51, 19, 59, 27, 49, 17, 57, 25],
                      [15, 47, 7, 39, 13, 45, 5, 37], [63, 31, 55, 23, 61, 29, 53, 21]], np.float32) / 64 - 0.5
    th = bayer[yy & 7, xx & 7]
    dh = np.sqrt(((xx - (fx_ + fw_ / 2)) / 180.0) ** 2 + ((yy - (fy_ + fh_ + 28)) / 112.0) ** 2)
    zone = np.zeros((SCREEN_H, SCREEN_W), np.uint8)
    zone[dh < 0.60 + 0.40 * (th + 0.5)] = 1          # solid near the hearth, thinning out in a dither pattern
    ra_ = np.asarray(room).astype(np.int32)
    wood = (ra_[..., 0] > ra_[..., 1] * 1.25) & (ra_[..., 0] > ra_[..., 2] * 1.4) & (ra_.sum(2) < 430)
    ds = np.sqrt((xx - TREE_STAR_AT[0]) ** 2 + (yy - TREE_STAR_AT[1]) ** 2) / 64.0
    zone[(ds < 1.0 + 0.3 * th) & wood & (zone == 0)] = 3
    NM, N1, N2, N3 = NGEN - 36, 30, 0, 6
    def samp_sel(im, sel, n):
        a = np.asarray(im.convert('RGB')).astype(np.float32)[sel]
        return a[rng.integers(0, len(a), n)]
    def samp(im, n):
        a = np.asarray(im.convert('RGB')).reshape(-1, 3).astype(np.float32)
        return a[rng.integers(0, len(a), n)]
    samples = np.concatenate([
        samp_sel(room, zone == 0, 120000), samp(deck_base, 12000), samp(Image.fromarray(d_on.astype(np.uint8)).crop(DECK_PARTS['meters']), 6000),
        samp(Image.fromarray(d_open.astype(np.uint8)).crop(DECK_PARTS['dooropen']), 6000),
        samp(rack, 14000), samp(Image.fromarray(ROOM_LIT_ARR.astype(np.uint8)).crop((590, 828, 832, 946)), 6000), samp(logs_im, 3000), samp(hub, 3000), samp(dig_full[0], 1000)]
        + pc_samples(rng))
    def group(smp, n):
        c = kmeans(smp, n)
        c = c[np.argsort(c @ np.array([0.3, 0.59, 0.11], np.float32))]
        return [tuple(int(round(q)) for q in v) for v in np.clip(c, 0, 255)]
    cx0_, cy0_ = min(p_[0] for p_ in CAT_POLY), min(p_[1] for p_ in CAT_POLY)
    cx1_, cy1_ = max(p_[0] for p_ in CAT_POLY), max(p_[1] for p_ in CAT_POLY)
    cat_smp = samp(Image.fromarray(ROOM_LIT_ARR.astype(np.uint8)).crop((cx0_, cy0_, cx1_, cy1_)), 8000)
    g_main = group(samples, NM)
    g_h1 = group(np.concatenate([samp_sel(room, zone == 1, 30000), samp(logs_im, 3000), cat_smp]), N1)
    g_h2 = []
    g_s = group(samp_sel(room, zone == 3, 8000), N3)
    gen = g_main + g_h1 + g_h2 + g_s
    pal_img = Image.new('P', (1, 1))
    flat = []
    for c in gen:
        flat += list(c)
    flat += [0] * (768 - len(flat))
    pal_img.putpalette(flat)
    pal_full = pal_img                       # close-ups (deck, rack, PC, games) may use every scene colour:
                                             # the light holds still while one of them is open
    pal_main, pal_h1 = (g_main, 0), (g_h1, NM)
    pal_h2, pal_s = (g_h2, NM + N1), (g_s, NM + N1 + N2)
    pal_img = pal_main                       # everything else seen in the room stays off the flickering entries
    hot += [('pz_h1', (GEN0 + NM, 0, N1, 1)), ('pz_h2', (GEN0 + NM + N1, 0, N2, 1)), ('pz_s', (GEN0 + NM + N1 + N2, 0, N3, 1))]

    palette = ui_palette() + fire_palette() + ember_palette() + bulb_palette() + tv_palette() + gen
    assert len(palette) == 256, len(palette)

    # ---- room image + bulbs
    room_idx = np.choose(zone, [quantize(room, pal_main), quantize(room, pal_h1), quantize(room, pal_main), quantize(room, pal_s)]).astype(np.uint8)
    Image.fromarray(zone * 80).save(os.path.join(PREV, '_zones.png'))
    tx, ty, tw, th = sbox(ROOM_HOT['tree'])
    hsv = np.asarray(room.convert('HSV')).astype(np.int32)
    sub = np.zeros(room_idx.shape, bool)
    sub[ty:ty + th, tx:tx + tw] = True
    bulbmask = sub & (hsv[..., 2] > 225) & (hsv[..., 1] > 110)
    nb = 0
    for ys, xs in components(bulbmask):
        if not (2 <= len(ys) <= 60):
            continue
        c = room_arr[ys, xs].mean(0)
        hue = min(range(6), key=lambda k: ((np.array(BULB_HUES[k]) - c) ** 2).sum())
        g = (int(xs.mean()) * 7 + int(ys.mean()) * 3) // 5 % 4
        room_idx[ys, xs] = BULB0 + g * 6 + hue
        nb += 1
    print('tree bulbs found:', nb)
    assets.append(Asset('room', room_idx, 0, 0))
    for wa in win_assets:          # window pieces, quantized to the shared palette
        im = wa.img.convert('RGBA')
        al_w = np.asarray(im.split()[-1])
        if wa.name == 'treestar':
            assets.append(Asset(wa.name, quantize(im.convert('RGB'), pal_img, al_w, dither=False), wa.x, wa.y))
        elif wa.name == 'w_mask':
            assets.append(Asset(wa.name, (al_w > 127).astype(np.uint8) * PAL_WHITE_IDX, wa.x, wa.y))
        else:
            assets.append(Asset(wa.name, quantize(im.convert('RGB'), pal_img, al_w if wa.name != 'w_outside' else None), wa.x, wa.y))

    # NES power LED: bright red pixels on the console front -> dark 'off' overlay
    nx, ny, nw, nh = sbox(ROOM_HOT['nes'])
    reg = room_arr[ny:ny + nh, nx:nx + nw]
    led = (reg[..., 0] > 170) & (reg[..., 1] < 110) & (reg[..., 2] < 110) & (reg[..., 0] > reg[..., 1] * 1.8)
    ys, xs = np.nonzero(led)
    if len(ys):
        # keep the largest cluster near the console's lower left
        comps = [c for c in components(led) if c[0].mean() > nh * 0.6 and c[1].mean() < nw * 0.5]
        comps = sorted(comps or components(led), key=lambda c: -len(c[0]))
        cy, cx = comps[0]
        y0, y1, x0, x1 = cy.min() - 1, cy.max() + 2, cx.min() - 1, cx.max() + 2
        off = np.zeros((y1 - y0, x1 - x0), np.uint8)
        dark = int(np.argmin(((np.array(gen) - np.array([70, 30, 30])) ** 2).sum(1))) + GEN0
        darker = int(np.argmin(((np.array(gen) - np.array([45, 22, 22])) ** 2).sum(1))) + GEN0
        for yy_, xx_ in zip(cy, cx):
            off[yy_ - y0, xx_ - x0] = dark
        for yy_ in range(off.shape[0]):
            for xx_ in range(off.shape[1]):
                if off[yy_, xx_] == 0 and led[min(max(y0 + yy_, 0), nh - 1), min(max(x0 + xx_, 0), nw - 1)]:
                    off[yy_, xx_] = darker
        assets.append(Asset('nes_led_off', off, nx + x0, ny + y0))
        print('NES LED at', nx + x0, ny + y0, off.shape)
    else:
        print('NES LED not found')

    # ---- cat: sprite (breathing frames) + rug patch for when she gets up
    cat_m = Image.new('L', (SCREEN_W, SCREEN_H), 0)
    ImageDraw.Draw(cat_m).polygon([(s(x), s(y)) for x, y in CAT_POLY], fill=255)
    cat_mask_full = np.asarray(cat_m) > 128
    ys, xs = np.nonzero(cat_mask_full)
    cx0, cy0, cx1, cy1 = xs.min() - 3, ys.min() - 4, xs.max() + 4, ys.max() + 3
    emp = np.asarray(Image.open(os.path.join(SRC, ROOM_EMPTY)).convert('RGB').resize((SCREEN_W, SCREEN_H), Image.LANCZOS)).astype(np.float32)
    lit_small = np.asarray(Image.fromarray(ROOM_LIT_ARR.astype(np.uint8)).resize((SCREEN_W, SCREEN_H), Image.LANCZOS)).astype(np.float32)
    reg_l, reg_e = lit_small[cy0:cy1, cx0:cx1], emp[cy0:cy1, cx0:cx1]
    rug_top = s(872) - cy0
    m_reg = cat_mask_full[cy0:cy1, cx0:cx1]
    # clean edge: shrink the outline a pixel and drop orange carpet pixels near it
    lit_reg = np.asarray(Image.fromarray(ROOM_LIT_ARR.astype(np.uint8)).resize((SCREEN_W, SCREEN_H), Image.LANCZOS)).astype(np.int32)[cy0:cy1, cx0:cx1]
    core = np.asarray(Image.fromarray((m_reg * 255).astype(np.uint8)).filter(ImageFilter.MinFilter(3))) > 128
    deep = np.asarray(Image.fromarray((m_reg * 255).astype(np.uint8)).filter(ImageFilter.MinFilter(9))) > 128
    carpet = (lit_reg[..., 0] > 150) & (lit_reg[..., 0] - lit_reg[..., 2] > 95) & (lit_reg[..., 1] > 70)
    m_reg = core & ~(carpet & ~deep)
    m_reg = np.asarray(Image.fromarray((m_reg * 255).astype(np.uint8)).filter(ImageFilter.MedianFilter(3))) > 128
    patch = reg_e.copy()
    for band in (slice(0, max(1, rug_top)), slice(max(1, rug_top), reg_l.shape[0])):
        ok = ~m_reg[band]
        if ok.sum() > 20:
            for c in range(3):
                lv, ev = reg_l[band][..., c][ok], reg_e[band][..., c][ok]
                patch[band][..., c] = (reg_e[band][..., c] - ev.mean()) / max(ev.std(), 1) * lv.std() + lv.mean()
    # the base room has no cat, so the patch under her is simply the room itself
    patch = room_arr[cy0:cy1, cx0:cx1]
    # The floor she is restored from has to cover every pixel any breathing frame can touch,
    # which is three rows above her box: a patch that stopped at cy0 left her back behind on
    # the rug as she breathed out, because nothing ever painted those rows again.
    assets.append(Asset('cat_bg', room_idx[cy0 - 3:cy0 + patch.shape[0], cx0:cx0 + patch.shape[1]].copy(), cx0, cy0 - 3))
    # breathing frames: quantize the cat ONCE, then stretch the indexed image by
    # repeating rows, so every pixel keeps its colour and the dither never sparkles
    cat_idx = quantize(Image.fromarray(reg_l.astype(np.uint8)), pal_h1, (m_reg * 255).astype(np.uint8))     # she is lit by the fire too
    ch_, cw_ = m_reg.shape
    seam = int(ch_ * 0.55)            # her back rises above this line as she breathes in
    # Only her ribs rise.  Lifting the whole upper band moved her head too, and since the seam
    # runs straight through it the chin stayed put while the skull went up and down: her head
    # looked like it was swelling and shrinking.  So the lift is weighted across x, full over
    # the flank and nothing at all over the head, which sits at the right (her eyes are there).
    head_x1 = s(745) - cx0            # from here rightwards she is perfectly still
    head_x0 = s(700) - cx0            # the lift fades out between the two
    col = np.clip((head_x1 - np.arange(cw_)) / float(max(1, head_x1 - head_x0)), 0.0, 1.0)
    for f, lift in enumerate((0, 1, 2, 3)):
        frame = np.zeros((ch_ + 3, cw_), np.uint8)
        frame[3:] = cat_idx
        if lift:
            for x in range(cw_):
                lc = int(round(lift * col[x]))
                if lc: frame[3 - lc:3 + seam - lc, x] = cat_idx[:seam, x]
        assets.append(Asset(f'cat_{f}', frame, cx0, cy0 - 3))
    hot.append(('cat_box', (cx0, cy0, cw_, ch_)))
    for i, (ex, ey) in enumerate(CAT_EYES):
        hot.append((f'cat_eye{i}', (s(ex) - 3, s(ey) - 2, 7, 4)))
    hot.append(('cat_paw', (s(CAT_PAW[0]) - 6, s(CAT_PAW[1]) - 4, 12, 8)))
    # cat fur palette for the procedural walking cat
    fur = reg_l[m_reg]
    lum = fur @ np.array([0.3, 0.59, 0.11], np.float32)
    for i, q in enumerate((0.08, 0.35, 0.65, 0.92)):
        c = fur[np.argsort(lum)[int(q * (len(lum) - 1))]]
        idx = int(np.argmin(((np.array(gen) - c) ** 2).sum(1))) + GEN0
        hot.append((f'cat_fur{i}', (idx, 0, 1, 1)))

    # ---- wall cards and picture.  The wall itself is the painted bare wall (room_nowallcards.png);
    # every card and the painting is a sprite cut from the lit render and drawn on top, so
    # nothing of them is left behind when they fall.
    lit_s = np.asarray(Image.fromarray(ROOM_LIT_ARR.astype(np.uint8)).resize((SCREEN_W, SCREEN_H), Image.LANCZOS)).astype(np.float32)
    bare_s = np.asarray(Image.open(os.path.join(SRC, 'room', 'room_nowallcards.png')).convert('RGB')
                        .resize((SCREEN_W, SCREEN_H), Image.LANCZOS)).astype(np.float32)
    wdiff = np.abs(lit_s - bare_s).sum(2) > 40
    for k in WALL_ITEMS:
        x, y, w, h = sbox(ROOM_HOT[k])
        mg = 12 if k == 'frame' else 8
        x -= mg; y -= mg; w += 2 * mg; h += 2 * mg
        reg = lit_s[y:y + h, x:x + w]
        d = wdiff[y:y + h, x:x + w]
        inner = np.zeros((h, w), bool); inner[mg:-mg, mg:-mg] = True
        dmask = np.zeros((h, w), bool)
        for c in components(d):                       # the parts that belong to this item
            if len(c[0]) > 25 and inner[c].mean() > 0.3: dmask[c] = True
        dm = Image.fromarray((dmask * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.MinFilter(5))
        dmask = (np.asarray(dm) > 128) | inner & d
        dmask[:1] = dmask[-1:] = False; dmask[:, :1] = dmask[:, -1:] = False
        assets.append(Asset('w_' + k, quantize(Image.fromarray(reg.astype(np.uint8)), pal_img, (dmask * 255).astype(np.uint8)),
                            x, y, px=w // 2, py=h // 2))

    # ---- ornaments: round sprite + cloned tree texture to show behind it
    for k in ORNAMENTS:
        x, y, w, h = sbox(ROOM_HOT[k])
        om = Image.new('L', (w, h), 0)
        ImageDraw.Draw(om).ellipse((0, 0, w - 1, h - 1), fill=255)
        oma = np.asarray(om)
        best = None
        for dx, dy in ((-w - 3, 0), (w + 3, 0), (0, h + 3), (0, -h - 3), (-w - 3, h + 3), (w + 3, -h - 3)):
            if x + dx < 0 or y + dy < 0 or x + dx + w > SCREEN_W or y + dy + h > SCREEN_H: continue
            src_ = room_arr[y + dy:y + dy + h, x + dx:x + dx + w]
            score_ = np.abs(src_.mean((0, 1)) - np.array([40, 70, 35])).sum() + src_.std() * 0.5
            if best is None or score_ < best[0]: best = (score_, dx, dy)
        _, dx, dy = best
        clone = room_arr[y + dy:y + dy + h, x + dx:x + dx + w].copy()
        reg = room_arr[y:y + h, x:x + w]
        soft = np.asarray(om.filter(ImageFilter.GaussianBlur(1.5))).astype(np.float32)[..., None] / 255
        bgp = reg * (1 - soft) + clone * soft
        assets.append(Asset('ob_' + k, quantize(Image.fromarray(bgp.astype(np.uint8)), pal_img), x, y))
        assets.append(Asset('o_' + k, quantize(Image.fromarray(reg.astype(np.uint8)), pal_img, oma), x, y, px=w // 2, py=0))


    # ---- lighting weights per general index
    yy, xx = np.mgrid[0:SCREEN_H, 0:SCREEN_W].astype(np.float32)
    def prox(box, radius):
        x, y, w, h = sbox(box)
        cx, cy = x + w / 2, y + h / 2
        d = np.hypot(xx - cx, (yy - cy) * 1.2)
        return np.clip(1 - d / radius, 0, 1) ** 1.5
    fireW = prox(ROOM_HOT['fire'], 520)
    treeW = prox(ROOM_HOT['tree'], 330)
    tvW = prox(ROOM_HOT['tvscreen'], 260)
    glowW = np.maximum(prox(ROOM_HOT['santa'], 70), prox(ROOM_HOT['snowman'], 60))
    excl = np.zeros(room_idx.shape, bool)
    for k in ('window', 'tvscreen'):
        x, y, w, h = sbox(ROOM_HOT[k]); excl[y:y + h, x:x + w] = True
    x, y, w, h = sbox(ROOM_HOT['fire']); excl[y:y + h, x:x + w] = True

    # ---- remaining images
    deck_idx = quantize(deck_base, pal_full, deck_alpha)
    assets.append(Asset('deck', deck_idx, DECK_X, DECK_Y))
    for name, im, x, y in deck_parts + keys + knobs:
        a = door_alpha if name == 'd_doorwin' else None
        if False:
            w = im.size[0]
            m = Image.new('L', im.size, 0)
            ImageDraw.Draw(m).ellipse((0, 0, w - 1, w - 1), fill=255)
            a = np.asarray(m)
        assets.append(Asset(name, quantize(im, pal_full, a), x, y))
    for name, im in reels:
        a = np.asarray(im.split()[-1])
        m = Image.new('L', im.size, 0)
        ImageDraw.Draw(m).ellipse((0, 0, im.size[0] - 1, im.size[1] - 1), fill=255)
        a = np.minimum(a, np.asarray(m))
        assets.append(Asset(name, quantize(im, pal_full, a), 0, 0, px=im.size[0] // 2, py=im.size[1] // 2))
    for name, im in digits:
        assets.append(Asset(name, quantize(im, pal_full, dither=False), 0, 0))
    # The painted rack is no longer packed.  It was 126,625 bytes -- the second largest thing
    # on the floppy -- and the owner asked for the program to draw one instead so the SNES
    # conversions have room.  src/rack.c draws it.  The picture is still read here, because
    # the small spine crops the deck shows in its bay and window are cut out of it below, and
    # the source art is archived under assets/source/archive; nothing is thrown away.
    _unpacked_rack = quantize(rack, pal_full)
    if os.environ.get('XMAS_PAINTED_RACK') == '1':      # put it back for a comparison
        assets.append(Asset('rack', _unpacked_rack, RACK_X, RACK_Y))
    la = np.asarray(logs_im.split()[-1])
    logs_idx = quantize(logs_im, pal_h1, la)
    lh = np.asarray(logs_im.convert('HSV')).astype(np.int32)
    ember = (la > 128) & (lh[..., 2] > 150) & (lh[..., 1] > 120) & (lh[..., 0] < 40)
    logs_idx[ember] = EMBER0 + np.clip((lh[..., 2][ember] - 150) * 16 // 106, 0, 15)
    assets.append(Asset('logs', logs_idx, logs_x, logs_y))

    # cursors (drawn, UI colours)
    arrow = ["X..........", "XX.........", "XWX........", "XWWX.......", "XWWWX......",
             "XWWWWX.....", "XWWWWWX....", "XWWWWWWX...", "XWWWWWWWX..", "XWWWWWWWWX.",
             "XWWWWWXXXXX", "XWWXWWX....", "XWX.XWWX...", "XX..XWWX...", "X....XWWX..",
             ".....XWWX..", "......XX..."]
    hand = ["....XX.........", "...XWWX........", "...XWWX........", "...XWWX........",
            "...XWWXXX......", "...XWWXWWXXX...", "...XWWXWWXWWXX.", "XXXXWWXWWXWWXWX",
            "XWWXWWWWWWWWXWX", "XWWWWWWWWWWWWWX", ".XWWWWWWWWWWWWX", "..XWWWWWWWWWWWX",
            "..XWWWWWWWWWWX.", "...XWWWWWWWWWX.", "....XWWWWWWWX..", "....XWWWWWWWX..",
            "....XXXXXXXXX.."]
    tap = [".X...X...X.....", "..X.....X......", "....XX.........", "...XWWX........",
           "...XWWXXX......", "...XWWXWWXXX...", "...XWWXWWXWWXX.", "XXXXWWXWWXWWXWX",
           "XWWXWWWWWWWWXWX", "XWWWWWWWWWWWWWX", ".XWWWWWWWWWWWWX", "..XWWWWWWWWWWWX",
           "..XWWWWWWWWWWX.", "...XWWWWWWWWWX.", "....XWWWWWWWX..", "....XWWWWWWWX..",
           "....XXXXXXXXX.."]                      # the finger pressed down, with little tap marks
    grab = ["...XX.XX.XX....", "..XWWXWWXWWX.X.", "..XWWXWWXWWXXWX", "..XWWXWWXWWXWWX",
            "..XWWXWWXWWXWWX", "XXXWWWWWWWWWWWX", "XWWXWWWWWWWWWWX", "XWWWWWWWWWWWWWX",
            ".XWWWWWWWWWWWWX", "..XWWWWWWWWWWWX", "..XWWWWWWWWWWX.", "...XWWWWWWWWWX.",
            "....XWWWWWWWX..", "....XXXXXXXXX.."]                      # open hand, reaching
    fist = ["...............", "...XXXXXXXXX...", "..XWWXWWXWWXXX.", "..XWWXWWXWWXWWX",
            "XXXWWXWWXWWXWWX", "XWWXXXXXXXXXWWX", "XWWWWWWWWWWWWWX", ".XWWWWWWWWWWWWX",
            "..XWWWWWWWWWWWX", "..XWWWWWWWWWWX.", "...XWWWWWWWWWX.", "....XWWWWWWWX..",
            "....XXXXXXXXX.."]                      # closed hand, grasping
    for name, rows, px, py in (('c_grab', grab, 7, 5), ('c_fist', fist, 7, 5), ('c_tap', tap, 5, 0)):
        a = np.zeros((len(rows), len(rows[0])), np.uint8)
        for y, r_ in enumerate(rows):
            assert len(r_) == 15, (name, y)
            for x, ch in enumerate(r_):
                a[y, x] = {'X': 1, 'W': 5}.get(ch, 0)
        assets.append(Asset(name, a, 0, 0, px=px, py=py))
    for name, rows, px in (('c_arrow', arrow, 0), ('c_hand', hand, 5)):
        a = np.zeros((len(rows), len(rows[0])), np.uint8)
        for y, r in enumerate(rows):
            for x, ch in enumerate(r):
                a[y, x] = {'X': 1, 'W': 5}.get(ch, 0)
        assets.append(Asset(name, a, 0, 0, px=px, py=0))

    # ---- lighting weights (fire, tree, tv, glow) per palette index
    lite = np.zeros((256, 4), np.float32)
    cnt = np.zeros(256, np.float32)
    rid = room_idx.astype(np.int32)
    ok = ~excl
    for ch, W in enumerate((fireW, treeW, tvW, glowW)):
        np.add.at(lite[:, ch], rid[ok], W[ok])
    np.add.at(cnt, rid.ravel(), 1)
    for a in assets[1:]:
        if a.kind == 0:
            np.add.at(cnt, a.img.astype(np.int32).ravel(), 1)
    lite /= np.maximum(cnt, 1)[:, None]
    lite[:GEN0] = 0
    lite = np.clip(lite / max(1e-6, lite[GEN0:].max(0).max()) * 255, 0, 255).astype(np.uint8)

    # ---- hotspots
    for k, b in ROOM_HOT.items():
        hot.append(('h_' + k, sbox(b)))
    for k in ('reelwin', 'door', 'dooropen', 'lever', 'lamp', 'vu_l', 'vu_r', 'counter'):
        hot.append(('d_' + k, dbox(DECK_PARTS[k])))
    hot.append(('deckpanel', (DECK_X, DECK_Y, DECK_W, DECK_H)))
    hot.append(('rackpanel', (RACK_X, RACK_Y, RACK_W, RACK_H)))
    hot[:] = [hh if not hh[0].startswith('cat_fur') else hh for hh in hot]

    # ---- optional NES cartridge art (assets/source/nes/*.png), quantized to the 16-colour cartridge palette
    nes_dir = os.path.join(SRC, 'nes')
    if os.path.isdir(nes_dir):
        cart = np.array(NES_PAL, np.float32)
        for fn in sorted(os.listdir(nes_dir)):
            if not fn.lower().endswith('.png'):
                continue
            stem = os.path.splitext(fn)[0].lower()
            fw = fh = None
            m = __import__('re').match(r'(.+)_(\d+)x(\d+)$', stem)
            if m:
                stem, fw, fh = m.group(1), int(m.group(2)), int(m.group(3))
            im = Image.open(os.path.join(nes_dir, fn)).convert('RGBA')
            a = np.asarray(im).astype(np.float32)
            rgb_, al = a[..., :3], a[..., 3]
            magenta = (rgb_[..., 0] > 240) & (rgb_[..., 1] < 16) & (rgb_[..., 2] > 240)
            d = ((rgb_[:, :, None, :] - cart[None, None, :, :]) ** 2).sum(3)
            idx = (d.argmin(2) + 96).astype(np.uint8)
            idx[(al < 128) | magenta] = 0
            frames = [(0, 0, idx.shape[1], idx.shape[0])] if not fw else \
                [(x, y, fw, fh) for y in range(0, idx.shape[0] - fh + 1, fh) for x in range(0, idx.shape[1] - fw + 1, fw)]
            for k, (x, y, w, h) in enumerate(frames):
                nm = ('nes_%s' % stem) if not fw else ('nes_%s_%02d' % (stem, k))
                assets.append(Asset(nm[:15], idx[y:y + h, x:x + w].copy(), 0, 0))
            print('NES art:', fn, len(frames), 'frame(s)')

    # ---- optional painted room/cat art (assets/source/room, assets/source/deck) from Codex
    room_dir, deck_dir = os.path.join(SRC, 'room'), os.path.join(SRC, 'deck')
    def load_rgba(path):
        im = Image.open(path).convert('RGBA')
        a = np.asarray(im).copy()
        mag = (a[..., 0] > 235) & (a[..., 1] < 30) & (a[..., 2] > 235)
        a[mag, 3] = 0
        im = Image.fromarray(a, 'RGBA')
        bb = im.split()[-1].point(lambda v: 255 if v > 100 else 0).getbbox()
        return im.crop(bb) if bb else im
    def add_rgba(name, im, x=0, y=0, px=0, py=0, dither=True):
        al = np.asarray(im.split()[-1])
        assets.append(Asset(name, quantize(im.convert('RGB'), pal_img, al, dither), x, y, px=px, py=py))
    cbx, cby, cbw, cbh = [h_[1] for h_ in hot if h_[0] == 'cat_box'][0]
    if os.path.isdir(room_dir):
        # fur statistics of the sleeping cat: every painted frame is colour-matched to her
        fur_px = reg_l[m_reg]
        fur_mean, fur_std = fur_px.mean(0), fur_px.std(0) + 1
        def frame_set(prefix):
            files = sorted((f for f in os.listdir(room_dir) if f.startswith(prefix) and f[len(prefix):-4].isdigit()),
                           key=lambda f: int(f[len(prefix):-4]))
            return [Image.open(os.path.join(room_dir, f)).convert('RGBA') for f in files]
        def match_colours(ims):
            arrs = [np.asarray(i).astype(np.float32) for i in ims]
            px = np.concatenate([a_[a_[..., 3] > 128][:, :3] for a_ in arrs])
            if len(px) < 50: return ims
            m_, s_ = px.mean(0), px.std(0) + 1
            out = []
            for a_ in arrs:
                rgbp = (a_[..., :3] - m_) / s_ * fur_std + fur_mean
                a_[..., :3] = np.clip(rgbp * 0.7 + a_[..., :3] * 0.3, 0, 255)
                out.append(Image.fromarray(a_.astype(np.uint8), 'RGBA'))
            return out
        # (no separate carrying frames: the program draws the picture she carries onto the walk frames)
        # Scaled by the room's own scale, with the moving sets corrected: see CAT_SET_K.
        for tag, prefix in (('cw', 'cat_walk_'), ('cr', 'cat_rise_'), ('cl', 'cat_liedown_'),
                            ('cf', 'cat_walkfront_'), ('cb', 'cat_walkback_')):
            ims = frame_set(prefix)
            if not ims: continue
            ims = match_colours(ims)
            bb = None
            for im in ims:      # one crop for the whole set so frames never jump
                b_ = im.split()[-1].point(lambda v: 255 if v > 100 else 0).getbbox()
                if b_: bb = b_ if bb is None else (min(bb[0], b_[0]), min(bb[1], b_[1]), max(bb[2], b_[2]), max(bb[3], b_[3]))
            k_ = SCALE * CAT_SET_K.get(tag, 1.0)
            for k, im in enumerate(ims):
                if tag in ('cr', 'cl'): continue   # src/catgait.c draws her getting up and lying down
                if k: continue                     # only the first picture: catgait.c draws the rest of each walk from it
                im = im.crop(bb)
                im = im.resize((max(1, int(round(im.size[0] * k_))), max(1, int(round(im.size[1] * k_)))), Image.LANCZOS)
                add_rgba('%s_%d' % (tag, k), im, px=im.size[0] // 2, py=im.size[1] - 1)
            print('room art: %s %d frames, %dx%d' % (prefix, len(ims), int((bb[2] - bb[0]) * k_), int((bb[3] - bb[1]) * k_)))
        # cat_eyesopen.png and cat_headturn.png are deliberately not built: they were separate
        # drawings of the cat, a different shape and height from the sleeping frames, and swapping
        # one in to wake her made her change size.  She opens her eyes in place now (props.c).
        for fn, nm in ():      # cat_stand.png: catgait.c draws her standing
            fp = os.path.join(room_dir, fn)
            if not os.path.exists(fp): continue
            im = match_colours([load_rgba(fp)])[0]
            if nm == 'cat_standp':
                im = im.resize((int(im.size[0] * SCALE), int(im.size[1] * SCALE)), Image.LANCZOS)
                add_rgba(nm, im, px=im.size[0] // 2, py=im.size[1] - 1)
            else:   # curled poses: same footprint as the sleeping cat
                im = im.resize((cbw, int(im.size[1] * cbw / im.size[0])), Image.LANCZOS)
                # same firelit palette entries as the sleeping cat, so she is lit (and flickers) the same
                assets.append(Asset(nm, quantize(im.convert('RGB'), pal_h1, np.asarray(im.split()[-1])), cbx, cby + cbh - im.size[1]))
            print('room art:', fn)
        # photos: fitted onto garland cards (tilt from the card's own shape), plus the kitten photo
        def card_fit(k, photo):
            a_ = next(x for x in assets if x.name == 'w_' + k)
            m = a_.img != 0
            ys_, xs_ = np.nonzero(m)
            cy_, cx_ = ys_.mean(), xs_.mean()
            cov = np.cov(np.vstack([xs_ - cx_, ys_ - cy_]))
            ang = 0.5 * math.atan2(2 * cov[0, 1], cov[0, 0] - cov[1, 1])
            if abs(ang) > math.pi / 4: ang -= math.copysign(math.pi / 2, ang)
            ca_, sa_ = math.cos(ang), math.sin(ang)
            u = (xs_ - cx_) * ca_ + (ys_ - cy_) * sa_; v = -(xs_ - cx_) * sa_ + (ys_ - cy_) * ca_
            w_, h_ = int(u.max() - u.min()) + 1, int(v.max() - v.min()) + 1
            ph = photo.resize((max(2, w_), max(2, h_)), Image.LANCZOS).rotate(-math.degrees(ang), expand=True, resample=Image.BICUBIC)
            # the turned photo can be larger than the old card's sprite: grow the sprite so no corner is cut off,
            # and shift its position and pivot so it hangs in the same place
            left, top = int(cx_ - ph.size[0] / 2), int(cy_ - ph.size[1] / 2)
            ox_, oy_ = min(0, left), min(0, top)
            cw2 = max(a_.img.shape[1], left + ph.size[0]) - ox_; ch2 = max(a_.img.shape[0], top + ph.size[1]) - oy_
            canvas = Image.new('RGBA', (cw2, ch2), (0, 0, 0, 0))
            canvas.paste(ph, (left - ox_, top - oy_), ph)
            al = np.asarray(canvas.split()[-1]).copy()
            a_.img = quantize(canvas.convert('RGB'), pal_img, al)
            a_.x += ox_; a_.y += oy_; a_.px -= ox_; a_.py -= oy_
            hot.append(('repl_' + k, (0, 0, 1, 1)))
            print('photo on', k)
        for fn, k in (('photo_santa.png', 'card2'), ('photo_mrsclaus.png', 'card1'), ('photo_elf.png', 'card4')):
            fp = os.path.join(room_dir, fn)
            if os.path.exists(fp): card_fit(k, Image.open(fp).convert('RGBA'))
        fp = os.path.join(room_dir, 'photo_kitten.png')
        if os.path.exists(fp):
            im = Image.open(fp).convert('RGBA').resize((40, 50), Image.LANCZOS)
            add_rgba('w_kitten', im, px=20, py=25)
            print('room art: photo_kitten.png')
        gx, gy, gw, gh = sbox(ROOM_HOT['gift0'])
        for fn, nm in (('present_open.png', 'present_open'), ('snackbag.png', 'snackbag'), ('undies.png', 'undies')):
            fp = os.path.join(room_dir, fn)
            if not os.path.exists(fp): continue
            im = load_rgba(fp)
            tw = gw + 10 if nm == 'present_open' else 26 if nm == 'undies' else 24
            im = im.resize((tw, int(im.size[1] * tw / im.size[0])), Image.LANCZOS)
            if nm == 'present_open': add_rgba(nm, im, gx - 5, gy + gh - im.size[1])
            elif nm == 'undies': add_rgba(nm, im, 0, 0, px=im.size[0] // 2, py=im.size[1] // 2)
            else: add_rgba(nm, im, gx + gw // 2 - im.size[0] // 2, gy - im.size[1] + 8)
            print('room art:', fn)
        # the window visitors' painted parts (src/critters.c poses them on a skeleton): packed as painted, at 1x
        for fn, nm in (('squirrel_parts.png', 'cr_sq'), ('bird_parts.png', 'cr_bird')):
            fp = os.path.join(room_dir, 'critters', fn)
            if os.path.exists(fp): add_rgba(nm, Image.open(fp).convert('RGBA'), dither=False); print('room art: critters/' + fn)   # not load_rgba: it crops, and the part table needs the sheet as laid out
    fp = os.path.join(deck_dir, 'door_window_closed.png')
    if os.path.exists(fp):
        im = Image.open(fp).convert('RGBA')
        if im.size == (1448, 1086):
            db = DECK_PARTS['door']
            part = im.crop(db).resize(door_im.size, Image.LANCZOS)
            al = np.asarray(part.split()[-1])
            # the painted door does not line up exactly with the deck render, so the door is
            # still cut from the original render; only its window opening is taken from it
            print('deck art: door_window_closed.png (window size only)')

    # a little Dandy PC that comes out of a present and then sits on the floor: the way into the big PC view
    pcd = os.path.join(SRC, 'pc', 'pc_desk.png')
    if os.path.exists(pcd):
        mini = Image.open(pcd).convert('RGBA').crop((112, 4, 690, 468)).resize((100, 80), Image.LANCZOS)
        can = Image.new('RGBA', (108, 90), (0, 0, 0, 0))
        dsh = ImageDraw.Draw(can)
        dsh.ellipse([0, 70, 107, 89], fill=(58, 30, 26, 255))          # its shadow on the carpet
        can.paste(mini, (4, 0), mini)
        al_m = np.asarray(can.split()[-1])
        assets.append(Asset('pc_icon', quantize(can.convert('RGB'), pal_img, al_m, dither=False), 496, 506))
        hot.append(('h_pc', (496, 506, 108, 90)))
    # The PC's packing boxes, left on the floor once it is unwrapped: one upright, one on its side that the cat
    # moves into.  Painted versions in assets/source/room (box_upright.png, box_side_back.png, box_side_front.png,
    # the last two on the same canvas) replace these drawn ones when present.
    def box_art(fn, size, draw):
        fp_ = os.path.join(SRC, 'room', fn)
        if os.path.exists(fp_):
            print('room art:', fn)
            return Image.open(fp_).convert('RGBA').resize(size, Image.LANCZOS)      # whole canvas: the layers must stay registered
        im_ = Image.new('RGBA', size, (0, 0, 0, 0)); draw(ImageDraw.Draw(im_)); return im_
    CB, CBD, CBL, CIN = (178, 132, 84, 255), (124, 88, 52, 255), (208, 166, 112, 255), (44, 30, 24, 255)
    def d_up(d):
        d.polygon([(8, 30), (98, 30), (98, 97), (8, 97)], fill=CB); d.rectangle([8, 30, 98, 33], fill=CBD)
        d.polygon([(8, 30), (0, 8), (30, 14), (40, 30)], fill=CBL); d.polygon([(98, 30), (106, 6), (76, 12), (66, 30)], fill=CBL)
        d.polygon([(22, 30), (30, 2), (76, 2), (84, 30)], fill=CBD); d.rectangle([26, 18, 80, 30], fill=CIN)
        d.rectangle([50, 34, 56, 97], fill=CBL); d.rectangle([8, 94, 98, 97], fill=CBD); d.line([(98, 30), (98, 97)], fill=CBD)
        d.text((18, 50), 'DANDY', fill=CBD); d.text((62, 50), 'PC', fill=CBD)
        d.line([(24, 84), (24, 70)], fill=CBD, width=2); d.polygon([(19, 72), (24, 64), (29, 72)], fill=CBD)
        d.line([(36, 84), (36, 70)], fill=CBD, width=2); d.polygon([(31, 72), (36, 64), (41, 72)], fill=CBD)
    def d_sb(d):                       # on its side, open end toward us: we look into it
        d.polygon([(6, 4), (182, 4), (176, 16), (12, 16)], fill=CBL)               # top face, seen from above
        d.rectangle([4, 10, 184, 100], fill=CB)
        d.rectangle([14, 18, 174, 96], fill=CIN)
        for k_ in range(10): d.rectangle([14 + k_ * 2, 18 + k_, 174 - k_ * 2, 20 + k_], fill=(44 + k_ * 3, 30 + k_ * 2, 24 + k_ * 2, 255))
        d.rectangle([4, 10, 184, 13], fill=CBD); d.line([(4, 10), (4, 100)], fill=CBD); d.line([(184, 10), (184, 100)], fill=CBD)
        d.polygon([(4, 16), (0, 30), (0, 92), (4, 100)], fill=CBD); d.polygon([(184, 16), (187, 30), (187, 92), (184, 100)], fill=CBD)   # side flaps, edge on
    def d_sf(d):                       # the bottom flap, lying toward us on the carpet
        d.polygon([(8, 96), (180, 96), (187, 107), (0, 107)], fill=CBL); d.line([(8, 96), (180, 96)], fill=CBD, width=2)
        d.text((70, 97), 'FRAGILE', fill=CBD)
    for nm_, fn_, sz_, dr_, pos_ in (('box_up', 'box_upright.png', (108, 98), d_up, (6, 498)),
                                     ('box_sb', 'box_side_back.png', (188, 108), d_sb, (610, 490)),
                                     ('box_sf', 'box_side_front.png', (188, 108), d_sf, (610, 490))):
        im_ = box_art(fn_, sz_, dr_)
        bb_ = im_.split()[-1].point(lambda v: 255 if v > 127 else 0).getbbox()
        add_rgba(nm_, im_.crop(bb_), pos_[0] + bb_[0], pos_[1] + bb_[1])
    hot.append(('h_boxcat', (624, 508, 160, 80)))                     # the inside of the box on its side
    hot.append(('h_boxup', (6, 498, 108, 98)))
    # SANTA BRO on a cartridge: it comes out of the present by the tree and then lies on the
    # carpet beside the console, where a click slots it in.  Painted art in
    # assets/source/room/cart_santabro.png replaces this drawn one when it is there.
    CG, CGD, CGL, CLB = (206, 198, 186, 255), (132, 126, 118, 255), (238, 234, 226, 255), (188, 40, 44, 255)
    def d_cart(d):
        d.polygon([(2, 10), (56, 10), (56, 42), (2, 42)], fill=CG)                  # the shell, seen from above
        d.polygon([(2, 10), (8, 2), (50, 2), (56, 10)], fill=CGL)                   # its sloped top edge
        d.rectangle([2, 39, 56, 42], fill=CGD); d.line([(56, 10), (56, 42)], fill=CGD)
        d.rectangle([8, 14, 50, 34], fill=CLB)                                      # the label
        d.rectangle([8, 14, 50, 17], fill=(240, 240, 240, 255))
        d.text((11, 19), 'SANTA', fill=(250, 240, 180, 255))
        d.text((11, 27), 'BRO', fill=(250, 240, 180, 255))
        d.ellipse([0, 40, 58, 47], fill=(58, 30, 26, 120))                          # its shadow on the carpet
    cart_im = box_art('cart_santabro.png', (58, 48), d_cart)
    cbb_ = cart_im.split()[-1].point(lambda v: 255 if v > 127 else 0).getbbox()
    add_rgba('cart_sb', cart_im.crop(cbb_), 248 + cbb_[0], 528 + cbb_[1])
    hot.append(('h_cart', (248, 528, 58, 48)))
    fp = os.path.join(SRC, 'room', 'gift1_open.png')                  # the present the PC comes out of, opened
    if os.path.exists(fp):
        gx, gy, gw, gh = sbox(ROOM_HOT['gift1'])
        im = load_rgba(fp)
        im = im.resize((gw + 10, int(im.size[1] * (gw + 10) / im.size[0])), Image.LANCZOS)
        add_rgba('gift1_open', im, gx - 5, gy + gh - im.size[1])
        print('room art: gift1_open.png')
    # TV glass: the quad in screen pixels relative to the TV rectangle, 1/16 pixel units (13 little-endian shorts)
    tx_, ty_, tw_, th_ = sbox(ROOM_HOT['tvscreen'])
    q_ = []
    for cx_, cy_ in TV_QUAD[:4]: q_ += [cx_ * SCALE - tx_, cy_ * SCALE - ty_]
    q_ += [b_ * SCALE for b_ in TV_QUAD[4:8]] + [TV_QUAD[8]]
    blob_ = struct.pack('<13h', *[int(round(v_ * 16)) for v_ in q_])
    assets.append(Asset('tv_quad', np.frombuffer(blob_, np.uint8).reshape(1, -1).copy(), 0, 0))
    assets += build_photos_dat(pal_full, palette)
    validate(assets, hot)
    build_pc_dat(pal_full, palette)
    # the song book rides along as a one-row "image" (LZMA shrinks the text well)
    import build_songs
    blob = build_songs.build()[0]
    open(build_songs.OUT, 'wb').write(blob)
    assert len(blob) < 65536, 'song book too large for one entry'
    assets.append(Asset('songs', np.frombuffer(blob, np.uint8).reshape(1, -1).copy(), 0, 0))
    print(f'song book: {len(blob)} bytes of text')
    # FM tunes: one entry per MIDI file, and the table src/music.c reads (tools/xm/fm_table.py)
    sys.path.insert(0, os.path.join(ROOT, 'tools', 'xm'))
    import fm_table, make_opl_bank
    fm_rows = fm_table.table()
    for r_ in fm_rows:
        assets.append(Asset(r_['asset'], np.frombuffer(r_['data'], np.uint8).reshape(1, -1).copy(), 0, 0))
    assets.append(Asset('fmtunes', np.frombuffer(fm_table.text(fm_rows).encode('ascii'), np.uint8).reshape(1, -1).copy(), 0, 0))
    make_opl_bank.main([], quiet=True)       # the instrument table in the program covers exactly these tunes
    print('FM tunes: %d, %d bytes of MIDI (%s)' % (len(fm_rows), sum(len(r_['data']) for r_ in fm_rows),
                                                  ', '.join(r_['name'] for r_ in fm_rows)))
    # the Dandy PC's disks: poems, stories and sing-along songs, wrapped to its 58-column screen
    import textwrap
    out_l, kind = [], ''
    for raw in open(os.path.join(SRC, 'pc', 'pc.txt'), encoding='utf8').read().split('\n'):
        if raw.startswith('#') and raw[1:2] in 'PSG' and raw[2:3] == ' ':
            kind = raw[1]; out_l.append(raw.replace(' | ', '|'))
        elif raw.startswith('#') or not kind:
            continue
        elif kind == 'G':
            if raw.strip(): out_l.append(raw.strip())
        elif not raw.strip():
            if out_l and out_l[-1] != '' and not out_l[-1].startswith('#'): out_l.append('')
        else:
            ind = len(raw) - len(raw.lstrip())
            out_l += textwrap.wrap(raw.strip(), 57 - ind, initial_indent=' ' * ind, subsequent_indent=' ' * (ind + (4 if kind == 'P' else 0))) 
    while out_l and out_l[-1] == '': out_l.pop()
    pct = ('\n'.join(out_l) + '\n').encode('ascii')
    assets.append(Asset('pctext', np.frombuffer(pct, np.uint8).reshape(1, -1).copy(), 0, 0))
    print(f'PC disks: {len(pct)} bytes of text')
    talk = open(os.path.join(SRC, 'talk', 'xmastalk.txt'), 'rb').read().replace(b'\r', b'')
    assets.append(Asset('talktxt', np.frombuffer(talk, np.uint8).reshape(1, -1).copy(), 0, 0))
    # Title assets carry their own palette and are restored independently when
    # entering/leaving the intro; never quantize them to the room palette.
    import json
    tr = os.path.join(SRC, 'title', 'reference_city')
    if os.path.exists(os.path.join(tr, 'manifest.json')):
        tm = json.load(open(os.path.join(tr, 'manifest.json')))
        fg = json.load(open(os.path.join(tr, 'foreground_layout.json')))
        positions = {p['id']: p['left'] for p in fg['landmarks']}
        # The nine landmarks use 26 colours between them.  Number those from 1 and ship them as
        # ti_pal; src/title.c puts the block wherever it has room (P_LM), so nothing of the
        # sky's or the tree's is overwritten the way a straight 96-entry copy did.
        seen, sprites = {}, []
        for entry in tm['landmarks']:
            k = entry['id']; im = Image.open(os.path.join(tr, 'landmark%d.png' % k))
            assert im.mode == 'P'
            a, pl = np.asarray(im), im.getpalette()
            out = np.zeros_like(a)
            for ci in np.unique(a):
                if ci: out[a == ci] = seen.setdefault(tuple(pl[int(ci)*3:int(ci)*3+3]), len(seen) + 1)
            sprites.append((k, out, entry['pivot']))
        assert len(seen) <= 26, 'the title has room for 26 landmark colours, not %d' % len(seen)
        for k, out, (px, py) in sprites:
            assets.append(Asset('ti_l%d' % k, out, x=positions[k], y=fg['baseline_y'], px=px, py=py))
        assets.append(Asset('ti_pal', np.array([c for rgb_ in seen for c in rgb_], np.uint8).reshape(1, -1)))
    write_dat(assets, hot, palette, lite)
    write_previews(assets, palette)


# ---------------------------------------------------------- window view ----
EVE_ATLAS = 'Christmas Eve pixel art sprite atlas.png'      # sleigh, skier (other rows not used)

def atlas_frames(path, row, scale):
    a = np.asarray(Image.open(os.path.join(SRC, path)).convert('RGB')).astype(np.int32)
    mag = (a[..., 0] > 170) & (a[..., 1] < 110) & (a[..., 2] > 170) & (a[..., 0] - a[..., 1] > 90)
    fringe = (a[..., 0] > 110) & (a[..., 2] > 110) & (a[..., 1] < a[..., 0] * 0.6) & (a[..., 0] > a[..., 2] * 0.75)
    obj = ~(mag | fringe)
    ys = np.nonzero(obj.any(1))[0]
    bands = []; st = pv = ys[0]
    for y in ys[1:]:
        if y > pv + 6: bands.append((st, pv)); st = y
        pv = y
    bands.append((st, pv))
    y0, y1 = bands[row]
    band = obj[y0:y1 + 1]
    xs = np.nonzero(band.any(0))[0]
    segs = []; st = pv = xs[0]
    for x in xs[1:]:
        if x > pv + 12: segs.append((st, pv)); st = x
        pv = x
    segs.append((st, pv))
    frames = []
    for x0, x1 in segs:
        rgb = a[y0:y1 + 1, x0:x1 + 1].astype(np.uint8)
        al = (obj[y0:y1 + 1, x0:x1 + 1] * 255).astype(np.uint8)
        im = Image.fromarray(np.dstack([rgb, al]), 'RGBA')
        im = im.resize((max(1, int(im.size[0] * scale)), max(1, int(im.size[1] * scale))), Image.LANCZOS)
        frames.append(im)
    # same canvas for the whole row so frames do not jump
    w = max(f.size[0] for f in frames); h = max(f.size[1] for f in frames)
    out = []
    for f in frames:
        c = Image.new('RGBA', (w, h), (0, 0, 0, 0)); c.paste(f, ((w - f.size[0]) // 2, h - f.size[1]), f); out.append(c)
    return out

def eye_cursor():
    """The eye cursor shown over the room window, cut from the cursor sheet."""
    cur = Image.open(os.path.join(SRC, 'Retro DOS arrow and eye cursors.png')).convert('RGBA')
    al = np.asarray(cur)[..., 3] > 100
    xs = np.nonzero(al.any(0))[0]
    mid = (xs.min() + xs.max()) // 2
    sub = cur.crop((mid, 0, cur.size[0], cur.size[1]))
    sub = sub.crop(sub.split()[-1].point(lambda v: 255 if v > 100 else 0).getbbox())
    return sub.resize((30, max(1, int(sub.size[1] * 30 / sub.size[0]))), Image.NEAREST)

def validate(assets, hot):
    names = set()
    groups = {}
    for a in assets:
        assert a.name not in names, 'duplicate ' + a.name
        assert len(a.name) < 16, a.name
        names.add(a.name)
        h, w = a.img.shape
        assert w > 0 and h > 0, a.name
        assert 0 <= a.px <= w and 0 <= a.py <= h, 'pivot outside ' + a.name
        if a.name.startswith(('g_', 't_', 'k_')):
            g = a.name.rsplit('_', 1)[0] if not a.name.startswith('k_') else 'k_'
            groups.setdefault(g, set()).add((w, h) if not a.name.startswith(('k_', 't_')) else (0, 0))
    for g, dims in groups.items():
        assert len(dims) == 1, f'group {g} has mixed frame sizes {dims}'
    for n, (x, y, w, h) in hot:
        if n.startswith('cat_fur'): continue
        assert 0 <= x and 0 <= y and x + w <= SCREEN_W and y + h <= SCREEN_H, ('hotspot off screen', n, x, y, w, h)
    print(f'validated {len(assets)} images in {len(groups)} sprite groups, {len(hot)} hotspots')
    print(f'dither specks replaced: {SPECKS[0]}')
    print(f'source magenta specks replaced: {DEMAG[0]}')

# Frames that are alike enough to be worth compressing as one blob.  Everything not
# matched here is still compressed on its own.
DAT_GROUPS = [
    (r'^ti_', 'titlecity'),
    (r'^c[rlwbf]_\d+$', 'catwalk'), (r'^cat_', 'catsleep'),
    (r'^g_\d+h?$', 'digits'), (r'^(o|ob)_', 'orn'),
    (r'^k_\w+_(up|dn)$', 'keys'), (r'^w_\d$', 'spines'), (r'^t_\d$', 'tspines'),
    (r'^nes_', 'nes'), (r'^(w_card\d|w_photo\w|w_kitten)$', 'wallart'),
    (r'^lt_', 'pcprogs'), (r'^pc_disk\d$', 'disks'), (r'^s_sleigh\d$', 'sleigh'),
    (r'^c_(arrow|hand|tap|grab|fist)$', 'cursors'),
    (r'^(gift\w*|present\w*|box_\w+|snackbag|cart_sb|undies)$', 'gifts'),
]

def write_dat(assets, hot, palette, lite, path=None):
    """Write a .DAT.  Three things keep it small, none of which changes a pixel:

    * frames that are byte-for-byte the same are written once and then aliased
      (an 'alias' entry, type 3, whose raw field says how many image entries back
      the pixels are);
    * frames of one animation are compressed together as a single LZMA blob
      instead of each starting from an empty dictionary, which is worth 20-60%
      on a group (a 'group' entry, type 2, followed by members with comp = 0);
    * everything else is compressed on its own as before.

    src/dat.c reads all three.
    """
    LZ = dict(format=lzma.FORMAT_RAW, filters=[{'id': lzma.FILTER_LZMA1,
              'preset': 9 | lzma.PRESET_EXTREME, 'lc': 3, 'lp': 0, 'pb': 0, 'dict_size': 1 << 20}])

    def head(name, typ, x, y, w, h, px, py, raw, comp):
        return struct.pack('<16sHhhHHhhII', name.encode(), typ, x, y, w, h, px, py, raw, comp)

    raws = {a.name: np.ascontiguousarray(a.img, np.uint8).tobytes() for a in assets}
    order = {}                                   # group name -> [asset, ...]
    loose = []
    for a in assets:
        g = next((g for pat, g in DAT_GROUPS if re.match(pat, a.name)), None)
        if g is None: loose.append(a)
        else: order.setdefault(g, []).append(a)

    entries, raw_total, comp_total = [], 0, 0
    first, nimg = {}, [0]                        # pixel bytes -> its position among image entries

    def emit(seq, grouped):
        nonlocal raw_total, comp_total
        out, blob = [], b''
        for a in seq:
            raw = raws[a.name]
            h, w = a.img.shape
            raw_total += len(raw)
            if raw in first:                     # an alias: say how many image entries back
                out.append(head(a.name, 3, a.x, a.y, w, h, a.px, a.py, nimg[0] - first[raw], 0))
            elif grouped:
                first[raw] = nimg[0]
                out.append(head(a.name, 0, a.x, a.y, w, h, a.px, a.py, len(raw), 0))
                blob += raw
            else:
                first[raw] = nimg[0]
                comp = lzma.compress(raw, **LZ)
                comp_total += len(comp)
                out.append(head(a.name, 0, a.x, a.y, w, h, a.px, a.py, len(raw), len(comp)) + comp)
            nimg[0] += 1
        return out, blob

    out, _ = emit(loose, False)
    entries += out
    for g, seq in order.items():
        out, blob = emit(seq, True)
        if not blob:                             # every member turned out to be an alias
            entries += out
            continue
        comp = lzma.compress(blob, **LZ)
        comp_total += len(comp)
        entries.append(head('@' + g, 2, 0, 0, 0, 0, 0, 0, len(blob), len(comp)) + comp)
        entries += out
    for n, (x, y, w, h) in hot:
        entries.append(head(n, 1, x, y, w, h, 0, 0, 0, 0))
    pal = bytes(v for c in palette for v in c)
    data = b'XM26' + struct.pack('<HH', 3, len(entries)) + pal + lite.tobytes() + b''.join(entries)
    path = path or os.path.join(OUT, 'XMAS.DAT')
    open(path, 'wb').write(data)
    print(f'{os.path.basename(path)} {len(data)} bytes (images {raw_total} raw -> {comp_total} lzma, '
          f'{len(order)} groups)')

def write_previews(assets, palette, prefix=''):
    flat = [v for c in palette for v in c]
    full = Image.new('P', (SCREEN_W, SCREEN_H)); full.putpalette(flat)
    for a in assets:
        if a.name.startswith('ti_'): continue
        im = Image.fromarray(a.img, 'P'); im.putpalette(flat)
        im.save(os.path.join(PREV, prefix + a.name + '.png'))
    if prefix:
        return
    # composite previews of the room and of each overlay
    def comp(names, out):
        canvas = np.array(Image.open(os.path.join(PREV, 'room.png')))
        for n in names:
            a = next(x for x in assets if x.name == n)
            h, w = a.img.shape
            reg = canvas[a.y:a.y + h, a.x:a.x + w]
            m = a.img != 0
            reg[m] = a.img[m]
        im = Image.fromarray(canvas, 'P'); im.putpalette(flat)
        im.convert('RGB').save(os.path.join(PREV, out))
    comp(['logs'], '_room.png')
    comp(['deck', 'd_doorwin', 'k_play_dn'], '_deck.png')
    im = Image.open(os.path.join(PREV, '_room.png')).convert('RGB')
    d = ImageDraw.Draw(im)
    for k, b in ROOM_HOT.items():
        x, y, w, h = sbox(b)
        d.rectangle((x, y, x + w - 1, y + h - 1), outline=(0, 255, 0))
        d.text((x + 2, y + 1), k, fill=(255, 255, 0))
    im.save(os.path.join(PREV, '_hotspots.png'))

if __name__ == '__main__':
    main()
