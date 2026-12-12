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
- On exit: an 80x25 colour text page in the style of a scene release note
  (`src/endscr.c`): black page, shaded block-letter logo, a small text-mode computer,
  and a short list – mock BBS (The Dandy Den, SysOp Dan J.), synchrite.net, a mock
  "full version" with a joke about paying by typing a card number down the
  unencrypted BBS line (no prices shown) – with greets; the DOS prompt appears under it. The phone
  number is a 555 number and a dim last line says it is a joke. **done, checked in DOSBox-X**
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
  flutter to the floor when clicked; clicking one on the floor hangs it back. Santa Mario
  and Peach Claus start on the wall and join the regular cat-swap rotation; the
  displaced cards and kitten photo remain in the spare-picture queue. **done, checked**
- Clickables with captions: stockings, bows, jar, ornament bowl, fire tools, three
  presents; Santa and snowman sparkle with a caption. **done, checked**
- TV: painted scene, colour bars, plasma scroller, game console, off. The set stands
  at a slight angle, so its glass is a four-cornered shape with bowed edges and rounded
  corners, measured on the painting (`TV_QUAD` in the converter). Each channel is drawn
  as a flat picture and then warped into that shape, so bars, text and the game lean
  the way the painted picture does. Snow drifts down over the painted scene, inside
  the glass. The burst of static (picture and sound) happens only when
  the TV itself is clicked; when it surfs by itself or the console switches it over,
  it just changes channel. After about 40 idle seconds the TV surfs to the game console. **done, every channel checked in DOSBox-X**
- NES: click the console for power (LED); click the controller to play. It starts
  switched off. **done, checked**
- The Dandy PC starts wrapped: clicking the wide white present by the snowman opens
  it (Codex painted the opened box), the PC hops out and from then on sits on the
  floor in front of the presents, drawn larger; clicking it there opens the big PC
  view. The C key and the talk tape's monitor also open it (and unwrap it if need
  be). **done, checked**
- With the PC come its two packing boxes: one upright at the bottom left, one on its
  side at the bottom right. A few seconds later the cat gets up, walks over and curls
  up inside the one on its side ("If it fits, she sits"); clicking her rug calls her
  back, clicking the box sends her in again. If every picture is knocked down while
  she is in the box she comes out to deal with it. The boxes are Codex paintings
  (`box_upright.png`, and `box_side_back.png` / `box_side_front.png` on one canvas so
  the cat is drawn between them); without those files the converter draws plain ones.
  **done, checked**
- Cursors: pointing hand over usable things, a double tap on click. **done**

## The cat
- Kitty Krunch: opening the green present shows the bag. Clicking the bag drops it on
  the floor by the cat, who wakes and keeps a paw on it. Clicking it there feeds her:
  she gets up, tears twice round the rug, runs out of the room and comes back with a
  photo, circles, lies down and guards it. Clicking the photo sends it up onto the
  wall (left and right of the garland). The first two feeds bring a photo each; after
  that she just eats. **done, checked twice through**
- Which photos: the owner's own two polaroids, drawn by the owner
  (`assets/source/room/photo_a.png` first, `photo_b.png` second), packed into
  `XMAS.DAT`. Without those files the cat brings the kitten snapshot and the pine-tree
  polaroid. **done, checked**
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

## Deck transport
- While a tape plays, the counter follows the music's own position; the deck no
  longer forces the tape to match its clock. That forcing, and the sound buffer
  replaying old audio whenever speech synthesis held the program up, made the talk
  tape repeat itself: a 45-second recording had 25 repeated stretches (4 s) before
  and none after. **done, measured**
- F.FWD and REW run at 60 times playing speed (a whole side in five seconds). **done, checked**
- XMAS TALK text: once the PC is unwrapped the words appear on its monitor on the
  floor (the pop-up monitor is only used before that). **done, checked**

## Tape turn-over
- When a side plays to its end the deck turns the tape over by itself: stop, the door
  opens, the cassette lifts and flips, the door shuts, and the other side plays (and
  the same again at the end of that side). A key pressed meanwhile finishes it at
  once. With the deck view closed a caption says which side is now playing.
  **done, checked frame by frame in DOSBox-X**

## Liner notes
- While a tape is in the deck, its paper insert lies open above the stereo
  (`src/liner.c`). Nothing in it is a picture: the lined card is drawn with fills,
  and the titles are written on its lines with a small stroke ("pen") font that
  wobbles a little, so they look hand-written; the tape's name is in marker on the
  spine panel. Side A and side B each list their five tracks.
- The line under the pointer is highlighted; a click winds the tape to that track
  (fast forward or rewind, flipping the tape if it is on the other side) and then
  plays. The track at the tape head is in red with an arrow, so the card is the
  now-playing display; the caption bar only names the tape and what the deck is doing.
- Track titles come from `music_side_title()` in `src/music.c`.
  **done, checked in DOSBox-X on the 8-bit, jazz, 16-bit and talk tapes**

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
- Santa's Snow Dash (platformer, Codex art): ten levels – Frosty Village, Icicle
  Caverns, Under the Ice (swim), Rooftop Run, Candy Cane Woods, Frozen Lake
  (slippery), Polar Lagoon (swim), Toy Workshop (things fall from the ceiling),
  Blizzard Pass (wind), North Pole Express (ends at the sleigh). Each has its own
  backdrop; the two tile sets are shared. Keys 1-9 and 0 on a level's title card
  pick a level. Half-way restart at tile 90.
- Swim levels: every press of jump is a stroke upward, then a slow sink; rock
  columns rise from the sea floor and hang from the ice; fish cross and jellyfish
  bob, and neither can be stomped.
- All level layouts are our own. The owner asked for the exact map layouts of
  Super Mario Bros.; that was declined (another game's levels are not copied), and
  the levels are written in the same classic style instead.
- The platformer has its own music: an original chiptune per setting (six tunes)
  plus level-clear, lost-a-life, game-over and win jingles, played by a small
  two-pulse/triangle/noise engine in `src/games.c`; it speeds up in the last minute.
  While the game screen is open (any of the four games) the cassette stops: reels,
  counter and music wait, and carry on from the same place afterwards.
- `tools/test_levels.c` (host build, see its header) plays every level with a simple
  bot. With enemies removed it finishes all ten, so no level has an impossible
  jump. With enemies it finishes five of ten (it does not dodge sea creatures); it also fails one of the two
  original levels, so that says more about the bot than the levels.
  **done; all ten levels seen in DOSBox-X; music measured and rendered to an MP3
  for the owner, not heard by me; nobody has played the new levels by hand**
- Catch the Presents, Build a Snowman, Jingle Keys: three games for small children
  that cannot be lost and play themselves. Enter pauses; Enter on a game-over screen
  returns to the menu. **done, checked**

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
- Poems and stories are read aloud by Dr. Sbaitso (the SBTALKER voice): opening one
  starts him on the title and then a line or short sentence at a time; the words being
  spoken are shown in white and the page scrolls to keep up. S stops or restarts him;
  the tape waits while he reads. Without the voice driver the footer says so and the
  text is just shown. **done; a recording has speech throughout and the highlight was
  seen following; not heard by me**
- Sing-along lyrics join syllables into words (mer-ry) and show the one being sung
  in yellow. **done, checked**

## Art pipeline
- Source art in `assets/source/` is never modified; superseded art goes to
  `assets/source/archive/`. New art is made with Codex CLI and listed in
  `docs/ART_REQUESTS.md`. The supplied Santa Mario and Peach Claus polaroids are
  included at the owner's request. The cola polar bear and the burglar duo from
  the Christmas Eve atlas stay out.

## Testing
- `XMAS.EXE /script FILE` plays a timed input script (one step per line: `seconds
  command [arg]`; commands `click HOTSPOT`, `xy X,Y`, `move X,Y`, `key NAME`,
  `hold NAME`, `rel NAME`, `shot FILE.BMP`, `quit`) and saves real frames.
- Sound can be recorded for measurement: in DOSBox-X, `DX-CAPTURE /A XMAS.EXE /script FILE`
  writes the program's audio to a WAV in the `captures` folder. Used to confirm the
  launch static (peak 0.83 for a quarter of a second in the old build) is gone.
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

## Sound start-up
- The DMA ring starts as silence, and the interrupt handler silences each block once
  it has played. Before, the card played uninitialised memory while the program was
  still loading (static at every launch) and looped old sound during any stall.
  **done; measured with a recording before and after**

## Known issues
- DOSBox-X logs "EXEC: stack underflow" when the program exits after loading the
  SBTALKER voice driver (seen since the first audit; without SBTALKER it does not
  appear). DOSBox-X still closes normally; cause not found.
- VGA 320×200: captions in the room are still too small to read (the menu is zoomed).
- Reset starts a fresh copy of the program from inside the old one (memory use grows
  a little with each reset).
- FM music (Winter Harvest) ignores BASS and TREBLE, and its level against the
  sampled sound depends on the card's mixer.
- Clicks on the painted keyboard's middle rows can land on a neighbouring key.
- Nothing has been run on real hardware: sound cards other than DOSBox-X's SB16, a
  real floppy drive, a real printer and CuteMouse are untested.
- `midiplay.c` trusts the lengths in a MIDI file (ours is known good).

## Drawing more in code to free disk space (measured 12 December 2026)

Everything in this section was measured on the build at commit `004ebc6`, not estimated,
except where it says "estimate". `tools/dat_sizes.py` walks `assets/build/XMAS.DAT` and
`PC.DAT` and prints every asset with its size on disk; `tools/dat_extract.py` writes any
asset back out as a PNG. Both were written for this study and are the way to re-measure.

The two data files hold **973,789 bytes** (XMAS.DAT 911,580 + PC.DAT 65,809) in 412
entries, of which 63 are hotspots (38 bytes each, nothing to save). The packed floppy
image has **88,576 bytes free** (`tools/package.py`).

### What the art actually costs

Each entry is LZMA-compressed on its own, so an asset's size on disk is exactly its
compressed length plus the 38-byte header. Grouped by what the asset is:

| Group | Frames | Bytes on disk |
|---|---:|---:|
| Room background (`room`, 800x600) | 1 | 265,230 |
| Cassette-rack close-up panel (`rack`, 495x500) | 1 | 127,128 |
| Deck knobs, 16 rotation frames each (`n_*`, `nb_*`) | 68 | 101,092 |
| Tape-deck close-up panel (`deck`, 774x334) | 1 | 90,085 |
| Cat walking and carrying (`cw_`, `cr_`, `cl_`, `cf_`, `cb_`) | 28 | 76,139 |
| Deck door, cassette, meters, bay view (`d_*`) | 19 | 66,772 |
| PC desk background (`pc_desk`, 800x592) | 1 | 54,976 |
| Cat sleeping, head, eyes, rug patch (`cat_*`) | 8 | 29,547 |
| Music and text data (FM tunes, songs, talk script) — not art | 12 | 26,437 |
| Rack tape spines in the room (`w_0..8`) | 9 | 17,871 |
| Gifts, presents, packing boxes | 10 | 17,456 |
| Tree ornaments, lit and unlit (`o_*`, `ob_*`) | 29 | 17,318 |
| Expanded-view tape spines (`t_0..8`) | 9 | 13,672 |
| Wall cards and polaroids (`w_card*`, `w_photo*`, `w_kitten`) | 9 | 12,378 |
| Window frame, outdoor scene, snow mask | 6 | 11,390 |
| Deck piano keys, up and down (`k_*`) | 18 | 10,163 |
| Dandy PC program art (`lt_*`, `pc_disk*`) | 29 | 9,892 |
| Reels (`r_0..7`) | 8 | 8,903 |
| Deck counter digits (`g_*`) | 20 | 5,866 |
| NES test-cartridge tiles and sprites (`nes_*`) | 39 | 5,157 |
| Fireplace logs | 1 | 2,675 |
| Hotspots (metadata only) | 63 | 2,394 |
| Santa's sleigh, cursors | 9 | 1,172 |

Within the four big painted backgrounds, each region's cost was measured by blanking it
and recompressing the whole image:

| Region | Of which asset | Bytes |
|---|---|---:|
| Tree, presents, Santa, snowman | room | 74,340 |
| Carpet and rug, whole floor strip | room | 55,303 |
| Wood panelling behind the tree | room | 58,301 |
| Wood panelling, curtains, left wall | room | 46,578 |
| Fireplace brick and hearth | room | 43,045 |
| TV, stereo, room rack, NES | room | 39,815 |
| Carpet alone, rug excluded | room | ~33,000 |
| Plaster wall incl. bows and garland | room | 23,537 |
| Plaster wall alone, clean strip | room | 7,764 |
| Window and outdoor scene | room | 11,480 |
| Brushed front panel, all metal | deck | 77,445 |
| Walnut end cheeks | deck | 7,625 |
| The nine painted spine strips | rack | 106,725 |
| Oak desk surface | pc_desk | 37,468 |
| Monitor screen area | pc_desk | 3,786 |

### Two findings that cost nothing in looks at all

**1. Four frames are byte-for-byte duplicates.** `cl_0..cl_3` (the cat carrying,
facing left) are identical to `cr_3..cr_0`; the build tool emits the same pixels twice
under two names. Pointing the one set at the other frees **13,527 bytes** with no change
to a single pixel and no new drawing code.

**2. LZMA settings are already optimal; grouping is not.** Tried on all four big
backgrounds: `lc` 0/1/2 and an 8 MB dictionary change nothing or make it worse, and
delta prefilters (left, up) make it 14–51% *worse*. There is no free win in the
compressor settings. But compressing each frame separately throws away the similarity
between frames of one animation. Compressing a group as one blob and slicing it on load
(a DAT format change; the engine already decompresses everything at startup, so it costs
no RAM and no speed) saves, measured:

| Group | Separate | Grouped | Saves |
|---|---:|---:|---:|
| Cat walk/carry, 28 frames | 75,075 | 53,324 | 21,751 (29%) |
| Knob caps, 64 frames | 89,544 | 72,043 | 17,501 (20%) |
| Cat sleeping, 8 frames | 28,939 | 19,716 | 9,223 (32%) |
| Counter digits, 20 frames | 5,106 | 1,866 | 3,240 (64%) |
| Ornaments, 28 frames | 16,002 | 13,195 | 2,807 (18%) |
| Piano keys, reels, spines, NES tiles | 52,612 | 45,604 | 7,008 |
| **All of the above** | **267,278** | **205,748** | **61,530** |

If the knob change below is done, the knob row disappears and grouping is worth about
**44,000 bytes**. These two findings together free about **57 KB** without touching the
artwork.

### Worked example (built and measured): the deck's knob caps

The best candidate measured. `tools/build_assets.py` renders each knob cap sixteen times,
turned a little further each time, and ships all sixteen: 86,226 bytes for frames 01..15
of the four knobs. The engine can do the turning instead.

Done and tested: `deck.c` keeps frame 00 only and derives the rest with a 3x3
supersampled rotation about the cap centre, averaging in RGB and mapping back to the
colours frame 00 already uses (so no new palette entries, and the room's palette lighting
still applies). The cap is rebuilt only when a knob moves, into a small RAM cache.

Measured against the shipped frames, both offline and in the running program (deck
close-up screenshot, bass/treble/balance at 7 and volume at 10):

- On screen, **7,296 of 480,000 pixels** change, every one of them inside the four knobs.
- Of the knob pixels, 33–35% differ, mean difference 22–27 of 255 per channel — about one
  step of the scene palette. Offline over all sixteen angles the mean per-pixel difference
  is 12.6 for the volume knob, 17–18 for the small ones.
- By eye, at 1:1 the two are not distinguishable. Side by side at 3x the derived cap is
  very slightly *smoother* than the painted one: supersampling averages away some of the
  dither grain. The notch lands in the right place at every angle and the brushed streaks,
  rim and highlight all come through.
- The code costs **644 bytes** on the floppy (UPX-packed EXE, 220,164 → 220,808).

**Net saving: 85,582 bytes (83.6 KiB), measured.** Risk to the look: very low. Risk at
runtime: a rebuild is roughly 2.3 million operations for the 96x96 volume cap — an
estimate of a few milliseconds on a Pentium, and only while a knob is being dragged, so
it should not disturb the dirty-rectangle redraw. That one number is not measured.

The experimental `deck.c` is kept outside the repository with this study's notes; the
change is not in the tree, because the build tool still ships all sixteen frames and the
two must change together.

### Ranked candidates

| # | What | Saving | Work | Risk to the look |
|---|---|---:|---|---|
| 1 | Knob caps derived from one frame (above) | 85,582 measured | small, proven | very low |
| 2 | Group related frames in the DAT | ~44,000 measured | medium (format change) | none |
| 3 | Drop the duplicate `cl_*` frames | 13,527 measured | trivial | none |
| 4 | Oak desk surface of `pc_desk` drawn in code | up to 37,468 measured | medium | low-medium |
| 5 | Room carpet (not the rug) drawn in code | ~33,000 measured | medium | medium |
| 6 | Deck brushed front panel drawn in code | up to 77,445 measured | large | medium-high |
| 7 | Plaster wall drawn in code | 7,764 measured | small | low |
| 8 | Outdoor scene behind the window drawn in code | up to 11,480 + 4,886 (`w_outside`) | medium | low |

Notes on 4 to 8:

- **The desk (4)** is straight horizontal oak grain: bands of slightly varying brown with
  a highlight and the front edge, and the keyboard, PC and mouse cover much of it. It is
  the best of the painted-surface candidates — a plain repeating texture with nothing
  hand-drawn in it.
- **The carpet (5)** is a mottled pile: two scales of value noise plus a warm gradient
  would come close, but there are painted shadows under the furniture and a worn path
  that a noise field will not reproduce, and it is a large part of the bottom of the
  picture.
- **The deck panel (6)** is the single biggest painted surface after the room, but the
  77 KB figure is the whole metal area including the screws, the lettering, the cassette
  bay surround and the VU faces. Only the flat brushed metal behind all of that is
  genuinely procedural, and the deck is the showpiece. Worth doing only if the space is
  needed after 1 to 4.
- **The plaster (7)** is fine stucco with a vertical light gradient — easy and safe, but
  only worth 7.8 KB once the bows, garland and stockings are excluded, which they must be.
- **The outdoor scene (8)** is already half code (snow, the sleigh); the painted part is
  snow-laden pines and a snowbank on a navy gradient. Drawable, but small.

### Judged not worth doing

- **The room background as a whole.** It is painted throughout: the carpet, the brick,
  the wood grain, the curtain fabric, the rug. The plainest region in it, the plaster
  wall, is worth 7.8 KB. There is no 200 KB here, and the earlier estimate in this spec
  that said so was wrong.
- **The rack close-up.** 106,725 bytes of it is the nine painted spines — each one a
  different illustration (a lion dance, a guitar and amp, a sunset grid, a computer and
  a waveform). Recolouring one spine nine times would throw all nine away.
- **The cat, 105,686 bytes across 36 frames.** Hand-painted with character, and the
  centre of the room's charm. `props.c` already has a drawn fallback
  (`draw_walk_cat_proc`) for when the frames are missing, and it is visibly a different
  animal. Group-compress the frames (29%) and drop the duplicates; do not draw her.
- **Faces, the painting on the wall, the polaroids, the cards.** Painted; small anyway.
- **Compressor tuning.** Measured: there is nothing left in it.

### Where this gets us

The floppy has 88,576 bytes free today. Candidates 1 to 3 together are **143,109 bytes**,
all measured, none of which changes how the game looks beyond a knob cap that is
smoother by about one palette step. That would leave roughly 231 KB free — enough for
two or three compressed NES cartridges, or for the artwork still to come. Candidates 4
and 5 would add about another 70 KB at a real, if modest, cost to the look, and should be
decided only if that space is wanted.

Rule for every step, unchanged: build the drawn version beside the painted one, compare
side by side in DOSBox-X, and switch only if the owner approves the look. Painted
originals stay in `assets/source`.

## Planned: NES emulator on the TV (original plan; now built, see "NES emulator" below)

- An emulator of our own in C: 6502 processor, picture chip drawn a line at a time, sound
  chip mixed into the Sound Blaster output, mappers 0 (NROM) and 7 (AxROM), one controller
  on the keyboard. Shown on the big game screen and, small, on the room TV.
- Estimated cost: 25-35 KB of packed program. Speed target: full speed on a Pentium 100.
- Game files: the program loads `*.NES` files found beside it. Commercial game files are
  not in this repository and are not downloaded by the build; the owner copies in dumps
  of cartridges they own. A 40 KB game packs to about 25 KB, a 128 KB one to about 70 KB.
- Holiday mods: kept in the repository as patch files (changes only: graphics tiles,
  palettes, text, music data) plus a tool that applies them to the owner's own file at
  build time. The patched game goes only onto the gift floppy, which is not published.
- The existing built-in games stay as they are.

## TV movie channels

Nine extra channels sit between the game console and "off": very rough pixel cartoons, each three
or four 8-second shots on a loop, drawn entirely in code (`src/tvmov.c`, no artwork on the disk,
about 11 KB of floppy). They are our own doodles meant to remind you of well-loved films, with no
names, logos or dialogue: an old black-and-white Christmas film (bridge and angel, main street,
the bell on the tree), a kid left at home (burglars, hands on cheeks, paint can), a spooky mystery
cartoon (van, corridor chase, unmasking), a great ship (night, bow at sunset, iceberg), toys that
come alive, a green clay fellow and his pony, a robot who comes alive, a space adventure (crawl,
chase, duel, the round station) and kids after pirate treasure. Clicking the TV steps through them;
when the room is idle the TV goes game console, then a random film, then the snowy scene.

## NES emulator (built)

`src/nes.c` is our own emulator, about 7 KB on the floppy. Any `*.NES` file beside `XMAS.EXE`
(up to four) appears in the Dandy Entertainment System menu under the built-in games, named after
its file.

- Processor: 6502, all official instructions; unofficial ones are skipped as no-ops.
- Picture: scanline renderer with scrolling, sprites (8 per line), sprite-0 hit, 8x16 sprites.
  The middle 224 lines are shown. The console's colours in use each frame are given the TV's
  sixteen palette entries; any beyond sixteen share the nearest one.
- Sound: two pulse voices, triangle, noise; no sample channel. It is played as notes on the music
  device chosen in the settings, through the same driver as the tape tunes (`src/nesfm.c`,
  `mid_live` in midiplay.c): on OPL2/OPL3 our own FM voices (square, thin pulse picked by the
  console's duty setting, sine for the triangle, FM drums for the noise); on General MIDI a square
  lead, ocarina and the drum kit with pitch bend for slides; on MT-32 its square-wave preset
  without pitch bend. With music = synth the console's own waveforms go through the mixer.
- Cartridge types: mappers 0 (NROM), 1 (MMC1), 2 (UxROM), 3 (CNROM), 7 (AxROM). Not MMC3 yet.
- Battery saves: a cartridge with a battery keeps its save in `NAME.SAV` beside it (written when
  the game is left; needs a writable disk).
- File names must be DOS 8.3 names (for example `WIZARDS.NES`); the menu shows the name.
- Controls: arrows, Z = A, X = B, Enter = Start, Tab = Select, Esc = back to the menu.
- Mods: `NAME.IPS` beside `NAME.NES` is applied when the cartridge loads. Holiday mods are kept
  as IPS patches, which hold only our changes.
- No game is in this repository (`*.nes` and `roms/` are git-ignored). Cartridge files are the
  owner's own dumps and go only on the gift floppy, never in `docs/`.
- Tested with a home-made test cartridge (`tools/nes_testcart.py` builds it): background,
  attributes, scrolling, sprite, controller, 440 Hz tone, arithmetic self-checks; 60 frames a
  second in DOSBox-X. Also run with the owner's own dumps of two real games (one AxROM, one
  MMC1): title screens, menus and play all drew correctly, natively and in DOSBox-X.
- Space: the floppy has about 93 KB free; a 40 KB and a 131 KB cartridge will not both fit as plain
  files, so cartridges will need packing (the DAT compressor) or other art drawn in code first.

## Tracker tunes from public archives (researched 2026-12-12, nothing downloaded)

- The program has no MOD/XM player yet: tapes play the built-in synth songs and the MIDI tunes.
  Using archive tunes means adding a small player (4-channel MOD first, XM next).
- The Mod Archive, searched for christmas, xmas, jingle, carol, noel, santa, silent night, snow:
  465 modules. 455 are under the site's default "Mod Archive Distribution" licence, which allows
  passing on the unmodified file but not bundling it in a program or game without the composer's
  permission. Ten carry a free licence (CC0, public domain, or CC BY-NC-SA); none of those is both
  a Christmas tune and small.
- 65 of the 465 are 25 KB or smaller (chip-style MOD/XM), which is what the floppy could hold.
- So archive tunes cannot go in the public repository or web version. Whether to put some on the
  private gift floppy, with composer credits on the liner notes, is the owner's decision.
- Full scripted tour of the build the same day (room props, window, photos, PC present, TV
  channels, rack, deck, game, menu, exit): ran to the end, screens as expected.

## Gift tunes: tracker modules (built)

- `src/modplay.c` plays ProTracker modules (4-channel M.K. and 6/8-channel xCHN, 31 samples, the
  usual effects) through the mixer, one sample per call, so the tape engine keeps the clock: PLAY,
  PAUSE, F.FWD, REW, the counter, the liner notes and the five-minute side all work as for any song.
- A gift tune takes one place on a tape side whatever the music device. It runs to its own end or
  to the limit given for it, and fades out over the last 2.5 seconds if cut.
- Private folder `gift/` (git-ignored): `tunes.txt` with one line per module
  (`FILE.MOD|TITLE - COMPOSER|longest seconds|tape|side|place`) and optional `*.NES` cartridges.
  `tools/package.py` packs the modules into `dist/GIFT.DAT` and writes `dist/GIFT.IMG`, the gift
  floppy. Neither goes to `docs/` or the repository; the public floppy and web version are unchanged.
- Tested with a home-made module: length, pitch and seek natively; on the 8-bit tape in DOSBox-X
  it played, showed its title on the liner card, faded at its limit and handed over to the next song.
  Then with twelve real 4-channel modules from The Mod Archive (the owner's private gift folder):
  all loaded, ran 15 to 77 seconds each, and played on the 8-bit tape in DOSBox-X with titles and
  credits on the liner card, at the same recorded level as the other tape songs.
- Each line in `tunes.txt` may end with a loudness percentage; the build machine's preview
  renders (`gift/preview/*.wav`) are how the levels were set.
- The gift set may run over 1.44 MB while art is being moved into code: the build then says by
  how much and leaves the files in `dist/` without writing `GIFT.IMG`.
