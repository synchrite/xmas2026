# Active title graphics

At the owner's request, these are actual city background layers extracted from
their supplied SimCity SNES ROM, rather than approximations of its style. The
original title logo, prompt and credit sprites are not used. The ROM itself is
not part of this repository. Provenance and measurements are documented in
`docs/reference/simcity_layers.md`.

`near.png` and `far.png` preserve the original indexed building artwork, map
layout and window pixels. Their loops are 512 and 256 native pixels wide.
`sky.png` supplies the fixed sky/shore layer. `palette.bin` holds the exact first
96 title colours, separate from the room palette. Source pixels are not scaled
or re-quantized when packed into XMAS.DAT.

The nine `landmark*.png` modifications use Seattle silhouettes, neutral side and
roof facets, and the extracted window/wall motifs. They include the Space Needle,
Kingdome, Columbia Center, Smith Tower, Rainier Tower, 1201 Third Avenue, Two
Union Square, Seattle Municipal Tower and Pike Place Market. The market's red
pixels are its sign, not a red shadow.

`manifest.json` records registered floor pivots and layer timing. The whole near
layer and its landmark additions move together at 30 px/s; the far layer moves
at 15 px/s. The initial 15.7-second hold follows the measured cold-boot intro.
The Christmas heading, year, aurora and Santa remain separate runtime elements.

Reproduce from the local VRAM/CGRAM captures with
`python tools/import_title_reference.py <capture-folder>`, then build normally.
The six downtown towers (landmarks 2-7) were redrawn on 16 December 2026 from
photographs by `tools/title_towers.py`, all to one scale: Columbia Center's 933 ft
is 157 pixels. The previous six, with their layout, are in
`assets/source/archive/title_towers_v1/`. Columbia Center is black; the other five
share one set of evening blues taken from `near.png`. Do not run the import tool over them.
The independent original-drawing draft is retained in `../seattle/`, with its
earlier neon-edged draft archived under `assets/source/archive/`.

## Foreground spacing

`foreground_layout.json` is the active placement plan. The nine primary
landmarks occupy a separate 640-pixel loop, in their real order from north to south, with at least 14 pixels between
trimmed sprite bounds, including across the wrap seam. Pike Place Market
remains in the opening foreground group. No primary building overlaps another primary
building. The two dense original background layers retain their 512/256-pixel
loops and 30/15 px/s parallax. Foreground landmarks also move at 30 px/s.
