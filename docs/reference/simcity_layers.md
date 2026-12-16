# SimCity SNES title construction and parallax

Measured from the owner's supplied 524,288-byte ROM using Mesen 2.1.1 on
15 December 2026. Internal title: SIMCITY. SHA-256:
`e9c0bc05511e05a0d7c3e7cc42e761e1e8e532d46f59b9854b6902e1a2e9dd0a`.
The file was initially supplied as simcity.sfc and then present as city.sfc.

## Verified layers

Mode 1, 256x224 output, 8x8 tiles, main-screen mask 0x17 (BG1/BG2/BG3/OBJ).

| Layer | Format | Map size | VRAM map address (word / byte) | Motion |
|---|---|---|---|---|
| BG1: near buildings and reflections | 4bpp | 64x64 tiles, 512x512 px | 0x6000 / 0xC000 | +0.5 px/frame scroll register |
| BG2: distant buildings | 4bpp | 32x64 tiles, 256x512 px | 0x5800 / 0xB000 | +0.25 px/frame |
| BG3: sky, stars and fixed elements | 2bpp | 32x64 tiles, 256x512 px | 0x5000 / 0xA000 | stationary |
| OBJ | 4bpp | hardware sprites | OAM dump | logo, prompt and credits |

Increasing scroll registers moves the buildings to the left. BG1/BG2 share
character base 0; BG3 uses word base 0x4000 (byte 0x8000). BG1 wraps visually
over 512 px; BG2 repeats after 256 px even though its scroll register is 9-bit.
The main/far speed ratio is exactly 2:1, approximately 30/15 px per second at
60 Hz. The register progression was checked on every frame from 1700 to 1820.
Scrolling begins around frame 942 in this cold-boot capture; earlier screenshots
have all three offsets zero. An initial interpretation based only on those early
snapshots was wrong: the buildings are backgrounds, not sprites.

## Building construction

Each 4bpp tile is 32 planar bytes. A 16-bit map word selects a 10-bit tile ID,
palette bank, priority and horizontal/vertical flip. The art reuses small window,
mullion, wall and roof pieces instead of keeping a full bitmap per building.

The captured near map uses 221 distinct nonzero tile IDs across 842 nonzero
cells; the far map uses 104 across 330 cells. The sky uses 23 across 583 cells.
Near/far building maps use palette banks 2 through 5. These counts describe the
captured title map, not every asset in the ROM.

Water reflections are built into the near map and therefore move with their
buildings. The sampled reflection band contains 275 vertically flipped cells;
94 of its 98 distinct tile IDs also occur above the shoreline. This is tile
reuse and flip flags, rather than a second freshly drawn city image each frame.

## Active XMAS 2026 implementation

At the owner's subsequent request, the active title now uses the actual decoded
city layers, not an approximation of their style. The layer PNGs and palette are
in `assets/source/title/reference_city/`. The original 512/256-pixel repeat widths
and 2:1 scroll ratio are preserved, with a 15.7-second initial hold. No resampling
or room-palette quantization is applied to the city pixels when packing them.

Nine Seattle modifications use the original facade/window motifs inside new
landmark silhouettes. Neutral side/roof facets supply depth without displaced
blue or red shadow silhouettes. The Space Needle, Kingdome, stepped Columbia
Center (formerly Bank of America Tower), Smith Tower, Rainier Tower, 1201 Third
Avenue, Two Union Square, Seattle Municipal Tower and Pike Place Market are
included. The two highlighted flat roof strokes were removed. Santa, the aurora,
Christmas heading and year are separate elements.

The original city layers provide the building density; the Seattle additions
move with the near layer. All title assets are compressed together in XMAS.DAT
so repeated tile/window pixels share the compression dictionary. The title owns
its palette and the room restores its independent palette afterwards.

## Extraction verification and limits

An isolated BG1 emulator screenshot was compared with the decoded near layer:
the 256x224 RGB reconstruction matches exactly using horizontal offset 428 and
source row 1. The completed screenshot and end-frame register snapshot can be
one scroll step apart. The SNES's first visible row also introduces a one-row
sampling offset. These details matter for pixel comparisons.

The ROM and full VRAM/CGRAM/OAM captures stay in the local simcity-analysis
folder, along with per-frame CSV traces. Selected extracted layers and the
Seattle modifications are included in the project at the owner's explicit
request to utilize those graphics. The original SimCity logo, prompt and credit
sprites are not used. This is a title-screen extraction, not a complete rip of
all gameplay assets or a traced ROM decompressor.

Reproduce the import using `tools/import_title_reference.py` with the user's local
Mesen captures. `manifest.json` records layer sizes, speeds and landmark pivots.

Format references: [SNES backgrounds](https://snes.nesdev.org/wiki/Backgrounds),
[Mesen Lua API](https://github.com/SourMesen/Mesen2/blob/master/UI/Debugger/Documentation/LuaDocumentation.json).
Columbia naming reference: [The Skyscraper Center](https://www.skyscrapercenter.com/building/building/611).
