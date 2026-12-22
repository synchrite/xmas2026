Hazel firelight repaint, 2026-12-21

Run `python assets/source/room/critters/paint_critters.py` to repaint Hazel only.
Ruby's approved bird_parts.png is deliberately untouched. The previous (cooler) squirrel and its painter are in
assets/source/archive/critters_prefirelight/. Source rectangles, source joints, output registration and gait distances
are unchanged.

Hazel uses a warm taupe/agouti coat, russet head/flanks/haunches/legs, cream chin
and belly, dark turning edges and shaded far limbs. The tail has a darker
brown-grey core, fine longitudinal guard hairs and a pale warm silver fringe.
Colours are selected from the supplied general room palette before the normal
builder quantize() / Floyd-Steinberg / despeckle path. No runtime coat remap or
ordered dither remains. The final source has 15 visible palette colours, zero
quantization RGB error and no reserved grey pixels with the supplied palette.

firelight_palette.bin pins the supplied preview palette's general entries
112..255 for reproducible review. The available B7.BMP background is from an
older palette build; its own palette must not be used to quantize these source
colours when reviewing against the supplied palette. The preview defaults to
ROOM.BMP when present; otherwise it explicitly reports the B7.BMP background
fallback and uses this pinned palette for the visitors. --room and --palette
allow explicit captures/palettes. The fallback background retains its own RGB
appearance rather than being recoloured through the pinned palette.

Run `python tools/critters_preview.py`. This calls the actual builder quantizer
via AST and compiles/instruments the actual C rig. All generated files stay in
build/critters. Outputs include inroom.png, sheet.png, run_strip.png, bound.gif,
contacts.csv and paws.csv. Reviewed inroom.png at native 800x600 beside the cat
and checked the cat's supplied cw_0_4x.png reference.

Final DJGPP -Os code/data: 9,952 bytes (object file: 13,693 bytes).
BSS: 382,800 bytes. Source squirrel PNG: 5,669 bytes; indexed sheet: 5,376 raw,
908 bytes with the preview's default LZMA. This is not a whole-floppy size claim.
All 45 asset checks pass. Maximum planted heel slip 0.000002 px; raster paw
slip zero. API and measured 48/24/18 px cycle distances unchanged. All 18
cardinal motion/still frames and Ruby's portrait match the pre-repaint indexed
baseline byte for byte when using the supplied palette.
