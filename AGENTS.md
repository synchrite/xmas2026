# XMAS 2026

## Project
Interactive Merry Christmas 2026 demoscene floppy for Pentium-era DOS. Target VESA SVGA 800x600, 256 indexed colors, 2 MB VRAM and a 1.44 MB distribution floppy. High-detail period-appropriate dithered artwork; compress runtime assets and music.

## Scene
Fixed, centered 1980s living room at night. Closed window with snow outside behind CRT TV, vintage brick fireplace, sleeping cat on rug, Christmas tree with colored miniature bulbs and restrained tinsel, glowing Santa and snowman, subtle Chinese Christmas decorations, NES on floor, and wooden cassette rack. Only the fire, tree and TV light the room. Mouse hotspots activate ornaments, change TV channels and open tape selection and stereo controls.

## Audio
Nine cassette titles: Christmas 2026, XMAS 8-bit, Christmas 16-bit, Christmas 80s, Chinese New Year, Restaurant, XMAS JAZZ, XMAS ROCK and XMAS TALK. XM tracker tunes; TALK uses vintage speech synthesis for Merry Christmas 2026 and additional greetings. Wooden divider rack with horizontal tape spines and expanded selection view.

### Supplied tracker tunes
- The owner-supplied tracker modules in `gift/` and `gift/dl2/` are allowed in this Git project, including the MOD/XM archive collection and `Mart-ChippieNacht.xm`.
- Keep original module bytes, titles, composer credits, and available source/licence notes. This project allowance does not change the files' own licences.
- Keep cartridge dumps and generated audio previews out of Git. Adding tunes to the repository does not automatically select them for tapes or bundle them into the floppy or web player.

## Dandy Radio Corp
Integrated 1970s amplified cassette deck. Brushed metal and thick walnut ends; left mechanical three-digit counter, red power lamp and vertical lever; silver bottom-hinged cassette door with narrow reel window and amber backlight between reels; six piano keys EJECT, STOP, REW, PLAY, F.FWD, PAUSE. Twin needle-free VU meters above vertically stacked small BASS, TREBLE and BALANCE knobs and large VOLUME knob at right. No input selector or separate amplifier. Animate meter needles, knobs, reels, counter, door and keys independently.

## Rendering and assets
- Original art in assets/source; processed indexed assets separately.
- Shared scene palette with reserved color ramps for fire, embers, lights and TV.
- Prefer DAC palette updates, dirty rectangles, precomputed sprite frames and assembly blits.
- Fireplace uses static logs and embers with procedurally coded flames.
- Snow confined to window mask. Lighting changes restricted to affected material palette indices.
- Keep all sprite states registered; validate dimensions, pivots and transparent index.
- Original generated images are source art, not automatically DOS-ready.
- Archive superseded designs; do not overwrite approved artwork. Separate art from game logic.

