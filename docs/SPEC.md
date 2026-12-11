# XMAS 2026 – working specification

Running record of what the program must do, collected from the project brief
(`AGENTS.md`) and every request since. Status: **done**, **partial**
(placeholder in place) or **todo**. Update this file whenever a spec changes.

## Platform and delivery
- DOS, Pentium class, VESA SVGA 800×600×256, 2 MB VRAM; fits a 1.44 MB floppy
  (currently 1.20 MB: `XMAS.EXE` + `XMAS.DAT`). **done**
- Built with DJGPP; CWSDPMI embedded; `sh build.sh`. Tested in DOSBox-X
  (`tools/dosbox-xmas.conf`, desktop shortcut "XMAS 2026"). **done**
- `XMAS.EXE /demo` clicks through the hotspots automatically (attract/test mode). **done**

## Setup, settings and the Esc menu – **todo**
- First boot shows a setup screen; choices are saved (e.g. `XMAS.CFG` next to the
  EXE) and reused on later runs, with a way back into setup.
- Esc opens a menu (instead of quitting straight away) with:
  - Print screen (save the current screen as an image file; optionally send to printer)
  - Reset (restart the scene/state)
  - Graphics mode: ASCII art (text mode), CGA, EGA, VGA, SVGA
  - Sound card settings (type, port, IRQ, DMA, high DMA; none/PC speaker)
  - Resume / Quit
- Menus are driven by arrow keys + Enter; mouse works too.
- Mouse: bundle an integrated CuteMouse driver (GPL; ship its source/notice) used
  when no mouse driver is loaded; without a mouse, arrow keys move the pointer.

## The room
- Fixed 1980s living room at night; only the fire, tree and TV light it (palette
  lighting per index). **done**
- Base image is the empty room render, relit to match the firelit render; cat, rack
  and stereo are layered on top. **done**
- Fireplace: static logs and embers, procedural flames (slowed down). **done**
- Snow only inside the window panes; click window for heavier snow. **done**
- Tree lights cycle by palette; click tree for light modes. **done**
- Ornaments each do something different: swing, shake, explode and reassemble,
  grow legs and dance, spin, hop, grow, ring, drip, light up with chimney smoke,
  fall and bounce, rocket off and return. **done**
- Greeting cards and the painting fall to the floor in a fluttering animation when
  clicked; clicking them on the floor puts them back. **done**
- Clickable extras with captions: stockings, bows, jar, ornament bowl, fireplace
  tools, presents, Santa/snowman glow, fire stoking. **done**
- TV channels: painted scene, bars, plasma scroller, yule log, NES input, off. **done**
- NES: click the console to power on/off (LED); click the controller to play. **done**

## The cat
- Sleeping cat breathes. **done**
- Petting her while asleep shows the Zzz animation; she keeps breathing. **done**
- The more pictures are on the floor, the more awake she gets (faster breathing,
  twitch, eyes open). **done (drawn eyes; art todo)**
- All pictures on the floor: she gets up, picks one up in her mouth, leaves the
  screen, comes back, lies down with a paw on it. Putting that one back sends her
  back to sleep. **partial – walking cat is a drawn placeholder**
- Present under the tree hides a bag of snacks: hover the closed present → her eyes
  open, head stays down; click → it opens; hover the snack bag → head turns toward
  it; click the bag → she eats. **partial – needs head-turn/eating art**
- Brushing her (needs a brush prop) and petting animations. **todo – art**

## Dandy Radio Corp deck
- Integrated 1970s amplified cassette deck close-up: counter, lamp, lever, door,
  six piano keys, twin VU meters, BASS/TREBLE/BALANCE, VOLUME; all animated. **done**
- Closed door keeps a metal door frame with a window; the cassette shows through it
  with a readable label, and the reels show only through the window. **done (better door art requested)**
- Tapes have two sides, about five songs each, at most five minutes per side; the
  counter runs per side and stops at the end; click the cassette in the open bay to
  flip it. **done**
- Tone controls really filter the sound; VU meters follow the music. **done**

## Tapes
- Nine tapes: Christmas 2026, XMAS 8-bit, Christmas 16-bit, Christmas 80s, Chinese
  New Year, Restaurant, XMAS Jazz, XMAS Rock, XMAS Talk. **done**
- Music is a synthesized arranger playing public-domain carols plus original
  pentatonic tunes, each tape in its own style. XM modules may replace it later. **done**
- Restaurant: dated early-90s easy-listening, the kind of music you'd hear in a US
  Chinese restaurant. **done**
- XMAS Talk: Dr. Sbaitso's voice saying lots about Christmas and reading one or two
  complete public-domain Christmas stories. **todo – decision pending (see below)**

## NES (Dandy Entertainment System) 4-in-1
- Original Christmas games in classic genres: side-scrolling platformer (two
  levels), falling-block puzzle, maze chase, rock shooter. **done**
- Cartridge art from `assets/source/nes/` is used automatically (Codex-made set for
  the platformer and title is in). **partial – other games still drawn in code**

## Art pipeline
- Source art in `assets/source/` is never modified; superseded art goes to
  `assets/source/archive/`. **done**
- Check existing assets first; new or changed art is produced with Codex CLI and
  listed in `docs/ART_REQUESTS.md`. **ongoing**

## Open decision: Dr. Sbaitso
SBTALKER (Creative's text-to-speech TSR) can be called from the program
(INT 2Fh, AX=FBFBh, function pointer at +4, text buffer at +20h). Options:
1. Record his voice offline in DOSBox and ship it in a second data file
   (`XMASTALK.DAT`, too big for the boot floppy for whole stories).
2. Ship SBTALKER and call it live (small, but Creative's driver, speaking
   blocks the animation, and the music pauses).
3. Our own Sbaitso-style voice reading the stories (fits, original voice).
