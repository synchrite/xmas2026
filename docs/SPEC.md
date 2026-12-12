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
- Tune test page: `docs/tunes.html` plays every tape tune on all four sound devices
  in the browser, using the program's own MIDI driver compiled to WebAssembly: FM
  through a chip emulator, the SC-55 version through a General MIDI SoundFont, the
  MT-32 version through an emulator that needs the visitor's own MT-32 ROM files
  (not on the site). Built by `python tools/xm/build_tunes_page.py`; details in
  `docs/XM_TUNES.md`, "Tune test page". **done; FM and SoundFont checked in a
  browser and by measurement, MT-32 untested for lack of ROM files**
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
  scene is always drawn at 800×600 and converted. Live switching checked. A card with
  no VESA 800×600×256 mode gets VGA instead of an error exit, and the setting follows.
  In VGA 320×200 the menu is shown zoomed (1:1 across, 1.5:1 down) so it can be read.
  **done; zoomed menu checked in DOSBox-X; the fallback has not been seen on a card
  without SVGA**
- Screenshot: `XMASnnnn.BMP` next to the EXE. **done, checked**
- Reset restarts the program. **done, checked**
- Without a mouse (or when chosen) arrow keys move the pointer, Enter/Space click
  (press and release). Inside the PC the keys belong to the PC, except in Dandy Paint,
  where the arrows move the pointer and holding Space paints. **done, not yet tried by hand**
- CuteMouse: loaded on start and unloaded on exit if `CTMOUSE.EXE` sits next to the
  EXE and no driver is present. **partial – CTMOUSE.EXE (GPL) not bundled; needs the
  owner's OK to download, plus licence/source notice. Untested.**
- `XMAS.CFG` values outside the menu's lists fall back to a listed value. **done**
- Ctrl+C no longer drops to DOS with the screen and sound card still set up. **done**
- Disk errors (write-protected or missing floppy) fail quietly instead of raising
  DOS's Abort/Retry/Fail prompt; the menu says when `XMAS.CFG` could not be saved. **done, untested on a real floppy**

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
- TV: painted scene, colour bars, plasma scroller, game console, off. The set stands
  at a slight angle, so its glass is a four-cornered shape with bowed edges and rounded
  corners, measured on the painting (`TV_QUAD` in the converter). Each channel is drawn
  as a flat picture and then warped into that shape, so bars, text and the game lean
  the way the painted picture does. After about 40 idle seconds the TV surfs to the
  game console. **done, every channel checked in DOSBox-X**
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
- FM tunes: Standard MIDI Files played on the card's OPL2/OPL3 chip by `src/fm.c` with the
  driver `tools/xm/dos/midiplay.c`. Each tune has a settings file in `tools/xm/tunes`
  and is built by one command (`python tools/xm/xmasify.py FILE.json`: clean-up, a band
  in the tape's style, a Christmas layer of sleigh bells, glockenspiel, tubular bells,
  pad, ritard and held last chord, voice budget for 9 and 18 voices, levels); the
  pipeline, settings and instruments are in `docs/XM_TUNES.md`. Approved tunes are
  packed into `XMAS.DAT` with a table (`fmtunes`) of title, length, tape, side and
  place; with an FM chip a tune replaces the synth song in its place, and the tape
  engine keeps the clock, so PLAY, PAUSE, F.FWD, REW, the counter and the title work
  as for any song. FM sound does not pass through our mixer: VOLUME and BALANCE drive
  the card's FM mixer channel, the VU meters follow the notes, BASS and TREBLE do not
  affect it. Without an FM chip (or with sound off, and in the browser song player)
  the tape keeps its synth songs. **done**
- Four output devices, chosen under "Tape music" in the first-run setup and the Esc
  menu and saved in `XMAS.CFG` (`music=fm|gm|mt32|synth`, `mpu=330`): the FM chip
  (AdLib / OPL2 with 9 voices, or Sound Blaster 16 / OPL3 with 18 voices and stereo,
  found automatically), a General MIDI synth such as the Roland SC-55 on the MPU-401
  port, a Roland MT-32 on the MPU-401 port, or the built-in synth only. "MIDI port"
  sets the MPU-401 address (330h, 300h, 320h, 332h; `BLASTER`'s `P` value is the
  default). "Apply sound settings" restarts the device; a tape already in the deck
  picks the change up when it is next loaded. If the chosen device does not answer,
  the tapes play their synth songs. **done; menu seen in DOSBox-X, setup screen
  layout not seen**
- Each tune is one MIDI file that opens with a set-up block per device (instrument,
  level, place, reverb and chorus, which parts play, drum substitutions); the notes
  are shared. Per style the instrumentation uses each device's strengths (table per
  tune and per style in `docs/XM_TUNES.md`, "Four output devices"): e.g. the classic
  style is flute, harp, glockenspiel, tubular bells and strings on FM (two voices
  spread left and right on OPL3), sampled celesta, harp, tubular bells, jingle bell
  and Orchestra strings with hall reverb on an SC-55, and Flute 1, Harp 1, Celesta 1,
  Tube Bell and Str Sect 1 with hall reverb on an MT-32; the 80s style on an MT-32 is
  Syn Brass 1 over Fantasy and Soundtrack with plate reverb. VOLUME and BALANCE reach
  an SC-55 (GS master volume and pan) and VOLUME an MT-32; the counter, PAUSE and
  winding work the same on every device; stop, pause and jumps send all-notes-off,
  and the synth is reset when the device is opened and closed. **done by byte-stream
  checks; SC-55 and MT-32 never heard: there is no such synth or emulator on the
  build machine**
- Shipped FM tune: **Winter Harvest** (the owner's song), first on side A of the
  16-bit tape, 15,112 bytes, 2 min 34 s. Its balance was corrected on 12 Dec 2026:
  measured alone the melody was 17 dB under the arpeggio on FM; it now sits where the
  owner's stems put it (8 dB under), on a new square-lead instrument. **done; awaiting
  the owner's ears**
- Also shipped, approved by the owner on 12 Dec 2026 from the FM previews (all public
  domain): Silent Night (classic style, Christmas 2026 A4), Deck the Halls (8-bit A2),
  Carol of the Bells (16-bit B1; moved from A2 because with Winter Harvest that side
  would not fit five minutes), Hark the Herald Angels Sing (80s B4), God Rest Ye Merry Gentlemen (Jazz A2), Joy to the World (Rock A3).
  Xin Nian Hao was approved with them and withdrawn the same day (too sleepy; the
  owner wants exciting tunes, with only the Restaurant tape corny). Each replaces the synth version of the same song in its place when a
  music device is present. Previews not on a tape yet: Jingle Bells / Korobeiniki, In the Hall of the Mountain
  King, God Rest Ye Mountain King, Deck the Halls Can-Can (public-domain pieces the
  8-bit and 16-bit era made famous) and Winter Harvest with the Christmas layer.
  The owner's own MIDI files go in `assets/source/music/midi/incoming/`. **done;
  the owner's MIDI files awaited**
- Verified by measurement: every tune plays to its end through the real driver on
  both chips with no stuck notes, no clipping, within 9 / 18 voices, and also after a
  jump to the middle (`python tools/xm/fm_check.py --all`); all tunes are within about
  1 dB of one loudness (Joy to the World is 2.6 dB quieter on OPL2); in DOSBox-X
  (Sound Blaster 16, OPL3) a scripted run showed the Winter Harvest title, the counter
  and meters moving, PAUSE freezing both, F.FWD reaching the next FM tune and REW
  returning, and the captured sound matches the host render (spectrum correlation
  0.98-1.00); FM tunes and synth tapes captured there are within about 3 dB of each
  other; with "Tape music" set to General MIDI the MPU-401 was found and the tune
  title and counter ran (DOSBox-X cannot record the MIDI bytes; those are checked on
  the host). **Only the owner's ears can confirm**: that the arrangements and the FM
  instruments (sleigh bells and square lead are our own, never heard) sound good, the
  amount of Christmas layer, and the FM-against-synth level on a real card. Nothing
  has been run on real hardware.
- Floppy space (bytes free, 12 Dec 2026): 155,136 before this work; 143,872 as shipped
  with seven tunes, their four-device blocks and the device settings (143,360 with
  Xin Nian Hao as an eighth). A tune
  costs about 1-6 KB packed; the device blocks add about 350 bytes of MIDI per tune.
- The XM module of Winter Harvest and its pipeline stay in the repo (not played).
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
- Second painting (Codex, touched up by `tools/codex_art/fix_pc_v2.py`; the first is
  in `assets/source/archive/pc_v1`): slightly narrower monitor, taller case, keyboard
  and mouse filling the desk. On the case: TURBO button (works: lamp, two-digit speed
  display 66/33, and with turbo off the PC's own clock runs at half speed), hard-disk
  lamp, key lock, POWER (closes the PC). On the monitor: thumb wheels under the bezel
  and a power button that blanks the screen. **done, checked**
- Every key of the painted keyboard can be clicked and types on the PC; Shift and
  Caps latch; a key pressed on the real keyboard or with the mouse is shown going
  down. The mouse on the desk: left button = Enter, right = Esc, and its buttons dip
  when the real mouse is clicked. Key positions follow the painting by measurement;
  the middle rows may be off by part of a key. **done, spot-checked**
- The screen is a 60×19 text screen with a colour per cell.
- Disks: 1 poems (five public-domain poems), 2 stories (three originals), 3 Dandy
  Paint, 4 Sing with Dr. Sbaitso (needs SBTALKER; says so if missing; the tape
  resumes afterwards), 5 Letter to Santa: type the letter, then **Print** (F2 or click: letterhead page on
  screen, `LETTER.TXT` saved, sent to LPT1 if a printer is ready; a printer error
  stops the job) or **Mail** (F3 or click: a text-mode film in half-block characters –
  the letter goes into an envelope, is addressed to Santa Claus at the North Pole
  and stamped, flies over the snowy hills, and arrives at Santa's workshop). **done,
  checked; printing to a real printer untested; singing not heard**
- Sing-along lyrics join syllables into words (mer-ry) and show the one being sung
  in yellow. **done, checked**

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
- `/perf` logs frame timings to `PERF.CSV`. (The older `/demo`, `/pcdemo` and
  `/musbench` switches are gone; scripts replace them.)
- DOSBox-X started with `-silent` has no Sound Blaster at all (the program then runs
  mute and FM tunes never appear on the tapes): run sound tests with a normal window.
  `DX-CAPTURE /A XMAS.EXE /script FILE` records the sound to the `captures` folder.
- `tools/dosbox-xmas.conf` (the desktop shortcut) sends LPT1 to the Windows printer
  "Microsoft Print to PDF".
- Web version: the pointer follows the browser's mouse (no pointer lock, no
  sensitivity slider); Esc reaches the program. Clicks shorter than one frame are
  counted by the mouse driver, so they are not lost. **done, checked on a local copy**
- Web version: the page watches `LETTER.TXT` inside the emulator; when the Letter to
  Santa is printed it opens the browser's print window (Save as PDF), and a button
  prints the last letter again. **done; checked end to end on a local copy of the
  page (the print call itself was stubbed, so the browser's print window was not seen)**

## Size
- `XMAS.EXE` is packed with UPX (open-source executable packer; `tools/upx/upx.exe`,
  not kept in the repo; the build works without it, just bigger). 331 KB -> 179 KB;
  it unpacks itself in memory at start. The floppy has about 155 KB free.
  **done; the packed program was run in DOSBox-X (talk tape, PC, menu)**

## Speed
Measured with `/perf` in DOSBox-X at a fixed 60 000 cycles (roughly a Pentium 100),
frames per second before and after the December optimisation pass:

| View | Before | After |
|---|---|---|
| Room, idle | 60 | 60 |
| Deck close-up, music playing | 17-20 | 32-43 |
| NES game full screen | 8 | 16 |
| Window open, snow blowing in | 9 | 21 |
| Dandy PC booting | 8 | 18 |

What changed: sprites are copied four pixels at a time; the room is no longer drawn
where a close-up hides it; the game picture is scaled a line pair at a time and its
bezel is not redrawn every frame; the open window's view and sashes are kept in a
buffer; the fire is drawn only inside the changed rectangle; a redraw of the PC's
screen skips the desk painting; the synth does no work while the FM tune plays; the
room's TV is not redrawn for a still game frame. The synth still takes about a
quarter of a Pentium 100 while a tape plays.

## Known issues
- VGA 320×200: captions in the room are still too small to read (the menu is zoomed).
- Reset starts a fresh copy of the program from inside the old one (memory use grows
  a little with each reset).
- FM music (Winter Harvest) ignores BASS and TREBLE, and its level against the
  sampled sound depends on the card's mixer.
- Clicks on the painted keyboard's middle rows can land on a neighbouring key.
- Nothing has been run on real hardware: sound cards other than DOSBox-X's SB16, a
  real floppy drive, a real printer and CuteMouse are untested.
- `midiplay.c` trusts the lengths in a MIDI file (ours is known good).
