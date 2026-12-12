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

## Setup, settings and the Esc menu
- First boot (no `XMAS.CFG`) shows a blue text-mode setup screen; choices are saved
  to `XMAS.CFG` next to the EXE and reused. `XMAS /SETUP` reopens it. **done**
- Esc opens the in-game menu (Esc again resumes; Esc still closes the deck/rack/NES
  first): Resume, Graphics mode, Sound on/off, SB port/IRQ/DMA/high DMA, Apply sound
  settings, Mouse driver vs arrow-key cursor, Save screenshot, Reset, Quit. Changes
  are saved immediately. **done**
- Print screen saves `XMASnnnn.BMP` (800×600, 256 colours) next to the EXE.
  Sending to a printer: **todo** (decide: LPT dot-matrix dump or file only).
- Graphics modes: SVGA 800×600×256, VGA 320×200×256, EGA 640×350×16 (dithered).
  CGA and ASCII modes were dropped. The scene is always drawn at 800×600 and
  converted when shown. Switchable live; saved by name in XMAS.CFG. **done**
- Menus work with arrow keys + Enter and with the mouse. **done**
- Without a mouse (or when chosen), arrow keys move the pointer and Enter/Space
  click. **done**
- CuteMouse: if no mouse driver is loaded and `CTMOUSE.EXE` sits next to the EXE,
  it is loaded on start and unloaded on exit. **partial – CTMOUSE.EXE (GPL) not yet
  bundled; needs download + licence/source notice**

## The room
- Fixed 1980s living room at night; only the fire, tree and TV light it. Lighting
  moves the whole scene palette evenly (warm fire pulse, faint TV/tree tint) and holds
  steady while a close-up is open; per-colour lighting made dithered dots flicker. **done**
- No sparkle: multi-frame sprites (the cat's breathing) are quantized once and
  animated in index space, so dithering never changes between frames. **done**
- Base image is the fire-lit room render (it looks clearly better than the relit
  empty room, which is now only used under the cat for when she gets up). **done**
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

## Looking out of the window
- Hovering the room's window shows the eye cursor; clicking it opens a full-screen
  view out of the window (`WINDOW.DAT`, its own 256-colour palette). **done**
- Animated on the glass only: drifting clouds, chimney smoke, the snowman's scarf in
  the wind, twinkling village lights, snowfall; a sleigh crosses the moon and a
  skier comes down the hill now and then. Clicks: snowman (gust), cottage (glow),
  moon (sleigh), village (skier), sky (snowfall level). Frame / Esc returns; the
  frame shows the green back-arrow cursor. **done**
- Not used: the polar bear on a cola can (too close to a soft-drink brand's ads)
  and the burglar pair with the van (too close to a famous film duo) from the
  Christmas Eve atlas, until redrawn as generic. **open**
- The view background is the clean plate with its painted bars removed, stored at
  half size and drawn 2x; the window frame (border + two mullions) is tiled at runtime
  from a 16×16 wood sprite with bevelled edges. **done**

## The cat
- Sleeping cat breathes. **done**
- Petting her while asleep shows the Zzz animation; she keeps breathing. **done**
- The more pictures are on the floor, the more awake she gets (faster breathing,
  twitch, eyes open). **done (drawn eyes; art todo)**
- All pictures on the floor: she stands up (animated), walks to one, picks it up in
  her mouth, walks off screen, comes back with a DIFFERENT photo, walks a lap around
  her spot and lies down (animated) with a paw on it. Painted frames are colour-
  matched to the sleeping cat. Putting that one back sends her
  back to sleep. **done (painted walk/carry cycles by Codex)**
- Present under the tree hides a bag of snacks: hover the closed present → her eyes
  open, head stays down; click → it opens; hover the snack bag → head turns toward
  it; click the bag → she eats. **partial – head-turn, eyes-open and open present painted; eating art todo**
- Brushing her (needs a brush prop) and petting animations. **todo – art**

- Treetop star: each click steps A, B, C, B: A = rainbow flashing + tree lights,
  B = off, C = lights + the playing tape sped up to 150 BPM. **done**
- Garland photos: original Santa, Mrs. Claus and elf snapshots (no third-party
  characters); captions carry no personal names. **done**

## Delivery
- Image quality is not traded for space: images keep full resolution and
  Floyd-Steinberg dithering. Lossless savings in place: LZMA (own decoder,
  src/lzma.c), rotated knob artwork (ring stored once + 16 cap frames), unused deck parts removed, EXE built with -Os.
- Floppy: everything except WINDOW.DAT (336 KB) fits, with 122 KB free; the window
  view is web-only until about 214 KB more is found (e.g. UPX-packed EXEs). **open**
- Unused window scenes are archived in `assets/source/archive/window_scenes/`.
- `dist/XMAS2026.IMG`: 1.44 MB FAT12 floppy (not bootable; boot DOS, run XMAS.BAT).
  CWSDPMI paging disabled so it runs without a C: drive. **done**
- Web: `docs/index.html` + `docs/xmas.jsdos` (js-dos), published with GitHub Pages
  at https://synchrite.github.io/xmas2026/ from the xmas-program branch. F10 opens
  the menu there because Esc releases the browser's mouse capture. **done**

## Dandy Radio Corp deck
- Integrated 1970s amplified cassette deck close-up: counter, lamp, lever, door,
  six piano keys, twin VU meters, BASS/TREBLE/BALANCE, VOLUME; all animated. **done**
- Closed door keeps a metal door frame with a window; the cassette shows through it
  with a readable label, and the reels show only through the window. **done (painted door by Codex)**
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

## XMAS TALK voice (live SBTALKER)
- Creative's SBTALKER (First Byte SmoothTalker) from the user's Dr. Sbaitso disk is
  loaded at start with our own output driver `XMASCAP.DRV` (tools/xmascap), which
  captures every speech sample into a DOS buffer instead of playing it. Our engine
  calls SBTALKER (INT 2Fh FBFBh, AL=7 speak) one sentence at a time and mixes the
  8.5 kHz voice through the deck, so tone controls, VU meters and music all work.
  **done**
- Script: `assets/source/talk/xmastalk.txt` → `XMASTALK.TXT` (10 tracks: greetings,
  facts, A Visit from St. Nicholas (1823, public domain) in full, jokes, an original
  story about the cat, closing). **done**
- Without SBTALKER.EXE the tape falls back to our own formant voice. **done**
- He interrupts himself with dad jokes, even mid-poem and mid-story (script lines
  starting with `~`). **done**
- Speaks about 20% slower than SBTALKER's default: the captured voice is time-
  stretched (WSOLA) so pitch and timbre stay the same (SBTALKER ignores its speed
  setting for English text). **done**
- While the tape plays, a beige "DANDY PC" CRT appears top right: each sentence
  types out word by word in time with the voice (current word brightest, asides in
  amber) and the phosphor and its halo glow with the voice's loudness. **done**
- Distribution: SBTALKER.EXE/REMOVE.EXE (Creative's files, from the owner's Dr. Sbaitso
  disk) ship on the floppy image and in the web bundle, at the owner's decision. **done**
- A second public-domain story (e.g. The Gift of the Magi, 1905) to add. **todo**

### Room window (replaces the close-up window view)
- No separate full-screen window view any more; WINDOW.DAT is gone. **done**
- A small original snowman stands outside, seen through the glass. **done**
- Santa's sleigh (moonlit silhouette from the Christmas Eve atlas) crosses the
  sky every 40-80 seconds. **done**
- Clicking the window swings both casement sashes outward on their hinges for
  about 7 seconds (click again to shut early); snow blusters in and drifts across
  the room. Curtains always stay in front. **done**

### Music engine, second pass
- Every song now has a two-bar introduction (its own last phrase), verses that grow
  (new lead instrument, harmony line, fuller band; the 80s and rock tapes go up a
  tone for the last verse), drum fills, and a held final chord. **done**
- New and reworked instruments: band-limited pulse/saw, string pad, FM electric
  piano and bass, brass, clarinet, upright bass, palm-muted guitar, sleigh bells,
  claps, gated snare, open hat; a small room reverb and a limiter. **done**
- Written chord charts for Hark the Herald, Angels We Have Heard, Auld Lang Syne
  and Carol of the Bells (were auto-harmonised). **done**
- Speed: music.c is built -O1 with a sine table and one-voice chords; `XMAS.EXE
  /musbench` writes MUSBENCH.LOG (20 s of each tape renders in 0.5-2.3 s in
  DOSBox-X). **done**
- `build/preview/tapes_preview.mp3`: 40 s of each tape, rendered offline. Still
  synthesized stand-ins, not composed XM modules.

### Song book, mash-ups and originals (11 Dec)
- Songs live in `assets/source/music/songs.txt` (47 songs; `tools/build_songs.py`
  checks every bar and packs them into XMAS.DAT). **done**
- 12 more public-domain carols; six public-domain "hits" (Korobeiniki, When the
  Saints, The Entertainer, Hall of the Mountain King, Can-can, Fur Elise); eight
  mash-ups; nine originals (four 80s candidates to pick from). **done, awaiting picks**
- Copyrighted hits (80s pop, rock, game music) are not used; styles only.
- Restaurant tape: semitone key change every verse, wind chimes, cha-cha-cha
  ending, "sax" on the last verse. **done**
- Real XM modules: a separate worker session (`xm-winter-harvest`) builds the
  first one from the user's "Winter Harvest" stems for the 16-bit tape. **waiting:
  the session needs "Trust repository" clicked**

### Room, 11 Dec
- TV: painted window lights no longer show through other channels; fireplace
  channel removed; when idle ~40 s the TV surfs to the game console (and back). **done**
- Cat: breathing rises up to 2 px; Zzz's drift up every 11-20 s while she sleeps. **done**
- Gold star on the tip of the tree (click = star power cycle); it lights the wall
  behind it. Firelight patch over hearth, floor, rug and cat grows and shrinks;
  fire itself is slower and lower. **done**
- Not added: the two supplied polaroids ("Peach Claus", "Santa Mario") show
  Nintendo characters, so they stay out of the published program.

### Dandy PC (first version built, 11 Dec)
- `src/pc.c`. Opens with the C key, or by clicking the little monitor shown while
  the XMAS TALK tape plays. Power button on the case or Esc at the menu closes it. **done**
- Oak desk, horizontal desktop case, large CRT, keyboard, mouse, dot-matrix printer
  and five floppies, in front of the living room. Drawn in code for now (colours
  come out pinkish); Codex is painting proper artwork (`assets/source/pc/`). **art pending**
- Boots: BIOS screen with memory count, DANDY-DOS, `C:\>XMAS26`, then the
  DANDY PC XMAS '26 splash, then the disk menu (keys, mouse, or click a floppy). **done**
- Disks (contents in `assets/source/pc/pc.txt`, packed into XMAS.DAT as `pctext`):
  1. Christmas poems: five public-domain poems, scrolling reader. **done**
  2. Christmas stories: three original short stories. **done**
  3. Dandy Paint: 14 colours, brush sizes, snow spray, clear. **done**
  4. Sing with Dr. Sbaitso: every syllable is spoken by SBTALKER and re-pitched to
     its note, with the lyrics on screen (Jingle Bells, We Wish You, Deck the Halls). **done, not heard**
  5. Letter to Santa: editor; F2 prints to LPT1 if a printer is ready and always
     saves LETTER.TXT with an ASCII-art border, cat and polaroid; on-screen page with
     holly border, polaroids and the cat. **done; letterhead sprites pending (Codex)**
- `XMAS.EXE /pcdemo` walks through the PC by itself (testing).
- Space: the C runtime was trimmed (no wildcard/env/exception-frame code, no
  scanf or ctime) which freed about 33 KB; the PC uses about 25 KB of it. Painted
  PC art will not fit on the floppy and is planned as an optional PC.DAT.

### Later on 11 Dec
- Wall: the painted bare wall (`assets/source/room/room_nowallcards.png`) is the background;
  the six cards and the painting are sprites on top, so nothing is left behind. **done**
- Dandy PC art (Codex, `assets/source/pc/`): painted desk scene, five floppies and
  letterhead sprites, packed as optional `PC.DAT` (88 KB). In the web bundle; left off
  the floppy (23 KB free) until space is found. Without it the PC is drawn with shapes. **done**
- Cursors: pointing hand over things you can use, a double "tap" when you click one,
  an open hand over the window that closes to a fist on click; the eye cursor is gone. **done**
- The cat opens her eyes while the window is open. **done**
- XM: `claude/xm-winter-harvest-ad933e` holds Winter Harvest as a 67 KB 12-channel XM
  with its pipeline (`tools/xm`, `docs/XM_TUNES.md`). Not merged; no XM player in the
  program yet. **awaiting the user's verdict on the preview**
- NES games: the maze, rocks and falling-blocks games are to be replaced with games a
  three-year-old can enjoy watching or playing. **to be chosen**
- Not added: user-supplied polaroids of Nintendo characters.

### Evening of 11 Dec
- NES cartridge: the maze, rocks and falling-blocks games are replaced by three games
  for small children that cannot be lost and play themselves when idle: Catch the
  Presents, Build a Snowman, Jingle Keys. Santa's Snow Dash stays. **done**
- The painted Dandy PC now fits on the floppy (5 KB free): desk art undithered, no
  separate cat carry frames (the carried picture is drawn onto the walk frames), the
  talk script moved into XMAS.DAT, and the floppy uses one FAT and a 32-entry root. **done**
- Song player (`docs/player.html`): an "All songs" library plays any song in any
  tape's style with good / no marks and a pick list. The user keeps the RESTAURANT
  tape and will pick the rest; tapes are unchanged until the picks arrive. **awaiting picks**

### Palette lighting (11 Dec, night)
- Firelight and starlight are now pure palette work, no pixels redrawn. The converter
  gives the pixels around the hearth (solid near the fire, thinning out in a fixed
  ordered-dither pattern) 30 palette entries of their own, and the wall pixels behind
  the treetop star 6; the program rewrites just those entries each frame, following
  the real flame level. Hotspots `pz_h1`, `pz_s` carry the index ranges. **done**
- Art seen in the room is kept off those entries; close-ups (deck, rack, PC, games)
  may use all 144 scene colours because the light holds still while one is open.
- Measured against the source render: window/curtains and TV/rack areas slightly
  better than before, tree -0.7 dB, hearth -1.0 dB. Floppy: about 30 KB free.

### Checks and fixes, late 11 Dec
- TV: everything shown on the TV is masked to a rounded CRT outline fitted to the painted
  glass (`TV_GLASS` in the converter, `tv_mask` asset). Checked on every channel. **done**
- A little Dandy PC on a wall shelf at the top right of the room opens the PC view
  (also the C key, and the talk tape's monitor). **done**
- Full pass in DOSBox-X: room, TV channels, rack, deck, four games, cards and clean wall,
  cat walk and guard, PC boot/menu/letter/sing. All working.
- MIDI: the driver and Winter Harvest MIDI are on `claude/xm-winter-harvest-ad933e`,
  not merged. Its test player ends the tune after about 2 s under our DOSBox settings
  (`core=dynamic`, `cycles=max`); reported to that session. **open**
