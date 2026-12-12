"""Touch-ups to Codex's second Dandy PC painting (raw copy kept in generated/pc_desk_v2_raw.png):
  1. desk: the keyboard, mouse and cable were pasted with their own patches of wood whose grain does
     not line up with the desk; the wood in those patches is replaced by the desk's own grain
  2. case: TURBO button over the key lock, speed display over the POWER button, HDD lamp over the
     power lamp; the stray strip beside the display is gone
  3. monitor: brightness/contrast knobs become thumb wheels peeking under the bezel; a power button
Writes assets/source/pc/pc_desk.png and updates pc_layout.json."""
import json, os
import numpy as np
from PIL import Image
from scipy import ndimage as ndi

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
RAW = os.path.join(ROOT, 'tools', 'codex_art', 'generated', 'pc_desk_v2_raw.png')
OUT = os.path.join(ROOT, 'assets', 'source', 'pc', 'pc_desk.png')
LAY = os.path.join(ROOT, 'assets', 'source', 'pc', 'pc_layout.json')
rng = np.random.default_rng(2026)
im = np.asarray(Image.open(RAW).convert('RGBA')).copy()
rgb = im[..., :3].astype(int)

# ---- 1. desk grain -------------------------------------------------------------------------
mx, mn = rgb.max(2), rgb.min(2)
sat = (mx - mn) / np.maximum(mx, 1)
thing = sat < 0.50                                   # beige plastic, grey cable, shading: not wood
thing = ndi.binary_opening(thing, iterations=1)
keep = ndi.binary_dilation(thing, iterations=4)      # keep contact shadows and rim light
def regrain(x0, y0, x1, y1, src):
    """replace the wood in [x0,x1) x [y0,y1) by the desk's grain; src(x) -> a clean column"""
    for y in range(y0, y1):
        for x in range(x0, x1):
            if not keep[y, x]:
                im[y, x, :3] = im[y, src(x), :3]
regrain(128, 482, 596, 592, lambda x: 127 - (x - 128) % 100 if x < 362 else 596 + (595 - x) % 16)   # around the keyboard
regrain(612, 494, 690, 590, lambda x: 700 + (689 - x))                                              # around the mouse
regrain(640, 462, 676, 494, lambda x: 700 + (689 - x))                                              # around the cable

# ---- helpers: fill with plastic sampled from clean pixels in the same row ------------------
def plastic(x0, y0, x1, y1, ref_cols):
    for y in range(y0, y1):
        ref = im[y, ref_cols, :3]
        im[y, x0:x1, :3] = ref[rng.integers(0, len(ref), x1 - x0)]

# ---- 2. the control panel -------------------------------------------------------------------
turbo = im[387:412, 535:566].copy()                  # TURBO label + button
tled = im[397:407, 566:582].copy()
hdd = im[387:407, 644:664].copy()                    # HDD label + lamp
ref = np.r_[582:587, 636:643, 532:535, 664:667]
plastic(532, 386, 667, 414, ref)
im[387:412, 544:575] = turbo                         # button centred over the key lock (x = 559)
im[397:407, 576:592] = tled
im[387:407, 642:662] = hdd                           # lamp over the green power lamp
DX, DY, DW, DH = 598, 392, 34, 20                    # display centred over the POWER button (x = 615)
im[DY - 2:DY + DH + 2, DX - 2:DX + DW + 2, :3] = (232, 218, 192)
im[DY - 2:DY + DH + 1, DX - 2:DX + DW + 1, :3] = (112, 92, 74)
im[DY - 1:DY + DH + 1, DX - 1:DX + DW + 1, :3] = (60, 44, 38)
im[DY:DY + DH, DX:DX + DW, :3] = (24, 6, 6)

# ---- 3. the monitor's chin -------------------------------------------------------------------
btn = im[428:447, 598:631].copy()                    # the case's POWER button, reused on the monitor
plastic(494, 344, 616, 367, np.r_[380:490])
im[346:365, 598:631] = btn
ink = (74, 58, 48)
def wheel(cx, icon):
    for x in range(cx - 13, cx + 14):                # a ribbed wheel edge in a notch under the bezel
        top = 365 + int(round(4 - np.sqrt(max(0, 16 * (1 - ((x - cx) / 13.5) ** 2)))))
        for y in range(363, 372):
            im[y, x, :3] = (52, 40, 34) if y < top else ((176, 166, 148) if (x // 2) % 2 else (104, 96, 84))
        im[363, x, :3] = (40, 30, 26)
    if icon == 'sun':
        for dx, dy in ((0, 0), (1, 0), (0, 1), (1, 1), (-2, 0), (3, 0), (0, -2), (1, -2), (0, 3), (1, 3), (-2, -2), (3, -2), (-2, 3), (3, 3)):
            im[355 + dy, cx + dx, :3] = ink
    else:                                            # contrast: a half-filled disc
        for dy in range(-2, 4):
            for dx in range(-2, 4):
                d = (dx - 0.5) ** 2 + (dy - 0.5) ** 2
                if d <= 7.5 and (dx <= 0 or d > 3.5): im[355 + dy, cx + dx, :3] = ink
wheel(520, 'sun'); wheel(562, 'half')

Image.fromarray(im).save(OUT)
lay = json.load(open(LAY))
lay.update({'turbo_button': [550, 396, 19, 17], 'turbo_led': [579, 400, 9, 4], 'speed_display': [DX, DY, DW, DH],
            'hdd_led': [646, 400, 9, 4], 'monitor_power': [598, 346, 33, 19], 'monitor_lamp': [641, 355, 10, 6]})
json.dump(lay, open(LAY, 'w'), indent=2)
print('wrote', OUT)
