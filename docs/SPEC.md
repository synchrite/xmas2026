# XMAS 2026 – working specification

What the program must do, collected from the project brief (`AGENTS.md`) and every
request since, with the current state of each item. Status words: **done**,
**partial**, **todo**, **open** (needs a decision). Rewritten after the full audit of
11 Dec 2026; update it whenever a spec changes.

"Checked" below means seen in DOSBox-X screenshots taken by the scripted audit
(`XMAS.EXE /script FILE`, see Testing). Nothing has been run on real hardware, and
sound has only been checked by meters and measurement, never by ear.

## Platform and delivery
- DOS, Pentium class, VESA SVGA 800×600×256, 2 MB VRAM, Sound Blaster, mouse. **done**
- One 1.44 MB floppy holds everything: `XMAS.EXE` (CWSDPMI embedded), `XMAS.DAT`,
  `PC.DAT`, `SBTALKER.EXE`, `REMOVE.EXE`, `XMASCAP.DRV`, `XMAS.BAT`, `README.TXT`;
  about 29 KB free. `dist/XMAS2026.IMG` / `docs/XMAS2026.IMG` is a FAT12 image with
  one FAT and a 32-entry root (valid, unusual). Not bootable: boot DOS, run XMAS.BAT.
  Checked mounted in DOSBox-X only. **done**
- Web: `docs/index.html` + `docs/xmas.jsdos` (js-dos) on GitHub Pages from branch
  `xmas-program`, https://synchrite.github.io/xmas2026/ . The page stamps the bundle
  address so browsers load the current build. F10 opens the menu there (Esc frees
  the browser's mouse). **done**
- Song player: `docs/player.html` (the music engine as WebAssembly). **done**
- Built with DJGPP: `sh build.sh` (`--no-assets` skips the art converter).
- Image quality is not traded for space: full resolution, Floyd-Steinberg dithering.
  Space comes from LZMA (own decoder), knob ring stored once + 16 cap frames, a
  trimmed C runtime, -Os, the talk script inside XMAS.DAT, undithered PC desk art.

## Setup, settings and the menu
- First start (no `XMAS.CFG`): blue text-mode setup screen; saved next to the EXE.
  `XMAS /SETUP` reopens it. Leaving it clears the screen and restores the cursor. **done, checked**
- Esc (F10 or F1 anywhere) opens the menu: Resume, Graphics mode, Sound, SB
  port/IRQ/DMA/high DMA, Apply sound settings, Mouse driver or arrow-key cursor,
  Save screenshot, Reset, Quit. Arrow keys + Enter or the mouse; a pointer resting on
  a row no longer takes the selection back from the keys. **done, checked**
- Graphics modes: SVGA 800×600×256, VGA 320×200×256, EGA 640×350×16 (dithered); the
  scene is always drawn at 800×600 and converted. Live switching checked.
  **done; known: menu text is unreadable in VGA 320×200**
- Screenshot: `XMASnnnn.BMP` next to the EXE. **done, checked**
- Reset restarts the program. **done, checked**
- Without a mouse (or when chosen) arrow keys move the pointer, Enter/Space click
  (press and release). The pointer does not move inside the PC view, so Dandy Paint
  needs a mouse. **partial**
- CuteMouse: loaded on start and unloaded on exit if `CTMOUSE.EXE` sits next to the
  EXE and no driver is present. **partial – CTMOUSE.EXE (GPL) not bundled; needs the
  owner's OK to download, plus licence/source notice. Untested.**
- `XMAS.CFG` values outside the menu's lists fall back to a listed value. **done**
- Ctrl+C no longer drops to DOS with the screen and sound card still set up. **done**

## The room
- Fixed 1980s living room at night, fire-lit render as the base. **done**
- Lighting is palette work only: 30 palette entries around the hearth (solid near the
  fire, thinning out in an ordered-dither pattern) and 6 behind the treetop star are
  rewritten each frame from the real flame level; the logs and every curled cat pose
  use the hearth entries. Light holds still while a close-up is open. **done, checked**
- Fireplace: static logs and embers, slow tame procedural flames; click to stoke. **done**
- Window: snow only on the glass; a small snowman outside; Santa's sleigh crosses
  every 40–80 s; click swings both sashes open for about 7 s (click again to shut)
  and snow blusters in; open-hand cursor that closes to a fist. **done, checked**
- Tree: bulbs cycle by palette; click for light modes; 13 ornaments each do their own
  trick. **done, checked**
- Treetop star: clicks step lights / off / lights + tape at 150 BPM / off. The tempo
  change is ignored on the XMAS TALK tape. **done, checked (tempo not heard)**
- Wall: painted bare wall with twine; six cards and the painting are sprites that
  flutter to the floor when clicked; clicking one on the floor hangs it back. **done, checked**
- Clickables with captions: stockings, bows, jar, ornament bowl, fire tools, three
  presents; Santa and snowman sparkle with a caption. **done, checked**
- TV: painted scene, colour bars, plasma scroller, game console, off; everything is
  masked to the rounded glass. Idle about 40 s → surfs to the console. **done, checked**
- NES: click the console for power (LED); click the controller to play. It starts
  switched off. **done, checked**
- A little Dandy PC on the wall shelf, the C key, or the talk tape's monitor opens
  the PC. **done, checked**
- Cursors: pointing hand over usable things, a double tap on click. **done**

## The cat
- Sleeps and breathes (up to 3 px); two Zzz's every 35–65 s; petting gives seven. **done, checked**
- Eyes open while the window is open and while the pointer is on the closed snack
  present; head turns to the snack bag when the pointer is on it; clicking the bag
  feeds her (caption only). The painted poses are lit like the sleeping cat. **done,
  checked; eating animation art todo**
- More pictures on the floor → more awake. All down: she stands up, walks off with
  one, comes back with a different photo, circles, lies down and guards it; hanging
  that one back sends her to sleep. **done, checked**
- Brushing (needs a brush prop). **todo – art**

## Dandy Radio Corp deck
- Counter, lamp, power lever, door, six keys, twin VU meters, bass/treble/balance and
  volume, all animated and all affecting the sound. **done, checked (sound not heard)**
- Cassette sits behind the door: label, side letter and reels show through the window.
- Two sides per tape, about five songs each, at most five minutes per music side;
  click the cassette in the open bay to flip it; click below it to change tapes.
- PLAY with the door open shuts the door and plays. **done, checked**

## Tapes and music
- Nine tapes: Christmas 2026, XMAS 8-bit, Christmas 16-bit, Christmas 80s, Chinese
  New Year, Restaurant, XMAS Jazz, XMAS Rock, XMAS Talk. All nine load and play. **done, checked**
- Music: built-in synth arranger playing the song book `assets/source/music/songs.txt`
  (47 songs: public-domain carols and hits, eight mash-ups, nine originals) in each
  tape's style. Copyrighted hits are not used. **done; the owner is choosing which
  songs stay (Restaurant tape is kept as is). awaiting picks**
- Winter Harvest (the owner's song) for the 16-bit tape: the XM module, the MIDI
  file, the pipeline (`tools/xm`, `docs/XM_TUNES.md`) and a 4.4 KB DOS MIDI driver
  for OPL2/OPL3/MPU-401 (`tools/xm/dos/midiplay.c`) are merged. The driver plays the
  tune in DOSBox-X in its own test program. **Not linked into XMAS.EXE and not on a
  tape yet. todo**
- XMAS Talk: Creative's SBTALKER speaks the script live through our mixer via our
  capture driver `XMASCAP.DRV`; about 20 % slower than its default; dad-joke
  interruptions; a CRT shows the words as they are spoken and glows with the voice.
  Script: `assets/source/talk/xmastalk.txt` (greetings, facts, A Visit from St.
  Nicholas, jokes, an original cat story, closing). A spoken side runs as long as its
  script (side A about 8½ minutes) rather than being cut at five. **done**
- Without SBTALKER the tape uses our own formant voice, one segment after another. **done**
- A second public-domain story (e.g. The Gift of the Magi). **todo – needs the text**

## NES (Dandy Entertainment System) 4-in-1
- Santa's Snow Dash (platformer, Codex art), Catch the Presents, Build a Snowman,
  Jingle Keys (three games for small children that cannot be lost and play
  themselves). Enter pauses; Enter on a game-over screen returns to the menu. **done, checked**

## Dandy PC
- Oak desk, horizontal desktop, large CRT, keyboard, mouse, printer, five floppies
  in front of the room (painted art in `PC.DAT`; drawn with plain shapes without it).
  BIOS screen, DANDY-DOS, splash, disk menu. Power button or Esc at the menu closes. **done, checked**
- Disks: 1 poems (five public-domain poems), 2 stories (three originals), 3 Dandy
  Paint, 4 Sing with Dr. Sbaitso (needs SBTALKER; says so if missing; the tape
  resumes afterwards), 5 Letter to Santa (F2 shows the letterhead page, always saves
  `LETTER.TXT`, prints to LPT1 if a printer is ready). **done, checked; printing to a
  real printer untested; singing not heard**

## Art pipeline
- Source art in `assets/source/` is never modified; superseded art goes to
  `assets/source/archive/`. New art is made with Codex CLI and listed in
  `docs/ART_REQUESTS.md`. No third-party characters: the two supplied polaroids of
  Nintendo characters stay out, as do the cola polar bear and the burglar duo from
  the Christmas Eve atlas.

## Testing
- `XMAS.EXE /script FILE` plays a timed input script (one step per line: `seconds
  command [arg]`; commands `click HOTSPOT`, `xy X,Y`, `move X,Y`, `key NAME`,
  `hold NAME`, `rel NAME`, `shot FILE.BMP`, `quit`) and saves real frames.
- `XMAS.EXE /demo` clicks through the room; `/pcdemo` walks the PC; `/musbench`
  times the music engine; `/perf` logs frame timings.

## Known issues (from the audit, not fixed)
- VGA 320×200: the menu and captions are unreadable at that size.
- A graphics mode is saved before it is tried; on a card that cannot do it the
  program exits and keeps failing until `XMAS /SETUP`.
- Write-protected floppy: settings, screenshots and LETTER.TXT fail silently, and DOS
  may show its critical-error prompt over the graphics screen.
- Letter printing sends about 1300 characters through the BIOS without checking
  the printer status; a printer going offline mid-page stalls the program.
- On exit the SB Pro stereo mixer bit and the original interrupt mask are not
  restored; an SB16 with High DMA set to none takes the SB Pro path, which a
  DSP 4.xx card may not honour. Untested on hardware.
- Reset leaves a loaded CuteMouse resident and nests one program copy per reset.
- SBTALKER capture holds about 7.7 s; the longest script sentences are near that.
- Sing-along lyrics are shown split into syllables; one poem title is cut off at
  the screen edge.
- Unused code left in place: WINDOW.DAT loader, snow level, star burst, a few
  music helpers used only by the player.
