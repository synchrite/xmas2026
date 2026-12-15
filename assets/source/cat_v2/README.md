# Approved tabby source archive

These are the approved cat graphics from the earlier art work, transferred from
the Katmai sprite folders to their intended project, XMAS 2026. Nothing from the
Katmai game implementation is used. Original paintings and the legacy cat source
files elsewhere in this repository remain untouched; Git revision `a48b4d3`
preserves the previous complete runtime design.

- `active`: refined dark eyes, slit blink, walking, running, grooming and the
  complete-body head-down feeding animation. Original feeding study in `source/`.
- `sleep`: grounded head, fixed head pixels, small chest and ear patches.
  Original grounded sleeping artwork in `source/`.
- `transitions`: approved stepping turn and lie-down sequence. Rising reverses
  the lie-down frames.

The 96-pixel PNG manifests are self-contained source packs. Patch application is
**rectangle replacement**, including transparent pixels, rather than alpha-over.
The old raw binary exports and 64-pixel duplicates are deliberately omitted.
Use PNG paths in these manifests. Index 0 is transparent.

`tools/build_cat.py` converts only the clips used by the current game, once at
native 2x nearest-neighbour scale, into tightly cropped indexed sprites. Each frame
keeps its original ground pivot, including the feeding family's different pivot.
A pointwise grade separates gray-brown fur, dark stripes and pale highlights
from the orange rug. Sixteen scene palette entries are dedicated to fur so the
face keeps distinct shadow, midtone and highlight values. The main room uses
92 entries; the existing 30 hearth and six star entries retain their slots.
Reserved UI/fire/ember/bulb/TV slots are unchanged, and global warm firelight
still affects the cat. Native 2x scaling avoids uneven 1.5x pixel widths.
A fixed face mask separates the sleeping cheek/muzzle and closed eyelids without
changing registration or introducing head motion.
The wider dirty rectangles include every enlarged frame; box sleep keeps the
previous footprint with a 0.75 draw scale. Stable colour mapping prevents stationary fur from
changing between frames. XMAS.DAT groups and aliases compress shared pixels.

Runtime clips: sleeping/breathing/ear, standing, walking, running, stepping circle,
rise/lie, and ground eating before snack zoomies. Other approved clips remain here
for subsequent interaction work; they are not charged to the floppy.

The old bright procedural eyes are disabled. Sleep keeps the approved closed-eye
art even when the existing hover logic marks her alert; an approved registered
eyes-open sleep patch can restore that small visual response later.

Run `python tools/test_cat_assets.py`, then `sh build.sh`. Inspect actual DOS
screenshots as well as the converted previews in `assets/build/preview/`.
