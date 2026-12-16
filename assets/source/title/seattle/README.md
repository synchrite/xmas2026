# Seattle title buildings

Original indexed pixel artwork in the visual style of the supplied SNES title
reference: flat facades, dense repeating window grids, neutral side/roof facets, repeated window motifs and tiny roof lamps.
The earlier neon-edged design is archived.

Landmarks: Space Needle, Kingdome, Columbia Center, Smith Tower, Rainier Tower
and 1201 Third Avenue, plus Two Union Square, Seattle Municipal Tower and
Pike Place Market. This is a stylized
historic Seattle composition including the Kingdome, rather than a modern
survey-accurate skyline.

`manifest.json` records dimensions, ground pivots, transparent index and layer
speeds. `near_layer.png` is a 512-pixel loop; `far_layer.png` is a 256-pixel loop.
The individual sprites and contact sheet use the title's own 256-entry palette.
The title palette is separate from the living-room palette.

This folder preserves the independent procedural design. The active title now
uses `../reference_city/`, combining these silhouettes with the actual extracted
city artwork per the owner's subsequent request. The draft shapes are drawn from `src/title.c` and
`src/title_skyline.h`; it does not load a separate image for every tower. The
PNGs are review/editing assets exported from the same code, rather than loaded individually by that draft. Changing a PNG alone does not change the game.

To regenerate: compile `tools/title_asset_export.c` with DJGPP, attach the normal
CWSDPMI stub, run the exporter in DOSBox with `dist/` mounted, then run
`python tools/pack_title_art.py`. Intermediate RAW files remain in ignored dist/.

No Nintendo screenshot pixels, extracted tiles, or ROM bytes are embedded in
these assets. The local extraction was used to measure construction and scroll
timing. See `docs/reference/simcity_layers.md` for the findings.
