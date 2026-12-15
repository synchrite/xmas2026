# XMAS 2026 – art requests

Art the program can already use if it exists, or that would replace a placeholder.
**Check `assets/source/` first**; only request what is missing. New art goes in the
folders named below as PNG. Never overwrite approved source art: add new files,
and move superseded ones to `assets/source/archive/`.

All characters and designs must be **original**. The NES games are new games in
classic genres; do not copy Nintendo, Namco, Atari or any other company's
characters, sprites, levels or logos.

Run `sh build.sh` after adding art; the converter validates and packs it.

---

## 1. NES cartridge art → `assets/source/nes/`

The DES (Dandy Entertainment System) screen is **256×224**. Every pixel must use
one of these 16 colours (anything else is snapped to the nearest). Transparency:
alpha < 128 **or** pure magenta `#FF00FF`.

| # | RGB | name | | # | RGB | name |
|---|---|---|---|---|---|---|
| 0 | 0,0,0 | black | | 8 | 0,84,24 | dark green |
| 1 | 18,22,70 | night blue | | 9 | 140,82,30 | brown |
| 2 | 92,148,252 | sky blue | | 10 | 252,190,150 | skin |
| 3 | 252,252,252 | white | | 11 | 248,216,20 | yellow |
| 4 | 176,180,196 | light grey | | 12 | 248,124,30 | orange |
| 5 | 220,40,20 | red | | 13 | 30,90,240 | blue |
| 6 | 130,20,10 | dark red | | 14 | 90,210,252 | cyan |
| 7 | 20,170,40 | green | | 15 | 150,70,210 | purple |

A file named `name_WxH.png` is cut into W×H frames, left→right then top→bottom,
and becomes `nes_name_00`, `nes_name_01`, … Files without a size suffix stay whole.

### Santa's Snow Dash (side-scrolling platformer) – wired up already
| file | frames | notes |
|---|---|---|
| `santa_16x16.png` | 5: walk1, walk2, walk3, jump, hurt | small Santa, faces right, feet on the bottom row |
| `santabig_16x24.png` | 5: same poses | after drinking cocoa |
| `snowman_16x16.png` | 2: hop A/B | grumpy walking snowman enemy, faces left |
| `penguin_16x16.png` | 2: waddle A/B | fast sliding penguin, faces left |
| `cocoa.png` | 16×16 | power-up mug |
| `tiles_16x16.png` | 11: snow-topped ground, ground, gingerbread brick, gift block, used block, stone, chimney L, chimney R, chimney top L, chimney top R, candy cane | Level 1, Frosty Village |
| `cave_16x16.png` | same 11 tiles | Level 2, Icicle Caverns |
| `title.png` | 256×224 | menu screen; leave rows 60–150 between x 32–224 calm, menu text is drawn there |

Wanted later (not wired yet; name them like this): `bg_village.png` and
`bg_cave.png` (512×224 parallax strips), `goal.png` (tree flagpole + cottage, 96×160),
`debris_8x8.png`.

### Present Stack (falling-block puzzle)
`gift_8x8.png`: 7 wrapped-box cells (red, green, blue, yellow, purple, orange, cyan),
`well.png`: a brick chimney frame 104×184 around a 80×160 well.

### Cookie Maze (maze chase)
`mazesanta_8x8.png`: 8 frames (right/down/left/up × mouth open/closed),
`gremlin_8x8.png`: 4 colours × 2 frames, then scared ×2 and eyes-only ×1,
`hedge_8x8.png`: snowy hedge wall tiles (16 autotile variants),
`cookie.png` 4×4, `cane.png` 6×8.

### Snowball Storm (rock shooter)
`sleigh_16x16.png`: 16 rotations (0°, 22.5°, …), sleigh seen from above, front pointing right at 0°;
`ice_big.png` 48×48, `ice_mid.png` 24×24, `ice_small.png` 12×12 (3 variants each OK as `_WxH` sheets).

---

## 2. Room and cat → `assets/source/room/`
The replacement branch uses `assets/source/cat_v2/` for sleep/breath/ear,
walk/run, stepping turn, rise/lie and ground eating. The cat filenames below
describe the legacy request. A registered eyes-open patch on the new grounded
sleeping head is still needed for the hover response.

Match the existing room renders (1448×1086, same camera, lighting and painterly
pixel style as `Nine festive cassette cases.png`).

| file | what |
|---|---|
| `room_nocat.png` | the same room with **no cat**: clean rug where she sleeps |
| `room_nowallcards.png` | the same room with the six greeting cards **and** the framed lake painting removed (bare wall, twine still strung) |
| `cat_walk_*.png` | the tabby from the room, side view walking right, 6–8 frames, transparent background, same scale as in the room |
| `cat_carry_*.png` | walking with a greeting card in her mouth |
| `cat_stand.png`, `cat_liedown_*.png` | standing up from the curl / lying back down |
| `cat_headturn.png` | still curled, head turned right toward the snack present (hover on snacks) |
| `cat_eyesopen.png` | curled sleep pose, eyes open, head down (hover on the present) |
| `cat_eat_*.png` | eating from the snack bag |
| `cat_brush_*.png` | being brushed (and a `brush.png` prop somewhere in the room) |
| `cat_pet_*.png` | content/purring while petted (sleep pose, small ear/tail motion) |
| `cat_paw.png` | sleep pose with one front paw stretched forward onto a card |
| `present_open.png` | the green present under the tree, lid off, with a bag of cat snacks in it |
| `snackbag.png` | the bag on its own, transparent background |

Placeholders in the program now: the cat's patched-in rug and wall, a drawn
walking cat, drawn eyes, a drawn snack bag. They're replaced as soon as these exist.

---

## 3. Deck and tapes → `assets/source/deck/`
Match the existing Dandy deck renders (1448×1086, `Dandy radio with warm cassette backlight.png`
is the base; same camera so parts line up pixel for pixel).

| file | what |
|---|---|
| `door_window_closed.png` | the closed silver cassette door with a **large tinted glass window** built into it (metal frame all round, hinge at the bottom, screws), window interior left transparent; full deck canvas, transparent elsewhere |
| `door_window_glass.png` | glass reflections/tint for that window only, semi-transparent |
| `cassette_face.png` | a cassette seen straight on through the window: shell, blank label area, two hub openings, tape window; transparent background |
| `door_open_loaded.png` | open door with a cassette sitting in the bay (label area blank) |
| `label_<n>.png` | optional per-tape label art for the window, 420×70, n = 0..8 |

Placeholder in the program now: the door window is cut and bevelled in code and the
cassette is taken from another deck render.

## 4. Priority order for Codex
Done (2026-12-11): `cat_walk_0-5`, `cat_carry_0-5`, `cat_stand`, `cat_eyesopen`, `cat_headturn`,
`present_open`, `snackbag`, `deck/door_window_closed`.

1. `room/cat_liedown_*`, `cat_paw.png`
2. `deck/door_window_glass.png`
3. `room/cat_eat_*`
4. `room/room_nowallcards.png` (bare wall behind the cards and painting)
5. NES art for Present Stack, Cookie Maze, Snowball Storm (section 1)
6. `cat_brush_*`, `brush.png`, `cat_pet_*`
