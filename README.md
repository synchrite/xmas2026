# XMAS 2026

Interactive Merry Christmas 2026 demo for Pentium-era DOS: VESA 800x600x256,
Sound Blaster 16, mouse. See `AGENTS.md` for the original brief, **`docs/SPEC.md`
for the full working spec and status**, `docs/ART_REQUESTS.md` for art still
needed, and `ARTWORK.md` for the source art inventory.

## Build

Needs DJGPP (GCC for DOS, e.g. `C:\djgpp` from andrewwutw/build-djgpp) and
Python 3 with Pillow and numpy.

```sh
sh build.sh              # convert art + compile
sh build.sh --no-assets  # compile only
```

Output in `dist/`: `XMAS.EXE` (CWSDPMI embedded, no extra files needed) and
`XMAS.DAT` (all art, deflate-compressed). Together about 1.03 MB, fits a 1.44 MB floppy.

## Run

In DOSBox-X: `dosbox-x -conf tools/dosbox-xmas.conf` (run from `tools/`).
On real hardware: a VBE 1.2+ SVGA card with mode 103h, a mouse driver, and
`BLASTER` set for sound (it runs silent without it). `XMAS.EXE /demo` clicks
through the hotspots automatically.

## Controls

Left mouse button. In the room: TV (channels), NES (game channel), cassette rack
(tape selection), stereo on the TV (Dandy deck close-up), ornaments, star,
Chinese plaque, tree (light modes), Santa/snowman (glow), fire (stoke), window
(snowfall), cat. On the deck: power lever, six piano keys, knobs (click a side
or drag). `ESC` closes a close-up or quits. `D` and `T` open the deck and the tape rack.

## Layout

| Path | What |
|---|---|
| `assets/source/` | approved source artwork (never modified) |
| `tools/build_assets.py` | converts source art into the shared palette, sprites, hotspots -> `assets/build/XMAS.DAT` (+ previews) |
| `src/platform.c` | VESA (LFB or banked), DAC, mouse, ROM font, timer |
| `src/gfx.c` | clipped blits, dirty rectangles |
| `src/room.c` | coded fire, window-masked snow, tree-light DAC cycling, TV channels, room lighting |
| `src/deck.c` / `src/rack.c` | Dandy Radio Corp deck and tape-selection close-ups |
| `src/sb.c` / `src/audio.c` | SB16 auto-init DMA; mixer with bass/treble/balance/volume and VU |
| `src/music.c` / `src/speech.c` | tape arranger (placeholder for XM modules), formant speech for XMAS TALK |

Palette: 0 transparent, 1-15 UI, 16-47 fire, 48-63 embers, 64-87 tree bulbs,
96-111 TV, 112-255 scene colours with per-index fire/tree/TV/glow lighting weights.

## Still placeholder

See the status markers in `docs/SPEC.md` and the list in `docs/ART_REQUESTS.md`.
