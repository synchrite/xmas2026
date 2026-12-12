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

Output in `dist/`: `XMAS.EXE` (CWSDPMI embedded), `XMAS.DAT` (art, songs and
scripts, LZMA-compressed), `PC.DAT` (Dandy PC art), the SBTALKER voice files, and
`XMAS2026.IMG`, a 1.44 MB floppy image holding all of it. The web version
(`docs/xmas.jsdos`, `docs/index.html`, `docs/player.html`) is rebuilt at the same time.

Optional: put `upx.exe` (github.com/upx/upx) in `tools/upx/` and the build packs `XMAS.EXE`
to about half its size.

## Run

In DOSBox-X: `dosbox-x -conf tools/dosbox-xmas.conf` (run from `tools/`).
On real hardware: a VBE 1.2+ SVGA card with mode 103h (or pick VGA/EGA in setup),
a mouse driver (or the arrow-key cursor), and a Sound Blaster (runs silent without).
Switches: `/setup`, `/script FILE` (timed input script that saves
screenshots, used for testing), `/perf` (frame timings to PERF.CSV).

## Controls

Left mouse button on everything. `C` Dandy PC, `D` stereo, `T` tapes, `Esc` closes a
close-up or opens the menu (`F10` too). In the games: arrows, Z, X, Enter.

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
| `src/music.c` / `src/speech.c` / `src/talker.c` | song-book arranger and synth, fallback formant voice, live SBTALKER voice |
| `src/props.c` | ornaments, wall cards, the cat, the snack present, treetop star |
| `src/games.c` / `src/pc.c` / `src/crt.c` | the 4-in-1 cartridge, the Dandy PC and its five disks, the talk-tape monitor |
| `src/menu.c` / `src/config.c` | Esc menu, first-run setup, `XMAS.CFG` |
| `tools/build_songs.py`, `tools/package.py`, `tools/build_player.py` | song book, floppy image + web bundle, browser song player |
| `src/fm.c` + `tools/xm/dos/midiplay.c` | Winter Harvest on the card's FM chip (first song of the 16-bit tape) |
| `tools/xm/` | Winter Harvest XM/MIDI pipeline |

Palette: 0 transparent, 1-15 UI, 16-47 fire, 48-63 embers, 64-87 tree bulbs, 88-95 CRT,
96-111 TV/NES, 112-255 scene colours (108 general, 30 lit by the hearth, 6 by the star).

## Status

`docs/SPEC.md` lists every feature with its state and the known issues; `docs/ART_REQUESTS.md` lists art still wanted.
