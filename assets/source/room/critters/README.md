Hazel and Ruby, the window visitors

squirrel_parts.png (128x72) is written by `python paint_hazel.py`: Hazel the red squirrel in seven parts (body, head,
tail strip, upper arm, forearm and paw, thigh, shin and hind foot). Shapes are drawn four times over-size, lit as round
volumes from the upper left, and set in a few flat tones taken from firelight_palette.bin (the room's general colours),
with a dark rim, so the builder's quantizer has nothing to dither. Rectangles and joints must match the SQ table in
src/critters.c.

bird_parts.png (120x72) is written by `python paint_ruby.py` in the same manner: Ruby the cardinal's body, head, spread
wing, tail and her face from the front, for the BD table. Its colours are given as RGB, read off a screenshot of the built
program: firelight_palette.bin is older, and 111 of its 144 general colours are no longer the program's.
The earlier sheets and their painter are in assets/source/archive/critters_firelight_v2/ (critters_prefirelight/ before that).

`python tools/critters_preview.py` compiles the real rig on the host (MSVC) and writes build/critters/sheet.png,
inroom.png, run_strip.png and bound.gif, checking that planted paws do not slip.
