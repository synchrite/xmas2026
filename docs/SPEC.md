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
- The pointer, on the web: DOSBox-X takes relative mouse motion only. js-dos's
  absolute `sendMouseMotion` does nothing there, and the absolute call it makes on
  every move also cancels a relative delta sent in the same event -- so when the
  browser moved to the DOSBox-X backend for the sound, the pointer parked itself in
  the middle of the screen and stayed there, while clicks still landed. `followMouse`
  in `docs/index.html` swallows js-dos's own motion handling and sends the deltas
  itself, measured 1:1 in emulated pixels against a pointer pinned to the top-left
  corner. That keeps the pointer following the mouse with no capture and no pointer
  lock; the alternative, `mouseCapture: true`, works but puts a "Click to capture
  mouse" panel over the demo and gives Esc to the browser instead of the menu.
  **done, checked on the room, the deck close-up and the menu**
- Song player: `docs/player.html` (the music engine as WebAssembly). Rebuilt on 14 Dec
  2026 for the 63-song book and the Bonus Stage tape; it plays the synth versions only,
  never the FM tunes, and it leaves out XMAS TALK, which is speech. **done**
- Tune test page: `docs/tunes.html` plays every tape tune on all four sound devices
  in the browser, using the program's own MIDI driver compiled to WebAssembly: FM
  through a chip emulator, the SC-55 version through a General MIDI SoundFont, the
  MT-32 version through an emulator that needs the visitor's own MT-32 ROM files
  (not on the site). Built by `python tools/xm/build_tunes_page.py`; details in
  `docs/XM_TUNES.md`, "Tune test page". **done; FM and SoundFont checked in a
  browser and by measurement, MT-32 untested for lack of ROM files**
- Built with DJGPP: `sh build.sh` (`--no-assets` skips the art converter).
- Image quality is not traded for space: full resolution, Floyd-Steinberg dithering,
  with its specks swept up (`despeckle` in the converter). Floyd-Steinberg carries its
  error forward, and over a wide flat area of a colour the palette does not hold - the
  carpet - that error piles up until some far-off saturated entry wins on one channel:
  one magenta pixel in fifty of mauve, which reads as damage rather than as dither. The
  test for a speck is a ratio, not a threshold on the image: ordinary dithering
  alternates between entries that bracket the wanted colour, so what it picks is about as
  far off as the nearest entry in the palette, while a speck is far worse than the
  nearest. Anything more than 1.7 times worse, and more than 30 away, is replaced by the
  nearest: 149,670 pixels across all the art, and the files come out 8 KB smaller for it.
  The absolute floor of 30 matters as much as the ratio. At 52 the carpet came clean but
  the Nintendo did not, because a grey case lit blue by the TV on one side and orange by
  the fire on the other collects its flecks at distances in the thirties, which is plain
  to see on a mid tone and was under the old floor. Dropping it did not flatten anything:
  a row of carpet still uses 34 palette entries, a row of the NES's case 24. What is left
  is honest: the blue on the TV's cabinet is its own glow reflected, and the palette holds
  no blue-violet nearer than about 40 to put there instead.
  Space comes from LZMA (own decoder), the knobs and reel hubs drawn in code, a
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

## Title screen (src/title.c, src/titleasm.S)

### Title screen, as it stands (16 December 2026; the account after this one is the history)

- **City.** Nine landmark sprites (`ti_l0`-`ti_l8`, about 2 KB packed) on a 768-pixel loop. Their 26
  colours ship as `ti_pal` and go to entries 195-220; never copy a whole palette over 0-95. The far
  city is made at start-up from the same sprites at half size, a pixel or two apart, over a low town.
- **Space Needle.** Stands back at the owner's word: the same sprite and colours at three quarters the
  size, between the far city and the landmarks, at 0.6 of their speed on its own 520-pixel loop. Its
  beacon is drawn, not painted, so it can die right down between pulses.
- **Kingdome.** The gaps in its ramps are filled at load: no building may be seen through.
- **Palette lights.** Offices come on and go off and the market's neon buzzes by DAC writes alone.
- **Waterfront.** Pavement, road with traffic, lamps and sea wall between the city and the bay.
- **Water.** Each row is a row of the finished picture above, read upside down, pushed sideways by a
  swell and put through a table that keeps warm lights and drowns the rest.
- **Mountains.** Mt. Rainier from its outline as Seattle sees it (a broad dome, Liberty Cap on one
  shoulder, Little Tahoma on the other), small, hazy and nearly still, because the owner wanted it far
  off and "way smaller"; Baker, foothills and a fir ridge. Worked out once into a seamless strip.
- **Aurora.** Half the columns each frame, odd then even, with the fall-off looked up.
- **Screen.** Doubled straight into the card's memory; the card is never read back.
- Night sky is RGB(2,8,20): the teal from the reference was "too light" to the owner.
- Measured at 60 000 cycles: about 46 ms a frame through the opening, 55 ms with all the lettering up
  (58 ms before, with less in it).


A demo intro before the room: twenty-two and a half seconds, no artwork at all, every pixel
arithmetic.  It works in a 400x300 buffer that assembly doubles onto the 800x600 screen, the
way this was done when a full-screen fill was still dear, and it keeps all 256 palette entries
to itself until the room takes over.  Enter, or a click on the moon or Santa, cuts it short.

Five loops in `src/titleasm.S` do the per-pixel work, because at 800x600 a frame is 480,000
pixels and there is no room for a compiler's idea of a loop:

| routine | what it does |
| --- | --- |
| `ta_plasma` | separable plasma: one 8-bit add and one table lookup a pixel |
| `ta_zoom2` | the 2x doubler; `lodsb`/`stosw` across, then `rep movsl` for the row below |
| `ta_points` | the particles, 2x2 blocks, clipped with two unsigned compares |
| `ta_map` | pushes the buffer through a 256-byte table: the fades, and the comet trails |
| `ta_stencil` | pours the moving colour bars through the zoomed-up letters |

The scene is a flight: the camera runs forward over a night city under the northern lights,
and Santa crosses ahead of it every thirteen seconds.

* **The sky.** `ta_plasma` gained a seventh argument, `rowoff[]`, which slides the column table
  sideways for each row.  That shear is the whole trick: it turns standing bands into hanging,
  waving curtains.  The field is bent dark twice over, so only thin ridges catch the light, and
  it dies out above the rooftops -- below the horizon there is nothing but night and stars.
* **The city.** Forty-four towers standing on a ground plane below the camera, each a filled
  face with a grid of windows, about a third of them lit.  They are recycled from the back as
  we pass them, so the flight never ends.  Faces and windows both dim with distance.
* **Santa.** Around 300 voxels -- a red sleigh with a gold rail and curled runners, Santa at the
  back, two of the team out in front on their reins -- built once and projected like any other
  point cloud, banking as he crosses.

The run, timed to the music (160 bpm, six eighths to the bar, twenty bars):

| bars | time | what happens |
| --- | --- | --- |
| 1-4 | 0.0-4.5s | snow rushing at the camera out of the dark, each flake with a comet behind it |
| 5-8 | 4.5-9.0s | the snow gathers into a turning fir: 2,800 points, needles on a golden angle so it never leans |
| 9-12 | 9.0-13.5s | plasma floods in behind it, bent dark so only thin rims catch the light; the bulbs wink |
| 13-16 | 13.5-18.0s | the star catches at the top and throws out eight turning rays |
| 17-20 | 18.0-22.5s | the fir lifts and draws back; MERRY CHRISTMAS 2026 rises, filled with sliding gold bars, a greet crawling under it |

The music is Carol of the Bells, melody and chords from the song book
(`assets/source/music/songs.txt`), transcribed into the little synthesiser the games use
(`gmus_play` in src/games.c), so it costs the floppy the length of four strings and nothing
else.  The whole title screen, music included, is about 6.6 KB on the disk.

When the carol ends the screen does not leave: it holds for as long as you like, the fir still
turning, and the tapes take over -- a side at a time, chosen at random from everything the
program has, skipping the talking tape.  PRESS ENTER sits under the year as a plane of points
turned and rippled in 3D, and the greet crawls along the foot, from D. Jacobs,
with a section reading CHANGE SONG [M].  **M** swaps the two title songs (the SNES module and
the MIDI on the FM chip), starting the new one from its beginning and leaving the picture
alone; the next launch takes its turn from the song last heard.  **done: checked on a local
copy of the page by recording the sound after each of three presses.**  Enter, or a
click on the moon or Santa, fades it down into the room, which starts quiet whatever the hold was playing.

`/notitle` skips it; `/title` forces it; `/titleshots` has it photograph itself every 1.5s.
Scripted runs (`/script`) skip it by default so the test scripts still start their clocks on
the room.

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

## The presents under the tree
- Four presents, three of which open. The green one by the snowman holds the cat's
  Kitty Krunch (see below); the wide white one holds the Dandy PC; the red one in
  front on the right holds SANTA BRO on a cartridge; the pale one behind it holds a
  pair of underwear. The fourth is the one nobody opens. **done, checked in DOSBox-X**
- SANTA BRO: opening that present puts the cartridge on the carpet beside the
  console, where a click powers the console on, turns the television over to it and
  starts the game outright, no menu (`games_pick`). The cartridge is drawn by the
  converter (`cart_sb`, hotspot `h_cart`); a painting in
  `assets/source/room/cart_santabro.png` replaces it when it is there. **done, checked**
- The underwear: opening its present drops them on the carpet in front of the rug.
  Clicking them there puts them on the cat; clicking them on her takes them off
  again. They are drawn, not a sprite, so every frame she has can wear them: on her
  haunch curled up, on her hindquarters walking, rising, lying down and running away
  from us, and not at all in the frames where she walks toward us and they would be
  behind her. **done, checked**
- The last two presents' hotspots overlap, the game's box standing in front of the
  other: only the part of the pale box showing above it answers to a click. **done**

## The cat

Waking her never swaps her body.  `cat_eyesopen.png` and `cat_headturn.png` were separate
drawings of a cat, a different shape and height from the sleeping frames, and blitting one in
place of the breathing frame made her change size and stop breathing whenever the pointer
crossed the snack box.  Neither is built any more (`tools/build_assets.py`); she opens her eyes
where she lies, with `draw_eyes()` painting the two 7x4 eye rects over the breathing frame.
Dropping the two sprites gave the floppy back 7,168 bytes.
- Kitty Krunch: opening the green present drops the bag straight onto the floor by
  the cat, who wakes and keeps a paw on it (it only waits in the box if she is up and
  about). Clicking it there feeds her:
  she gets up, tears twice round the rug, runs out of the room and comes back with a
  photo, circles, lies down and guards it. Clicking the photo sends it up onto the
  wall (left and right of the garland). The first two feeds bring a photo each; after
  that she just eats. **done, checked twice through**
- Which photos: the owner's own two polaroids, drawn by the owner
  (`assets/source/room/photo_a.png` first, `photo_b.png` second), packed into
  `XMAS.DAT`. Without those files the cat brings the kitten snapshot and the pine-tree
  polaroid. **done, checked**
- Sleeps and breathes (up to 3 px); two Zzz's every 35–65 s; petting gives seven. **done, checked**
- One animal whatever she is doing. Her frames are the painted set in
  `assets/source/room` (`cat_walk_*`, `cat_rise_*`, `cat_liedown_*`, `cat_walkfront_*`,
  `cat_walkback_*`, `cat_stand.png`); a redrawn set was tried and put aside in
  `assets/source/archive/cat_v2` because it made a far fatter cat, and the one in use
  is kept in `assets/source/archive/cat_v1` as well. The converter scales them by the
  room's own scale, which puts her at 82 pixels standing, with a correction for the
  moving sets (`CAT_SET_K` in `tools/build_assets.py`): the artist drew the walking
  cat about an eighth small and the head-on walk a quarter, and without that she lost
  a head the moment she started walking. Standing 82, rising and lying down 83,
  walking 75 with her head low, toward and away 81. **done, measured and checked**
- Eyes open while the window is open and while the pointer is on the closed snack
  present; head turns to the snack bag when the pointer is on it; clicking the bag
  feeds her. The painted poses are lit like the sleeping cat. **done, checked**
- Eating: fed, she comes up out of her curl, bats the bag over and eats from it, head down for a
  few bites and up to chew, for three seconds; then the run round the rug (the first two feeds) or
  back into her curl. Drawn poses (`catgait_eat`, `eat_draw` in props.c). **done, checked in DOS**
- More pictures on the floor → more awake. All down: she stands up, walks off with
  one, comes back with a different photo, circles, lies down and guards it; hanging
  that one back sends her to sleep. **done, checked**
- Brushing: a wooden brush lies on the carpet by the hearth. Click it and it follows the pointer;
  moved over her while she sleeps, she purrs and tufts of fur drift off. A click away from her or
  the right button puts it back. Drawn by the program, nothing saved. **done, checked in DOS**

## Dandy Radio Corp deck

### The cassette shells (src/cass.c)

There was one painted shell -- `d_cass_on` and `d_cass_off`, two 217x110 images, 19,362 bytes
packed -- and all fourteen tapes wore it.  They are drawn now, one design per tape, after the
owner's references of twenty real cassettes: shells in black, orange, grey, cream, clear and
green; labels plain, banded, striped or with concentric rings round the hubs; side letters in
boxes.  The brands in those references are trademarks, so none appears -- the marks are the
house brand or invented, in the manner of the originals rather than copied from them.

The layout is taken from the hotspots rather than guessed: the closed door shows only y 21 to
93 of the shell, `d_label` sits at 13,10 and is 190x34, and the hub openings are centred at
60,55 and 157,55.  Nothing outside that strip is drawn, because nothing outside it is ever
seen.  The lamp sits behind the tape, so the slot shows the ribbon lit from the back rather
than a panel of amber.

A shell is built once when the tape or the power changes, not per frame.  Fourteen designs for
the length of one file, and the floppy got 19,362 bytes back -- which is what took it from
1,763 bytes over to 16,896 free.


The maker's badge on the brushed panel is drawn in code (`deck_badge` in src/deck.c), not
painted.  At the deck's finished size the printed italic was fourteen pixels tall and the
dither chewed its strokes into speckle; `build_assets.py` now blends the painted badge off the
panel (between the clean rows above and below it, so the brushed streaks and the vertical
gradient both survive) and the engine puts it back as a leaning chevron and leaning letters,
cut dark with a light edge below.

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

The engine's plucked string is a Karplus-Strong loop, and its filter averages each sample with
the next, so a string of n samples repeats every n - 1/2.  The length was a whole number, which
put every plucked, distorted and palm-muted note sharp by a different amount -- 16 cents at
middle C, 23 to 50 across the Rock tape's lead range, over a semitone two octaves up where the
last verse doubles the lead, against a bass that was exact.  That, not the melodies or the
chord charts, was why the Rock tape sounded out of key.  A first-order all-pass in the loop
(Jaffe and Smith) makes up the fraction; measured over four Rock tunes rendered through the
real engine, the strongest pitches went from 14-17 cents sharp with over half more than 15
cents out, to 1-2 cents flat with about a tenth out.  The same string plays the harp and the
plucked parts on every other tape, so they are all in tune now too.

The tuning was not the whole complaint: the tape was ten carols through a distortion pedal,
hymn phrasing with the amp turned up.  Eight of the ten places are now originals built the way
rock is built: REINDEER RIOT, CHIMNEY SLIDE BOOGIE, BLIZZARD HIGHWAY, SANTA'S GOT A FLYING V
(side A, with SLEIGH OF THUNDER, which stayed), TWELVE AMPS OF CHRISTMAS, SNOWBALL MOSH PIT,
LAST TRAIN TO THE NORTH POLE and MIDNIGHT SLEIGH METAL (side B, after GOD REST YE MOUNTAIN
KING, which stayed with its FM version).  Each has its own riff under the tune, a chord loop
the riff follows, and one of four feels the Rock tape reads from a song's flavor & 3: straight
eights, shuffle boogie (the fifth rocks up to the sixth), half-time stomp, and gallop with a
double kick.  Seven keys, 132 to 184 bpm; the ten share 3 % of their four-note figures (worst
pair 16 %), the same as ten carols.  The eight carols that came off are all still on other
tapes or inside a mash-up.  Joy to the World's FM version, which belonged to Rock A3, came
off the floppy to pay for it: 512 bytes free afterwards, nine files, nothing left out.

- Eleven tapes: Christmas 2026, XMAS 8-bit, Christmas 16-bit, Christmas 80s, Chinese
  New Year, Restaurant, XMAS Jazz, XMAS Rock, XMAS Talk on the painted rack, and Bonus
  Stage and Tea and Tinsel on the drawn shelf beside it (both 14 Dec 2026). All eleven
  load and play. **done, checked**
- Music: built-in synth arranger playing the song book `assets/source/music/songs.txt`
  (79 songs: public-domain carols and hits, ten traditional Chinese melodies, eight
  mash-ups, thirty-three originals of which ten are the Tea House tape) in each tape's
  style. Copyrighted hits are not used.
  Every place on every tape now holds a written tune; the generated pentatonic
  originals (`P1`..`P14`) are no longer used by any tape. **done; the owner is
  choosing which songs stay. awaiting picks**
- XMAS 8-bit keeps to a chip's channels (`chip_on` in `src/music.c`): two pulses, one
  triangle, one noise, with the lead and the hook outranking the arpeggio so the
  arpeggio gives its channel up instead of piling on. Measured over a whole tune,
  99.6 % of notes start with four or fewer voices sounding (it was a median of three
  and a long tail to eight); only the closing flourish goes wider. The palette was
  already square, triangle and noise alone. **done, checked by measurement and in
  DOSBox-X**
- Christmas 16-bit is the step up from it: strings pad, electric-piano comps, FM bass,
  brass or flute-and-saw lead and a full kit with crash and claps. Four slow carols
  were taken off it on 13 Dec 2026 (Canon in D, Good King Wenceslas, Away in a Manger,
  O Come O Come Emmanuel: 11-14 notes a second, lullaby tempos) and replaced with four
  originals written for the console era - Sleighbell Speedway, Starlight Overdrive, The
  Snow Fortress, Frostbyte Zone - each with its own bass hook. Crystal Cavern Carol
  went from 104 to 126 bpm. Nothing on the tape is now under 16 notes a second. **done,
  checked in DOSBox-X**
- Chinese New Year is Chinese throughout (13 Dec 2026). It used to be Xin Nian Hao,
  the mash-up We Wish You Xin Nian Hao and eight generated pentatonic tunes; the Xin
  Nian Hao melody is Oh My Darling, Clementine, an American folk song, so both songs
  and the source MIDI are gone from the repo.
- The ten Chinese melodies were written again on 14 Dec 2026, from sources this time.
  The first set was written out by ear, and the owner's verdict was that all ten were
  the same song. Measurement agreed: pairs of them shared ten times as many four-note
  figures as pairs of carols do (mean 0.24, worst 0.49, against 0.01 and 0.16 for ten
  carols), all ten used the same five notes, nine of ten ended on do, eight were
  exactly sixteen bars of 2/4, and most had three-quarters of their notes at the
  shortest value. Worse, apart from Jasmine Flower the notes were not the pieces the
  liner card named. With the owner's leave to look the melodies up, all ten were
  written out from recorded sources: **Dragon Boat Song** (Hubei), **The Cowherd and
  the Maiden** (Hebei), **Fengyang Flower Drum** (Anhui), **The Flower-Naming Song**
  (Hebei), **Green Pomegranate** (Guangxi), **Jasmine Flower** (Jiangsu), **Kangding
  Love Song** (Sichuan), **The Taihu Boat** (Jiangsu), **The Mount Yimeng Tune**
  (Shandong) and **Rainy Day** (Guangdong) - ten anonymous traditional folk songs from
  nine provinces, long out of copyright. Nothing fetched was kept: each melody was
  written out in the song book's own notation and the sources were left outside the
  tree.
- Five pieces went in that change because no trustworthy source for them could be
  reached: Golden Snake Dance, Thunder in a Drought, Purple Bamboo Melody, The
  General's Command and Colourful Clouds Chasing the Moon. They are all public domain;
  the one source found for Golden Snake Dance (IMSLP) is behind a dialogue the browser
  pane cannot answer. They are replaced by the five folk songs above that are not
  Jasmine, Kangding, Taihu, Fengyang or the Cowherd.
- The ten now differ by measurement as much as ten carols do: shared four-note figures
  mean 0.02 and worst 0.14, against 0.02 and 0.17 for the carols. Seven key centres (C,
  G, D, A flat, E flat, F, A); finals on do, re, mi, sol and la rather than nine on do;
  lengths from 96 to 230 eighths; tempos from 76 to 144; one in three-four; registers
  from B3 to D#6; and two of them are six-note, not strictly pentatonic, because the
  tunes are. None has a chord chart: the program harmonises each from its own notes
  (`harmonize()` in `src/music.c`), and the FM pipeline finds its own chords too.
  **done, checked in DOSBox-X; the owner has not heard them**
- Restaurant is the one corny tape and now has ten written tunes instead of six and
  four generated ones (13 Dec 2026). Five new easy-listening originals: The Dessert
  Trolley, Prawn Cocktail Hour, A Table by the Window, Candlelight and Carpet, Last
  Orders Last Snow. Jasmine Flower moved to the Chinese New Year tape, and the lounge
  style's lead changed with it - vibraphone, then flute over electric piano, then the
  keyboard's "saxophone" - so the erhu belongs to tape 4 alone. The harp run into each
  phrase, the wind chimes, the key change every verse and the cha-cha-cha ending stay.
  **done, checked in DOSBox-X**
- On 14 Dec 2026 the owner gave the Restaurant tape a much narrower brief: the CD changer
  of a Chinese American restaurant near them, which reminds them of a Filipino friend's
  mother's restaurant - black velvet paintings, fibre-optic statue displays, laserdiscs,
  late-80s and early-90s CD players, Hong Kong culture of the eighties and nineties,
  American lounge singer records and 80s synth orchestral pieces. Four originals were
  written for it: **Black Velvet Ballroom** (the lounge singer's spot, vibraphone and
  walking bass), **The Golden Fish Tank** (a Hong Kong ballad, half-time, sax over
  strings), **Fibre-Optic Nightfall** (the synthesised orchestra) and **Laserdisc
  Sunset** (easy listening whose second half is the first half a tone higher, the key
  change every one of those records had). They take side A places 1 and 3 and side B
  places 1 and 3. What Child Is This and Auld Lang Syne came off the tape - both are
  folk tunes, which is what the owner asked the tape to stop being - and Silent Elise
  moved to the 80s tape. Canon in D was kept at first - a synthesised Canon is exactly
  that sound - but the owner then asked for all four of Fur Elise, Canon in D, Auld Lang
  Syne and What Child Is This off the tape, so a fifth original, **Paper Lanterns,
  Plastic Plants**, took its place at A4 and both sides are now five FM tunes with no
  synth song between them. Fur Elise and Canon in D are on no tape at all now; both are
  still heard inside Silent Elise and Joy to the Canon. Auld Lang Syne keeps its place
  on the Christmas 2026 tape and What Child Is This keeps its two Christmas places: the
  owner's objection was to those pieces on the Restaurant tape. The five easy-listening originals from 13 Dec stay but were
  cut from 70-90 seconds to about 35 each so five FM tunes fit on each side; that alone
  gave back 23,636 bytes, which paid for everything new here.
  **done, checked in DOSBox-X; the owner has not heard the four new ones**
- The owner also wrote that The Entertainer is not a Christmas song. It was on XMAS Jazz
  side B. Reading that as a rule rather than one correction, every tape whose title says
  Christmas now shows only Christmas titles, and the seven bare pieces that did not are
  off those tapes: Korobeiniki and the Can-Can (8-bit), In the Hall of the Mountain King
  (16-bit), Ode to Joy and Fur Elise (80s), The Entertainer (Jazz) and Canon in D (Rock).
  None of them was dropped. Each is still heard on a Christmas tape inside a mash-up that
  carries a carol - Jingle Bells / Korobeiniki, Deck the Halls Can-Can, God Rest Ye
  Mountain King, Ode to Jingle Bells, Silent Elise, Joy to the Canon, and one written for
  this: **Ragtime Wenceslas** (`XENTERWENCES`), The Entertainer with Good King Wenceslas
  in the middle, which opens XMAS Jazz side B with an FM version at 51 seconds.
  Korobeiniki and the Mountain King keep bare places on BONUS STAGE, which is not a
  Christmas-titled tape, and Canon in D keeps one on Restaurant. The freed places went to
  Carol of the Bells, God Rest Ye, O Come O Come Emmanuel, Ding Dong Merrily on High,
  Jolly Old Saint Nicholas and What Child Is This. A mash-up no longer always opens
  side A: on the 8-bit, 80s, 16-bit and Rock tapes the two sides' first places were
  swapped so that each FM tune sits on the place its own song occupies, which is what
  decides which side a long FM tune can go on at all. **done, checked in DOSBox-X**
- Checking that turned up four FM tunes placed on a place that holds a different song,
  so the card said one thing and the chip played another, twice listing the same title
  on one tape. Carol of the Bells (16-bit B1, over God Rest Ye) and God Rest Ye Mountain
  King (Rock B1, over Good King Wenceslas) were fixed by those swaps. The two Winter
  Harvest tunes stay as they are: that piece is the owner's own arrangement and has no
  entry in the song book, so it has to displace whatever is in its place - Crystal
  Cavern Carol on 16-bit A1 and on Bonus Stage B1. Crystal Cavern Carol is therefore
  the one song that is never heard when a music card is present.
  `python tools/xm/fm_table.py` lists the places; the mismatch check is a few lines and
  would be worth folding into it.
- Three FM tunes had been placed on a tape place that holds a different song, so the
  card said one thing and the chip played another. Jingle Bells / Korobeiniki and Deck
  the Halls Can-Can were fixed by the side swap above; In the Hall of the Mountain King
  moved from 16-bit B5 to BONUS STAGE B5, where the song itself is, and had to be cut
  from 1:05 to 21 seconds to fit beside Winter Harvest With Bells.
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
- Two output devices, chosen under "Tape music" in the first-run setup and the Esc
  menu and saved in `XMAS.CFG` (`music=fm|synth`): the FM chip (AdLib / OPL2 with 9
  voices, or Sound Blaster 16 / OPL3 with 18 voices and stereo, found automatically),
  or the built-in synth only. "Apply sound settings" restarts the device; a tape
  already in the deck picks the change up when it is next loaded. If the chip does
  not answer, the tapes play their synth songs. **done; menu seen in DOSBox-X, setup
  screen layout not seen**
- Each tune is one MIDI file that opens with a set-up block per device (instrument,
  level, place, reverb and chorus, which parts play, drum substitutions); the notes
  are shared. Per style the instrumentation uses each device's strengths (table per
  tune and per style in `docs/XM_TUNES.md`, "Four output devices"): e.g. the classic
  style is flute, harp, glockenspiel, tubular bells and strings on FM (two voices
  spread left and right on OPL3). The set-up blocks for the two synth devices are
  still in the files, unread by the program, which is why `docs/tunes.html` can play
  them side by side. The counter, PAUSE and
  winding work the same on both devices; stop, pause and jumps send all-notes-off,
  and the chip is reset when the device is opened and closed. **done by byte-stream
  checks. The SC-55 and MT-32 paths this once described were dropped on 13 Dec 2026:
  they wanted a hardware synth or a ROM nobody has, and they were never heard here.
  `docs/tunes.html` still renders them for comparison; the program does not.**
- **2026-12-15, a second title tune, with the SNES's own sound.** The owner: "lets add this song
  as an alternate for the title screen. Do the same thing we did before, have it fade in and out
  of christmas tunes." `tools/xm/title_snes.py` makes `gift/TITLSNES.MOD` from his dump of Sim
  City's Title music. It is not the piece the FM title plays (the owner says that MIDI was
  mistitled; its own text calls it "Main Menu", from SimCity on the SNES, and it is in
  four-four): this one is eight bars in triple time, so its carols are triple-time ones too:
  We Wish You a Merry Christmas, The First Noel, Carol of the Bells, O Christmas Tree, What Child
  Is This and I Saw Three Ships, with the theme between them, cross-faded, on the game's four
  samples and a sleigh bell. 3 min 38 s, 12 channels, 273 KB in memory, 9,060 bytes packed.
  It rides in GIFT.DAT as the `gift/tunes.txt` line with tape -1. Interface (`src/music.c`):
  `music_title_start()` returns the seconds of one round, or 0 if the disk has none;
  `music_render` then plays it round and round until `music_title_stop()`. The title screen
  itself does not call it yet. Checked with a temporary hook: 4 min 20 s recorded under
  DOSBox-X, 23 of 23 eight-bar sections in order, the loop included.
- **2026-12-15, Restaurant and Chinese New Year are dropped.** The owner, offered three choices
  (drop, keep their built-in songs as an exception, look for modules that fit): "Drop both
  tapes." Their thirty songs are out of the song book (57 remain), with the three tape lists
  that used them (4, 5 and the Tea and Tinsel overflow, 10), their thirty FM tune settings and
  sixty MIDI files. The tape numbers stay, so nothing else moves: `tape_titles[4]` and `[5]` are
  empty and those places are never shown. The lounge, tea-house and Chinese styles are still in
  `src/music.c`, unused. Nine files, 14,848 bytes free; rack and Bonus Stage seen in DOSBox-X.
  Everything below about those two tapes is history.
- **2026-12-15, the tapes rebuilt around the modules.** The owner approved the lineup and added
  "make sure no two songs are duplicates". Eight music tapes, 72 songs, none on two tapes:
  CHRISTMAS MIX (tape 0, was Christmas 2026), 8-BIT ARCADE (1, was XMAS 8-bit), CHRISTMAS
  16-BIT (2), BONUS STAGE (9), PLAYER TWO (10, was Tea and Tinsel), PLAYER THREE (11, was Silent
  Night), SLEIGH BELLS (12), PLAYER ONE (13). Tapes 3-7 (80s, Chinese New Year, Restaurant, Jazz,
  Rock) hold nothing and are not in the rack: no module suits Restaurant or Chinese New Year.
  `tools/xm/moddup.py` compares modules by their runs of pitch steps to find the same tune in
  different arrangements; it found three Zelda files, two Castlevania, two Silent Night and a
  cluster around Jingle Bells, and one of each is kept. Eleven older modules are off the tapes
  (duplicates and the slow ones). Disk one carries tapes 2, 9 and 1 whole and three songs of
  CHRISTMAS MIX, 33 songs: nine files, 13,312 bytes free, GIFT.DAT 364,807 against a ceiling of
  379,904. The other 39 are `#DISK2 ` lines (559 KB) for the second floppy, which is not built
  yet. Seen in DOSBox-X: the rack lists the tapes that have songs on disk one.
- **2026-12-14, modules only.** The owner, looking at the tape menu: "all of these songs suck.
  Lets only use our mod tracker tunes". Every music tape now plays its tracker modules and
  nothing else (`build_side` in `src/music.c`); a tape with none is not in the rack
  (`music_tape_used`). XMAS TALK is speech and stays; the title screen's tune is not a tape and
  stays. The song book and the FM tunes remain in the program for the song-library preview but
  no tape plays them. On disk one that leaves seven tapes: Christmas 16-bit (8 songs), XMAS
  Talk, Bonus Stage (9), Tea and Tinsel (1), Silent Night (7), Sleigh Bells (6), Player One
  (10); Christmas 2026, 8-bit, 80s, Chinese New Year, Restaurant, Jazz and Rock have no modules
  and are gone until some are given to them. Nine files, 512 bytes free (Invincible, nine
  seconds, moved to the second disk's list to fit after the title art grew). Seen in DOSBox-X:
  the rack lists those seven, and Tea and Tinsel shows and plays its one song.
- **2026-12-14, then: a second disk, and modules packed smaller.** The owner chose a second
  floppy for the songs that do not fit, in the web version meanwhile. They are `#DISK2 ` lines
  in `gift/tunes.txt` with tape places (Tea and Tinsel becomes game music on that disk);
  `src/music.c` reads a second table `modtunes2` and holds 96 modules. Writing GIFT2.DAT, loading
  it and the web bundle are the packer's and loader's side, not done here. He also asked for
  better compression: the packer is already LZMA at its best, so modules are reshaped before
  packing (`tools/xm/modpack.py`: patterns by column, samples as differences) and put back at
  load (`src/modpack.h`). All 81 modules come back byte for byte; packed they are 10.6 % smaller,
  which freed 25 KB on disk one and paid for Mario Kart Main Theme (Tea and Tinsel A1) and Air
  Management Opening (Player One B5). Nine files, 1,536 bytes free, nothing left out; in
  DOSBox-X the 16-bit tape's first song matches the host render (0.99).
- **2026-12-14, after that: songs play whole, Home Alone's theme is out.** The owner: "don't cut
  off the songs at 56 seconds each unless there's a really good reason to. Also remove the home
  alone theme it's awful in this version". Every converted song now plays once through at the
  length its dump gives (7 s to 4 min 20 s; four long ones use longer rows to fit a module's
  8192). A side that carries modules is no longer held to five minutes and the songs beside
  them are not sped up (`src/music.c`). Whole songs cost more, so Ice Cave Chant went to the
  waiting list: Christmas 16-bit has eight SNES songs and two built-in ones, Bonus Stage ten,
  Player One one more (Sim City Title). Nine files, 1,536 bytes free, nothing left out; card
  and playback of Christmas 16-bit seen in DOSBox-X. Seventeen wait, 401 KB at full length.
  On the same day the owner had the 37 converted modules tracked in git ("put them in the
  github anyway"); the 56-second figures in the next entry are superseded.
- **2026-12-14, last: the SNES songs fill the floppy.** With the painted rack gone (`1bfacd9`)
  and the owner's "put all the music in", twenty converted songs are on tapes through
  `gift/tunes.txt`: ten holiday songs fill Christmas 16-bit and ten game themes (Super Mario
  Kart, Super Mario World, Air Management) fill Bonus Stage, 56 s each. Built with every file
  present: nine files, 512 bytes free, nothing left out. Scripted DOSBox-X run: both cards list
  their ten titles and both tapes play. Seventeen more are converted and wait as `#WAIT` lines
  with their sizes (317 KB together): all the music does not fit one floppy at this sample
  quality, even without the three older module tapes (177 KB). The module table in
  `src/music.c` holds 48 (`MAXFM`); 41 are in use.
- **2026-12-14, later: every MIDI (FM) tune is off the floppy.** The owner: "all of our existing
  tapes with midi, they all sound bad", and on replacing them with SNES songs, "Yes, replace
  them". All 46 settings files in `tools/xm/tunes` are `"approved": false` (kept, not deleted),
  which frees about 62 KB; the FM driver is still in the program. Tape places that had an FM
  tune play the built-in song again until a module takes them. Seven SNES holiday songs
  converted with `tools/xm/spc2mod.c` are on Christmas 16-bit (side A all five, side B the
  first two) through `gift/tunes.txt`; five more are converted and wait for room (`#WAIT`
  lines there). The title screen's own tune (`title.json`, standalone, not a tape) stays on.
  Built with all twelve converted files present: nine files, 4,608 bytes free, nothing left
  out. Scripted run under DOSBox-X (SB16): the card for Christmas 16-bit lists the seven titles,
  PLAY shows "1. Home Alone - Main Theme" with the counter and meters moving, and the recorded
  sound matches the host render of that module (spectrum correlation 0.96).
  The converted `.MOD` files are in `gift/` but not committed: they are game music, and whether
  they belong in a public repository is the owner's call. What follows about FM tunes on
  tapes describes the state before this.
- **2026-12-14: Winter Harvest moved** from Christmas 16-bit side A place 1 to Christmas 2026
  side B place 1, at the owner's word, to clear the 16-bit tape for SNES music converted with
  `tools/xm/spc2mod.c` (docs/XM_TUNES.md). Crystal Cavern Carol opens 16-bit side A again and is
  heard with its card; Hark the Herald on Christmas 2026 B1 is now the title it plays over.
  Where the lines below say 16-bit A1, read Christmas 2026 B1.
- Shipped FM tune: **Winter Harvest** (the owner's song), first on side A of the
  16-bit tape, 15,112 bytes, 2 min 34 s. Its balance was corrected on 12 Dec 2026:
  measured alone the melody was 17 dB under the arpeggio on FM; it now sits where the
  owner's stems put it (8 dB under), on a new square-lead instrument. **done; awaiting
  the owner's ears**
- Also shipped, approved by the owner on 12 Dec 2026 from the FM previews (all public
  domain): Silent Night (classic style, Christmas 2026 A4), Deck the Halls (8-bit A2),
  Carol of the Bells (16-bit B1; moved from A2 because with Winter Harvest that side
  would not fit five minutes), Hark the Herald Angels Sing (80s B4), God Rest Ye Merry Gentlemen (Jazz A2), Joy to the World (Rock A3; off the floppy since the Rock tape went to originals, settings kept).
  Xin Nian Hao was approved with them and withdrawn the same day (too sleepy; the
  owner wants exciting tunes, with only the Restaurant tape corny); on 13 Dec 2026 its
  settings file and source MIDI were deleted as well, the melody being an American folk
  song. Each FM tune replaces the synth version of the song in its place when a music
  device is present. The owner's own MIDI files go in
  `assets/source/music/midi/incoming/`. **done; the owner's MIDI files awaited**
- On 13 Dec 2026 the owner asked for the planned tunes and the new songs to go on the
  tapes, which took the FM tunes from seven to twenty-six (306,889 bytes of MIDI, 35 FM
  instruments). Added: the four previews that had been waiting - Jingle Bells /
  Korobeiniki (8-bit B1), Deck the Halls Can-Can (80s A5), God Rest Ye Mountain King
  (Rock B1) and In the Hall of the Mountain King, which only fitted 16-bit B5 once it
  was trimmed to 1:05; the ten Chinese pieces, which fill both sides of the Chinese New
  Year tape; and the five lounge originals, which take every new place on the Restaurant
  tape. **The owner has heard none of these nineteen.**
- A new `lounge` style was added to the FM pipeline for the Restaurant tape, which until
  now had none and stayed on the synth: vibraphone lead with a flute over it, electric
  piano in running eighths, walking upright bass, strings and a lightly swung brush kit.
  Its files also carry set-up blocks for an SC-55 and an MT-32, which the program no
  longer reads; only `docs/tunes.html` plays those. It is the same hotel-lounge trio
  the synth tape was re-voiced to earlier the same day.
- A second Restaurant style, `cdchanger`, was added on 14 Dec 2026 for the three new
  tunes that are not lounge-trio pieces: soprano sax lead with a pan flute doubling it,
  an FM electric piano holding the chords, synthesised strings well forward, synth bass
  in eighths and a soft gated kit, no swing. Black Velvet Ballroom stays on `lounge`.
  Both are only the FM voicing; the synth tape is `ST_LOUNGE` either way, and that
  already climbs a semitone every verse and ends on a cha-cha-cha.
- The owner then sent a guzheng-and-dizi tea-house recording as a reference to emulate -
  Jiangnan Sizhu, "silk and bamboo", flowing and without a kit - which is a different
  thing again from the lounge and synth-orchestra brief of the same day. **It is not
  settled which tape that is for**: it could be part of Restaurant, part of Chinese New
  Year, or a flavour of its own, and all ten Restaurant places are full. A third FM
  style, `teahouse` (flute lead over koto and harp, acoustic bass, strings, no drums,
  long hall reverb), and one pilot tune of our own, **The Tea House at Dusk** (D zhi
  mode, no chord chart), were built so there is something to hear while that is decided.
  Asked where that material should go, the owner gave two answers on the same day: that
  it should go on the Restaurant tape, and that when there are too many pieces for a tape
  you make a second tape. Both are kept, and together they decide the shape. Ten melodies
  of our own were written in the Jiangnan Sizhu manner - The Tea House at Dusk, The Second
  Pot of Jasmine, Carp Under the Stone Bridge, The Dim Sum Trolley, Silk and Bamboo, Rain
  on the Eaves, Through the Moon Gate, The Lotus Pond at Noon, Lanterns on the River, The
  Last Cup. Different finals, tempos from 58 to 84, one in three-four, no chord chart on
  any of them, so the program harmonises each from its own notes. Nobody here has heard
  the reference recording and none of its melodies were copied: permission to play a
  record in a shop is not permission to put its tunes in a repository.
- **Five of the ten are on the Restaurant tape**, in among the lounge records, the way a
  restaurant's changer shuffles its discs: side A is Black Velvet Ballroom, The Golden
  Fish Tank, The Tea House at Dusk, Paper Lanterns Plastic Plants, The Dim Sum Trolley;
  side B is Fibre-Optic Nightfall, The Second Pot of Jasmine, Laserdisc Sunset, Rain on
  the Eaves, Silk and Bamboo. **The other five are on TEA AND TINSEL**, the eleventh tape
  and the second on the drawn shelf, with the five easy-listening originals of 13 Dec that
  they displaced - side A The Dessert Trolley, Carp Under the Stone Bridge, Candlelight
  and Carpet, The Last Cup, Last Orders Last Snow; side B The Lotus Pond at Noon, Prawn
  Cocktail Hour, Through the Moon Gate, A Table by the Window, Lanterns on the River.
  **Nothing was dropped from either tape**: the five lounge pieces that gave up their
  places on Restaurant are the five that open Tea and Tinsel, and both tapes read as
  dinner music throughout. All twenty places on the two tapes have an FM tune.
  **the owner chose the name TEA AND TINSEL on 14 Dec 2026, from four we put up, after
  turning down our own SECOND SITTING; it is the only tape title on either Restaurant
  tape that says Christmas. The owner has heard none of the ten tea-house pieces.**
- `ST_TEAHOUSE` is the synth style behind them, the first new one since the tape set was
  laid out: a dizi (the flute voice) over a guzheng (the plucked voice) an octave down, a
  rippling plucked figure on the off beats, one soft sustained bass note a bar, a quiet
  pad on the third pass, the yangqin tremolo on long notes that the Chinese New Year style
  already had, and **no drums at all** - the ending is a single soft gong where every
  other style has a crash or a tom. The FM voicing of the same name is flute over koto and
  harp with the kit switched off.
- A mixed tape needs the style to follow the song rather than the tape, which is new:
  **flavor bit 32** on a song means "play this one in the tea-house style whatever tape it
  is on" (`load_entry()` in `src/music.c`). Both Restaurant tapes are `ST_LOUNGE`, and the
  ten silk-and-bamboo songs carry their own style onto them. Checked by rendering The Tea
  House at Dusk on the Restaurant tape with the bit and without: same length, mean sample
  difference 1,980 on a signal whose rms is 700-2,900, so the bit is doing the work.
- The floppy is nearly full: **6,656 bytes free**, down from 17,920. The twenty-five FM
  tunes the two Restaurant tapes now carry are what spent it, though silk-and-bamboo music
  is cheap - about 3.7 KB a tune against 20 KB and more for a full-band one, because the
  style has no drum part and one melody line. Anything much further wants the second
  floppy.
- On 14 Dec 2026 the owner answered that the overflow should go on new cassettes rather
  than push anything off the 16-bit tape, and left the naming to us. **BONUS STAGE** is
  the tenth tape, the first on the drawn shelf, in the 16-bit style: side A is the four
  console-era originals that had no FM version - Sleighbell Speedway, Starlight
  Overdrive, The Snow Fortress and Frostbyte Zone, each now built for FM at 55-62
  seconds - with Pixel Snowball Fight after them on the synth; side B opens with Winter
  Harvest with the Christmas layer, the preview that had been stuck behind the plain one
  for 16-bit A1, and goes on with Korobeiniki, Sleigh of Thunder, Jingle Bells /
  Korobeiniki and In the Hall of the Mountain King. The 16-bit tape is untouched: those
  four songs still play there on the synth, and the plain Winter Harvest still opens it.
  One tape was enough; the material did not want two. **The owner has heard none of these
  five, and the title is ours to be overruled on.**
- Winter Harvest with the Christmas layer is `fm_wh_bells`, titled WINTER HARVEST, WITH
  BELLS so the liner card tells it from the plain one. On an OPL2 it loses 315 of its
  2,601 notes to the nine voices (the plain one loses 3, Carol of the Bells 233); on an
  OPL3 it loses none.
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
- Floppy space, 13 Dec 2026: 162,304 free before the new songs, 161,280 after, so the
  sixteen new songs and the chip channels cost 1,024 bytes (one cluster) on the disk.
  The song book grew from 25,148 to 31,093 bytes of text but packs into `XMAS.DAT` for
  1,021 bytes more, and `XMAS.EXE` grew 140 bytes.
- Floppy space, 13 Dec 2026, after the nineteen FM tunes: 137,216 bytes free, so they
  cost 24,064 bytes - about 1.2 KB packed each, the Chinese pieces nearer 1.0 KB because
  they are short. `XMAS.DAT` went from 767,194 to 791,073 bytes and `XMAS.EXE` grew 76
  bytes for the five instrument patches the new styles need (violin, koto, two wood
  blocks and one drum, all from the Freedoom bank already in the repository).
- Floppy space, 14 Dec 2026, after BONUS STAGE: 24,064 bytes free, 9 files. The five FM
  tunes for the new tape cost 12,800 bytes (52,231 bytes of MIDI before packing); the
  tape itself costs 40 bytes of song book and nothing else, since all ten of its songs
  were already in the book. The 36,864 bytes free it started from are the owner's own:
  UPX `--ultra-brute` on `XMAS.EXE` and a packed `SBTALKER.EXE` for the disk copy.
- The XM module of Winter Harvest and its pipeline stay in the repo (not played).
- XMAS Talk: Creative's SBTALKER speaks the script live through our mixer via our
  capture driver `XMASCAP.DRV`; about 20 % slower than its default; dad-joke
  interruptions; a CRT shows the words as they are spoken and glows with the voice.
  Script: `assets/source/talk/xmastalk.txt` (greetings, facts, A Visit from St.
  Nicholas, jokes, an original cat story, closing). A spoken side runs as long as its
  script (side A about 8½ minutes) rather than being cut at five. **done**
- Without SBTALKER the tape uses our own formant voice, one segment after another. **done**
- A second story: The Gift of the Magi, retold in the computer's own words after O. Henry (1905, public domain)
  rather than read out, so no text had to be fetched. It is side B's fourth track; the winter safety lines that
  were there are now the end of "Winter evenings", word for word. 61 of the 64 pieces a track may have, about three
  minutes. **done; checked against the parser's rules, not yet heard**

## Printing the letter (src/pc.c, docs/index.html)

The letter to Santa is a picture on the screen - a holly border, a MERRY CHRISTMAS 2026
banner, a postmark, a polaroid, the cat asleep and a wax seal - and it used to go to the
printer as a drawing made of asterisks and slashes.  It goes out as the picture now.

`letter_page()` draws the page wherever it is asked to, so the same code makes the screen
preview, the paper and the file.  On Print the page is drawn into the back buffer, read
back as 440 x 292 pixels, and:

- sent to LPT1 as **bit images**: `ESC *` in mode 1, eight rows of dots to a pass, each
  pixel doubled across only (mode 1's dots are twice as fine across as down; doubling both
  ways printed the page twice its height), with the line feed set to 24/216in so the passes
  meet.  The page is ejected (FF) before the printer is reset (ESC @): the other way round,
  DOSBox-X's printer wipes the page first and hands out a blank sheet.  Ink is
  decided by brightness against a threshold worked out from the page itself, so it does
  not depend on where the palette happens to sit.  DOSBox-X's printer turns that into a
  PDF; a real dot-matrix prints it.
- saved as **LETTER.BMP**, an 8-bit bitmap with the scene palette.  The web page watches
  for that file inside the emulator, turns it into a canvas by hand (bottom row first,
  its own colour table) and hands it to the browser's print window, so Save as PDF gives
  the same page.

The file's spare header field counts the printouts, so each Print is new to the page, even the
first of a visit or the same letter twice.  The page never focuses its print frame: that took
the keyboard away from the demo.  **checked in DOSBox-X (PNG printer) and on a local copy of
the page, with the browser's print call stubbed**

LETTER.TXT is still written, as a plain-text copy of what was typed.

## The rack (src/rack.c)

The rack is drawn, not painted.  There was a 495x500 picture of a walnut unit with nine
cassette spines in it, 126,625 bytes packed -- the second largest thing on the floppy after
the room itself.  The owner asked for it to go so the SNES conversions would have room, and
the program draws the unit now: a carcass, a well for each column, a shelf board under every
spine, and a spine with a paper label lettered with the tape's name.  It sizes itself to
however many tapes have something on them, in as many columns as it takes to fit the screen,
so adding or removing a tape needs no change here.

What is lost is the nine hand-painted spine labels -- the holly, the pixel Santas, the 80s
sunset.  They are lettered instead.  The small crops of them that the deck shows in its bay
and window are built separately and are untouched, so the artwork survives where it is seen
close up, and the source picture is archived under `assets/source/archive`.  Setting
`XMAS_PAINTED_RACK=1` packs the painted one again for a comparison.

It took the floppy from 14,336 bytes free to 140,800.

One trap it uncovered: `"rack"` was in the required-asset list in src/dat.c, which `fatal()`s
on anything missing.  With the asset gone the program died before drawing a frame -- no
window, no error, nothing.  A name left in that list after its asset stops being built looks
exactly like a silent no-op start.
## One floppy, and what plays the music

The project makes exactly one disk image, `dist/XMAS2026.IMG`: the program, its data, the
speech driver and the owner's tracker modules, all on the same 1.44 MB floppy.  There is
no second image and the floppy is not published - the modules are the owner's under their
licence - so the web page offers the browser version and says the floppy is built from
source.  The js-dos bundle carries everything except `GIFT.DAT`.

The tape music plays on the AdLib / Sound Blaster FM chip, or on the built-in
synthesizer.  General MIDI (SC-55) and the MT-32 were taken out: they wanted a hardware
synth or a ROM nobody present has, and the goal is a disk that works on whatever is to
hand and sounds good doing it.  An OPL2 keeps the register-write delays it needs; an OPL3
does not and is given a token read instead.

## Which build is this (build.sh, src/menu.c)

Every build stamps itself: `build.sh` works out when it is building, which commit it is
building from and whether the working tree had changes that are not in that commit, and
passes the result to the compiler as `XMAS_BUILD` - for example `2026-12-13.0022.a7b5704+`,
where the `+` means the build was made before those changes were committed.  The same
string goes to `build/version.txt`, which `tools/package.py` writes into the web page.

It shows in four places, so there is never any doubt which build is running:

- the DOS loading line, before the graphics come up;
- the top right of the Esc menu;
- the goodbye screen, in place of the old "shareware release" date;
- under the heading on the web page, which is the one to compare against.

## Zak McSanta and the Aliens (src/zak.c)

A point-and-click adventure on the Dandy PC's sixth floppy, for a three-year-old with a
mouse, laid out after the opening of Zak McKracken: a bedroom, a living room, the street
and a pawn shop, met in that order.

It opens on a title card.  A huge pair of novelty glasses - lenses, a nose and a droopy
moustache - sits in a stepped pool of light and raises its eyebrows at you every couple of
seconds, with a Santa-suited alien either side of it, under a heavy walking bassline on the
games' own three-voice synthesiser (`gmus_play`, src/games.c).  A click starts the game and
stops the music.

Three things to do, and every one is a single click on the obvious thing:

1. the glasses sit on the bedside table in the bedroom, and go in the bag;
2. the rug in the living room hides a key;
3. the key opens the pawn shop off the street, where the elf behind the counter is gloomy
   until he sees the glasses - he laughs and hands over a cog, and the cog goes in the toy
   machine.  Toys pour out and the curtain comes down by itself.

Nothing can be lost, nothing can be done out of order and nobody can die.  Clicking the
floor walks Zak there; clicking anything else gives a friendly line.  The elves have two
noses, after Zak McKracken's aliens, and the glasses are their disguise turned into the
game's one running joke: they are on the bedroom poster, in the bag and on the title card,
all from the same drawing at different sizes.

Every scene is drawn from rectangles, so the whole game still costs no artwork at all.

## The talking tape and the computer

While XMAS TALK plays and the room is what you are looking at, the Dandy PC comes forward at
four times its size, drawn from the same `pc_icon` sprite, and the words appear on its glass at
four times the usual cell -- big enough to read across a room.  With the deck, the rack, the
games or the PC's own screen open it stays as it was, since the enlarged machine would cover
them.  `PC_K` in src/crt.c is the one number that sets the size.


XMAS TALK is the computer's own cassette and needs the Dandy PC, which starts wrapped in a
present.  Until that present is opened the rack declines the tape, closes, says "Open some
presents first" in Dr Sbaitso's voice and puts the words over the tree.  The pop-up monitor
that used to float over the cassette deck is gone: the words appear on the real computer on
the floor.  Opening the computer stops the tape, so the two never talk over each other.


## NES (Dandy Entertainment System)
- Santa Bro (platformer, Codex art): ten levels – Frosty Village, Icicle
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

### The owner's manual (src/manual.c)

The booklet that came in the box, drawn in the engine: cream paper, a double rule round the
edge, ten pages, and a pen-and-ink diagram on every one.  None of it is artwork.  Every line
goes down through `pen()`, which wanders it by a pixel on the way and presses at the ends, so
the drawings read as drawn by hand rather than ruled; the wobble is seeded from the endpoints,
so a line looks the same every frame and nothing crawls.  `box3()` draws a carton in
three-quarter view, `hatch()` shades it, `callout()` rings a figure and runs a leader out to
the part.  The machine itself (`draw_pc`) and the cat (`draw_cat`) are drawn at whatever size
the page asks for.

The pages: the cover; what is in the box; taking it out, in three panels; the box, which is now
the property of the cat; setting it up; the front of the system unit, with TURBO and the speed
display; the monitor and its two wheels; the six diskettes and what each does; printing the
letter to Santa; and care, which is four complaints and what to do about them.

Opened by clicking the empty DANDY PC carton on the floor -- it used to say "packing foam and a
manual nobody will read" -- or with M from the PC's own menu.  Left and right, the arrow keys,
or a click on either half of the page turn the leaves; Esc puts it down.  It draws over
everything, so `compose()` short-circuits to it.  About 5.5 KB on the floppy.

Also fixed: the PC menu took only keys 1 to 5, so ZAK McSANTA could not be started from the
keyboard.  It takes 1 to 6 now.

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
- `tools/player/wavdump.c` renders any song or tape side to a WAV on the build machine
  with the same engine the program uses, for listening without DOSBox-X:
  `zig cc -O2 -w -I src tools/player/wavdump.c src/music.c src/modplay.c -o build/wavdump`
  then `build/wavdump assets/build/SONGS.BIN out.wav --tape 4 --side 0` (`--tune N`
  for one song, `--list` for the song numbers). Nothing of it ships.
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

### Loading (16 December 2026)

Start-up took 21.8 s at 60 000 cycles with both disks' songs, 13.6 s of it unpacking and measuring
every song. It takes 5.3 s now. Songs stay packed in memory until played (`dat_song`; one is unpacked
at a time, a third of a second at most in testing), which also saves about 3.5 MB. Their lengths come
from `gift/lengths.txt` by way of the tune tables: a new tune needs a line there
(`tools/xm/modlen.c`), or it is measured at start-up as before. The LZMA decoder works in local
variables with every bit decoded in line, about twice as fast, and gives the same bytes on all 110
blobs.

### The 16 December 2026 pass

Fixed 60 000 cycles, SB16, with a tape playing (frames per second, or milliseconds):

| View | Before | After |
|---|---|---|
| Cat walking, tape playing | 10 | 54-56 |
| Deck open, tape playing | 11 | 35 |
| Console's picture on the room's TV | 21 | 54 |
| Title screen, per frame | 58 ms | see "Title screen, as it stands" |
| First frame of the room, both disks' songs loaded | 2,716 ms | 20 ms |

What changed: tracker modules are mixed in integer blocks (`mod_render`), not one float frame at a
time; a turned sprite is stepped in 16.16 over its real bounding box, and a mirrored one is a plain
copy; the cat's dirty rectangle is the reach of her sprites; the little tape shelf is baked into the
room once; the TV makes thirty pictures a second and draws them by rows; every module is measured
behind "loading" rather than in the first frame. Performance runs must not use DOSBox-X `-silent`:
it has no sound card, so the mixing cost is missing.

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

## Drawing more in code to free disk space (measured and partly done, 12 December 2026)

`tools/dat_sizes.py` walks `assets/build/XMAS.DAT` and `PC.DAT` and prints every asset
with its size on disk; `tools/dat_extract.py` writes any asset back out as a PNG. Both
understand the file format described under "The .DAT format" below, and both are the way
to re-measure after a change.

### Done

| | Before | After | Freed |
|---|---:|---:|---:|
| XMAS.DAT | 911,580 | 758,139 | 153,441 |
| PC.DAT | 65,809 | 64,963 | 846 |
| XMAS.EXE (UPX-packed) | 220,164 | 222,364 | -2,200 |
| **Free on the floppy** | **88,576** | **241,152** | **152,576** |

Three changes, all measured on the build, none of which touches a painted pixel of the
room, the rack, the cat or the deck's panel:

**1. The knobs and the reel hubs are drawn in code (`src/knob.c`, 109,995 bytes freed).**
Both are turned on a lathe, so both are perfectly symmetric about their own centre: the
sixteen painted rotations of each knob cap and the eight of each reel hub were the same
picture rendered over and over. They are re-rendered symmetrically in code instead, at
whatever angle is wanted, which also let the four painted knob rings go with them.

A knob is a broad lathe-turned cap in a narrow knurled skirt. Turned metal catches the
light in two opposite lobes, so the cap carries a soft diagonal band of sheen across its
middle, with the concentric lathe marks running over it and the turning converging bright
at the centre; the skirt is a darker band crossed by fine radial ticks, and the pointer
is a dark groove with a lit upper lip. Two things matter in the shading. The band of
sheen has to stay broad and smooth: a narrow one (a cos^32 ray, say) quantises into four
hard wedges meeting at the middle, which is what the first attempt looked like. And a
plain multiply of one base colour is what not to do for the colour: the palette's dusty
pinks are nearer than its brass, and the metal goes rose. Hence a brass ramp picked out
of the scene palette by hand, and a 4x4 ordered dither worth a few ramp steps rather than
a fraction of one, or the gradients band into visible steps.

A reel hub is white moulded plastic, not metal, so it takes no directional highlight at
all: every tone in it is a function of the radius alone, and the only thing that turns is
the ring of six holes and the teeth of the spindle. It is drawn well inside its sprite,
at 0.60 of the sprite's radius, which keeps it clear of the cassette's label and leaves
more of the tape showing. It is not quite white either: it is seen through the door's
window and the shell's, like everything else in there. The scene palette holds no neutral
greys worth the name, so the hub is built from its warm near-whites, which is what white
looks like inside the deck's amber-lit window anyway.

A knob is redrawn only when it is turned, the reels once each at start-up, so the
per-frame cost stays an ordinary blit.

The drawn parts do not match the paintings pixel for pixel and are not meant to; they are
a clean symmetric re-render of the same object. Compared with the painted knob side by
side at 3x, the drawn one has the same knurled rim, turned cap and bright centre; its
skirt is narrower and its ticks finer.

**2. Frames of one animation are compressed together (about 44,000 bytes freed).** Each
frame used to be LZMA'd on its own, starting from an empty dictionary and so throwing
away everything the previous frame had in common with it. Thirteen groups in XMAS.DAT and
two in PC.DAT now share one blob each, which the engine decompresses once and slices.
Measured per group before the change: the cat's walk 29%, her sleeping frames 32%, the
counter digits 64%, the ornaments 18%. It costs no RAM and no speed — every asset was
already decompressed at start-up.

**3. Four frames that were byte-for-byte duplicates are now aliases (13,527 bytes).**
`cl_0..cl_3` (the cat carrying, facing left) are identical to `cr_3..cr_0`; the build tool
emitted the same pixels twice under two names.

Checked: every asset that survives decodes byte-for-byte identical to the old file
(`tools/dat_extract.py` on both), the shared palette is unchanged, and the room, the deck,
the cat, the tape rack and the Dandy PC were screenshotted under DOSBox-X after the change.

### The .DAT format

Version 3. Header `XM26`, u16 version, u16 entry count, 768-byte palette, 1024-byte
lighting table, then entries of `<16sHhhHHhhII` (name, type, x, y, w, h, pivot x, pivot y,
raw length, compressed length). An entry is one of:

- **type 1** — a hotspot: a rectangle and nothing else.
- **type 2** — a group: `comp` bytes of LZMA holding the pixels of the image entries that
  follow it, `raw` bytes in all.
- **type 0, comp > 0** — an image compressed on its own; its `comp` bytes follow.
- **type 0, comp = 0** — an image whose pixels are the next `raw` bytes of the open group.
- **type 3** — an alias: the same pixels as the image entry `raw` places earlier.

`src/dat.c` is the authority. A group's buffer is never freed: its members point into it.

### What the art costs now

| Group | Bytes on disk |
|---|---:|
| Room background (`room`, 800x600) | 265,230 |
| Cassette-rack close-up panel (`rack`, 495x500) | 127,128 |
| Tape-deck close-up panel (`deck`, 774x334) | 90,085 |
| PC desk background (`pc_desk`, 800x592) | 54,976 |
| Cat walking and carrying (group) | 53,334 |
| Cassette in the bay, lit and unlit (group) | 20,225 |
| Cat sleeping (group) | 19,630 |
| Deck door open (`d_dooropen`) | 19,134 |
| Gifts, presents, packing boxes (group) | 16,535 |
| Rack tape spines in the room (group) | 16,486 |
| Tree ornaments, lit and unlit (group) | 13,512 |
| Expanded-view tape spines (group) | 12,350 |
| Wall cards and polaroids (group) | 11,333 |
| Deck meters, bay view, door window | 24,113 |
| Deck piano keys (group) | 7,834 |
| Window frame, outdoor scene, snow mask | 11,276 |

Within the four big painted backgrounds, each region's cost was measured by blanking it
and recompressing the whole image:

| Region | Of which asset | Bytes |
|---|---|---:|
| Tree, presents, Santa, snowman | room | 74,340 |
| Wood panelling behind the tree | room | 58,301 |
| Carpet and rug, whole floor strip | room | 55,303 |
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

### Still on the table, with a real cost to the look

Each of these replaces a painted surface with a drawn one, so each needs the same test:
build the drawn version beside the painted one, compare side by side in DOSBox-X, and
switch only if the owner approves. Painted originals stay in `assets/source`.

| What | Saving | Work | Risk to the look |
|---|---:|---|---|
| Oak desk surface of `pc_desk` drawn in code | up to 37,468 | medium | low-medium |
| Room carpet (not the rug) drawn in code | ~33,000 | medium | medium |
| Deck brushed front panel drawn in code | up to 77,445 | large | medium-high |
| Plaster wall drawn in code | 7,764 | small | low |
| Outdoor scene behind the window drawn in code | up to 16,000 | medium | low |

- **The desk** is straight horizontal oak grain: bands of slightly varying brown with a
  highlight and the front edge, and the keyboard, PC and mouse cover much of it. The best
  of these — a plain repeating texture with nothing hand-drawn in it.
- **The carpet** is a mottled pile: two scales of value noise plus a warm gradient would
  come close, but there are painted shadows under the furniture and a worn path that a
  noise field will not reproduce, and it is a large part of the bottom of the picture.
- **The deck panel** is the biggest painted surface after the room, but the 77 KB figure
  is the whole metal area including the screws, the lettering, the cassette bay surround
  and the VU faces. Only the flat brushed metal behind all of that is genuinely
  procedural, and the deck is the showpiece.
- **The plaster** is fine stucco with a vertical light gradient — easy and safe, but only
  worth 7.8 KB once the bows, garland and stockings are excluded, which they must be.

### Judged not worth doing

- **The room background as a whole.** It is painted throughout: the carpet, the brick, the
  wood grain, the curtain fabric, the rug. The plainest region in it, the plaster wall, is
  worth 7.8 KB. There is no 200 KB here, and the earlier estimate in this spec that said
  so was wrong.
- **The rack close-up.** 106,725 bytes of it is the nine painted spines — each one a
  different illustration (a lion dance, a guitar and amp, a sunset grid, a computer and a
  waveform). Recolouring one spine nine times would throw all nine away.
- **The cat, 72,964 bytes across 36 frames.** Hand-painted with character, and the centre
  of the room's charm. `props.c` already has a drawn fallback (`draw_walk_cat_proc`) for
  when the frames are missing, and it is visibly a different animal.
- **Faces, the painting on the wall, the polaroids, the cards.** Painted; small anyway.
- **Compressor tuning.** Measured: `lc` 0/1/2 and an 8 MB dictionary change nothing or
  make it worse on all four big backgrounds, and delta prefilters (left, up) make them
  14-51% worse. There is nothing left in the settings.

## TV movie channels

The text on the channels is quoted, not paraphrased: 73 lines were replaced with the real ones.
Dickens and 'Twas the Night Before Christmas are public domain and quoted exactly; the rest are
catchphrases and famous short lines, two to five words each, one or two per work.  The shopping
channel, the advert break and the game show use the trade's own stock phrases.  Sound effects
(SPLASH!, CLANG, SNAP!) are left as sound effects, and four channels whose originals have no
dialogue at all -- the snowman, the clay fellow, the cat and mouse, the desert bird -- keep
theirs.  The tiny font gained an apostrophe and a comma so the lines could be punctuated.
`build/review/tv_text.md` lists every line by channel and shot.


Sixteen extra channels sit between the game console and "off": 126 eight-second shots in all
(five to nine per channel) on a loop, drawn entirely in code (`src/tvmov.c`, no artwork on the
disk). They are our own pixel drawings of remembered moments from well-loved films and
programmes - pantomimes, nothing copied from a real frame - and since 21 Dec 2026 the set names
the film outright when you hold Space.

In order: It's a Wonderful Life (bridge and angel, main street, the bell, the dance floor over
the pool, the collection, the stone at the window, the wings, the run on the bank, the boy
through the ice); Home Alone (burglars, hands on cheeks, paint can, sledge out of the door, the
sundae, toy cars underfoot, the toy spider, the church, the pair on a rope); Scooby-Doo (van,
corridor chase, unmasking, the tall sandwich, the crate trap, the signpost, the laboratory, the
dark lake, the walking armour); Titanic (night, bow at sunset, iceberg, the band playing on, the
staircase, the lifeboat, the flooded corridor, the morning after, the dock); Gumby (the pony, the
ball, the storybook, the wall, the trumpet, the flying machine, the cake, flattened); Short
Circuit (storm, reading, butterfly, dancing, the coat disguise, painting, switched off, the truck
chase); Star Wars (crawl, ship chase, duel, the round station, the trench, the walkers, the swamp,
the jump to the stars); The Goonies (bikes, boulder, the ship in the cavern, the map, the chute,
the organ, the coins); The Snowman (building him, midnight, the kitchen, hand in hand over the
sea, the party, the sledge ride, the cat, the puddle); a nature documentary; the shopping
channel; the Yule Log; the advert break; Die Hard; The Price Is Right; the games channel
(platform, maze, falling blocks, invaders, bats and ball, the dog and the ducks, a racing bend,
hopping across the road).

**Shading, 21 Dec 2026.** Sixteen colours and no disk space for more, so depth comes from weaving
two of them: on a 120-wide picture a checker of two colours reads as a third. Four helpers in
`tvmov.c` do all of it - `Dth` lays one woven band, `Ramp` stacks them into a vertical gradient,
`Glow` gives a lamp a solid core and a woven skirt, and `CiSh` shades a ball along its own edge
(dithering a rectangle over a sphere cuts a square out of it). They write whole rows, so each
costs about what a fill costs, and sharing them made the richer channels *cheaper* than the flat
ones they replaced: the whole redraw of twelve channels cost 5,632 bytes of floppy.

Two rules learned by looking at the result true size, both worth keeping:

- `Glow`'s backdrop argument must be the colour actually behind it. Pass black against a lit wall
  and it paints a black donut, not a halo.
- A halo wider than the thing it surrounds merges its neighbours. Lit windows on a tower need the
  dark glass between them to survive, or the whole tower goes to one yellow slab.

The Yule Log is left exactly as it was, and so is the lightning-bolt shot on Short Circuit. **The
games channel stays flat on purpose**: a Pac-Man maze or an Invaders field with a graduated sky
would look less like the real thing, not more, because flat colour is what the eye recognises in
those machines. The only shading there is shading the machines did themselves - a bevel on the
falling blocks, the two-tone grass the console drew with its own checker, and a banded road
running back to a hazy horizon.

Each channel gets the sixteen palette entries at `PAL_TV0`; `pal_ovr` in `tvmov.c` swaps single
entries for the channels that want a different set (fire, ice, stop-motion, the ghost story, the
shopping chrome, the tower). It's a Wonderful Life is greyscaled, which was always the right call
for a black-and-white film: that whole channel works on one ramp from black to white, and the only
warmth in it is the shape of a lit window.

Hold **Space** and the set says what it is showing, in a line under the TV (`ch_names` in
`src/room.c`). Since 14 Dec 2026 that line names the film or programme outright - It's a
Wonderful Life, Home Alone, Scooby-Doo, Titanic, Gumby, Short Circuit, Star Wars, The Goonies,
The Snowman, The Yule Log, Die Hard, The Price Is Right - and keeps a plain description for the
four channels that spoof no single title (the nature documentary, the shopping channel, the
advert break, the games channel).
The owner asked for the names on 14 Dec, having judged the fan-art use of short lines and titles
to be no copyright risk; before that the line carried descriptions only. `docs/TV_CHANNELS.md`
lists every channel, what it spoofs, each shot in order and the exact words on screen. Clicking the TV steps through
every channel; when the room is idle the TV goes game console, then a random film, then the snowy
scene.

Cost: the channels take **50 KB** of the floppy (88,576 bytes free before, 37,376 after), of which
about 1 KB is the Space caption. `tools/tvcap/` builds a DOS grabber that renders every shot of
every channel to PPM contact sheets under DOSBox-X, so they can be looked at without playing
through: `sh tools/tvcap/run.sh`.

## Tracker tunes from public archives (research and project policy)

- MOD playback is implemented below; the archive XM collection is retained as source material.
- The Mod Archive, searched for christmas, xmas, jingle, carol, noel, santa, silent night, snow:
  465 modules. 455 are under the site's default "Mod Archive Distribution" licence, which allows
  passing on the unmodified file but not bundling it in a program or game without the composer's
  permission. Ten carry a free licence (CC0, public domain, or CC BY-NC-SA); none of those is both
  a Christmas tune and small.
- 65 of the 465 are 25 KB or smaller (chip-style MOD/XM), which is what the floppy could hold.
- The owner explicitly allows the supplied tracker collection in this repository; see
  `AGENTS.md` and `gift/README.md`. Keep original files, composer credits and available
  source/licence notes. This project policy does not change individual module licences.
  Repository inclusion alone does not add a tune to the web version or floppy.
- Full scripted tour of the build the same day (room props, window, photos, PC present, TV
  channels, rack, deck, game, menu, exit): ran to the end, screens as expected.

## Gift tunes: tracker modules (built)

- `src/modplay.c` plays ProTracker modules (4-channel M.K. and 6/8-channel xCHN, 31 samples, the
  usual effects) through the mixer, one sample per call, so the tape engine keeps the clock: PLAY,
  PAUSE, F.FWD, REW, the counter, the liner notes and the five-minute side all work as for any song.
- A gift tune takes one place on a tape side whatever the music device. It runs to its own end or
  to the limit given for it, and fades out over the last 2.5 seconds if cut.
- Folder `gift/` contains tracked source modules and `tunes.txt` with one line per selected module
  (`FILE.MOD|TITLE - COMPOSER|longest seconds|tape|side|place`). `tools/package.py` packs the
  modules into `dist/GIFT.DAT`, which rides on the one floppy beside everything else. GIFT.DAT
  stays out of Git, `docs/` and the web bundle: the modules are the owner's under their licence.
- Tested with a home-made module: length, pitch and seek natively; on the 8-bit tape in DOSBox-X
  it played, showed its title on the liner card, faded at its limit and handed over to the next song.
  Then with twelve real 4-channel modules from The Mod Archive (the owner's supplied gift folder):
  all loaded, ran 15 to 77 seconds each, and played on the 8-bit tape in DOSBox-X with titles and
  credits on the liner card, at the same recorded level as the other tape songs.
- Each line in `tunes.txt` may end with a loudness percentage; the build machine's preview
  renders (`gift/preview/*.wav`) are how the levels were set.
- The gift set may run over 1.44 MB while art is being moved into code: the build then says by
  how much and leaves the files in `dist/` without writing the image.

## The drawn shelf's tapes

Beside the painted rack stands a second unit drawn entirely in code (`src/rack.c`): no
artwork, the woodwork sampled from the painted rack so the two match. It holds whatever
tapes will not fit the painted rack's nine slots. First on it is a song tape:

- **BONUS STAGE** - the console-era tape, in the 16-bit style, added on 14 Dec 2026 for
  the tunes the 16-bit tape had no room to play on the FM chip. Side A: Sleighbell
  Speedway, Starlight Overdrive, The Snow Fortress, Frostbyte Zone, Pixel Snowball
  Fight. Side B: Winter Harvest with the Christmas layer, Korobeiniki, Sleigh of
  Thunder, Jingle Bells / Korobeiniki, In the Hall of the Mountain King. Five of its ten
  places have an FM tune; it is on every build, gift file or not.

Then three tapes of tracker modules, each a mood, filled from `gift/`, which are the
owner's own and on no build but theirs:

- **SILENT NIGHT** - the slow and the hushed. Two Silent Nights, Snowman, Noel,
  Christmas Tune, Santas Dream, Goto80's Xmas.
- **SLEIGH BELLS** - the bright and the busy. Jingle Bells, Xmaschip, Jingle Bells 2,
  Nuke's Xmas 1, Snowfall, Jingleballs.
- **PLAYER ONE** - the arcade tape. Bubble Bobble, Metroid, Pokemon Center, Pac-Man,
  Street Fighter 2, Final Fantasy, Mega Man 2 (Air Man), Castlevania.

Each track is capped at 90 seconds (Castlevania at 120), so a side runs four to seven
minutes. The liner card writes out whatever a side actually holds: a slot with no module
is a ruled line with nothing on it, and it cannot be clicked. Twenty-one modules cost
177 KB packed on the floppy.

## SANTA BRO's items

The set from the game it nods to, in the spots that game would put them:

- **The cocoa** (a question block, early in world 1-1) makes Santa big. Bumped again
  once he is big, the same kind of block gives **the fire flower** instead - after which
  X throws a snowball that skips along the ground and knocks a snowman over.
- **The starman** sits inside an ordinary-looking brick in the upper row near the end of
  the first level. It bounces along the ground until he catches it; for ten seconds he
  twinkles, nothing can hurt him, and anything he touches falls over. He flickers for
  the last two seconds as a warning.
- **The extra life** comes two ways: a green mushroom out of a brick in world 1-1, and
  one hidden block in the whole game, at tile 36 of the first level, with nothing drawn
  there until you jump into it.

Powers are lost on a death, as they should be.

## The deck's small knobs

The painted render drew the dial ticks around BASS, TREBLE and BALANCE long enough that
the nine o'clock tick ran into the label beside it, and the six o'clock tick of one knob
met the twelve o'clock tick of the next, so the three looked threaded on a rod. The
converter now medians the ring just outside each knob to take the old ticks out without
disturbing the panel's brushing, and lays down a proper scale: eleven ticks over the 270
degrees a real potentiometer turns through, which leaves the bottom clear. The volume
knob is left alone - it stands clear of everything.

### Magenta specks in the painted art

The source paintings carry their own speckle: lone violet and hot-pink pixels scattered
over the carpet, the wallpaper and the deck's panelling, left there by whatever drew them.
They are in the artwork before the converter touches it, so `despeckle()` -- which only
catches pixels the dither sent somewhere absurd -- never saw them, and quantizing
reproduced them faithfully.  On screen they read as damage, because nothing else in the
room is that colour.

`demagenta()` takes them out before quantizing.  The test is hue, not brightness: a pixel
that reads magenta where its 5x5 median does not.  It is replaced by the 3x3 median, which
leaves anything genuinely pink that is more than one pixel wide -- a tree bulb, a glint --
untouched, because there the median is pink as well.  Three passes clear two-pixel clumps.
The tree's own rectangle is skipped outright, since its bulbs are meant to be pink.

Applied to the room, the deck close-up and the rack: 12,539 pixels replaced.  Measured on
screen, the deck view fell from 736 stray pink pixels to 29 (one of them on the deck panel
itself) and the room view from 1,394 to 110.  The images compress slightly better without
the noise, so the floppy gained 2 KB.

## Running on real hardware

Audited and, where it could be, measured.  DOSBox-X was configured to stand in for a
period machine: `core=normal`, `cputype=pentium_slow`, `cycles=fixed 35000`, which is in
the region of a Pentium 90.

**What it needs.**  A 486DX or better with a maths coprocessor -- the program is built
`-march=i586` and uses floating point throughout, and DJGPP ships no FPU emulator with it,
so a 486SX will not do.  About 4 MB of free memory: the three data files decompress to
2.87 MB, the back buffer is another 480 KB, and CWSDPMI is stubbed in with paging off, so
all of it has to be real memory and there is no swap file to fall back on.  That also
means it needs no hard disk, which is the point.

**Video.**  It asks VBE for mode 103h, takes the linear framebuffer when the card offers
VBE 2.0 with one, and otherwise drives the banked window, stepping by the card's reported
granularity rather than the window size.  Both paths were run: 35.3 fps median with the
framebuffer, 35.6 banked, so an older VESA 1.2 card costs nothing here.  If the card has
no 800x600x256 at all it falls back by itself to VGA mode 13h, which every VGA card has.

**Speed.**  At Pentium-90 speed the median is 35 fps, the fifth percentile 17.  The slow
frames are the full-screen redraws when a view opens or the channel changes, up to 150 ms
for all 480,000 pixels; everything else repaints only dirty rectangles, 32,000 pixels in
an average frame.  So: smooth, with a blink when a view changes.

**Sound.**  The card is found from the BLASTER variable the user's own sound driver sets;
nothing is assumed about the port, IRQ or DMA channels.  The DMA buffer is taken from
conventional memory with `__dpmi_allocate_dos_memory`, which is physically contiguous and
below 1 MB as the DMA controller requires, and it is aligned past the page boundary rather
than allowed to straddle it.  The interrupt handler and the data it touches are locked.
Run with no card at all the program is silent and everything else still works -- checked.

**Mouse.**  Int 33h, with the arrow keys as a fallback when no driver is loaded.  No
driver ships on the disk; there is no room for one.

**The disk.**  A data disk, not a boot disk: its boot sector prints a message rather than
hanging.  It carries one FAT copy and a 32-entry root directory instead of the usual two
and 224, which is valid FAT12 and buys about 10 KB -- but it means a bad sector in that
one FAT has no backup to be rebuilt from.  512 bytes free, which is one cluster: exactly
enough for the program to write XMAS.CFG on its first run, and not enough for anything
else.  Screenshots are 480 KB and cannot go there.  The whole thing was run end to end
from the floppy image mounted as A:.

**Not tested, and cannot be here:** real silicon.  Everything above is DOSBox-X standing
in for it.

## The second floppy (done, 16 December 2026)

`dist/XMASDSK2.IMG` holds `GIFT2.DAT`: 39 songs, the `#DISK2` lines of `gift/tunes.txt`, about 0.6 MB in
memory, packed. Beside the program it is simply read, which is how a hard disk and the web version get it. Run
from A: or B:, the program asks for disk 2 once, in text mode, and then for disk 1 back, because the
settings, the voice driver and the swap file live there; Esc goes without. Tested from a floppy image:
the prompt waits, Esc goes on, and with the wrong disk in it goes on. An actual change of disks has not
been tested. The painted rack spines left disk 1 the same day (28 KB): labels are drawn from the
tape's own name.

### The plan it was built from

Disk 2 is optional. Everything on disk 1 works without it, and nothing on disk 1
changes when it is there. Measured figures below are from the build of 13 Dec 2026.

### What already works in its favour

- `dat_load_extra()` (`src/dat.c:94`) appends another `XM26` file's assets to the
  table and shares disk 1's palette. `src/main.c:250-251` already calls it twice,
  for `PC.DAT` and `GIFT.DAT`, and a missing file is simply skipped.
- It reads the whole file, decompresses every blob into `malloc`ed memory, then
  frees the file buffer. Once a `.DAT` is loaded the disk it came from can be
  taken out: nothing is read from it again.
- The tune tables are already data, not code. `read_table()` (`src/music.c:83`)
  parses `asset|TITLE|seconds|tape|side|slot|gain` lines out of the `fmtunes` and
  `modtunes` entries, and appends to one array, so a third call on an expansion
  file's own table needs no new parser.

### What has to change

- `MAXFM` is 48 (`src/music.c:54`) and is the real ceiling, not the disk. Disk 1
  carries 21 modules: 541,517 bytes raw, 177,381 packed, mean 25.8 KB raw and
  8.4 KB packed. Twenty-seven more would fill the table and take about 230 KB of
  disk 2 and 1.24 MB of RAM resident, leaving most of the disk empty. Raising
  `MAXFM` is a one-line change; the RAM it costs is not, so the cap is a decision
  about the target machine's memory, measured at about 26 KB resident per module.
- `tape_titles[]` is compiled in (`src/music.c:11`) and `rack.c:143` indexes it
  directly. A new tape needs its name from data: make the array writable and let
  an expansion table fill the drawn-shelf slots.
- `NUM_TAPES` is 12 with nine on the painted rack (`src/xmas.h:163-164`). The
  drawn shelf already hides a slot with nothing on it (`rack.c:42,52`), so spare
  slots cost nothing when disk 2 is absent. Four more would be `NUM_TAPES 16`.
- `tape_list[NUM_TAPES][2][5]` fixes five songs a side. A tape of six needs that
  dimension raised, which is cheap, or the sixth goes on side B.
- `XMAS.CFG` is written next to the EXE (`src/config.c:47`), which is disk 1. If
  disk 2 is in the drive when the settings are saved, the write lands on the wrong
  disk or fails on a write-protected one. Resolve the path once at startup, and
  treat a failed write as nothing worse than settings not sticking.
- CWSDPMI writes `CWSDPMI.SWP` to the current directory if it runs short of
  memory. On a floppy that is slow at best and an "Abort, Retry, Fail" at worst.
  Either keep RAM below what the machine has, or set a swap path off the floppy.

### How the swap works

One drive is the normal case, so the program loads disk 1 fully, then before it
leaves text mode asks: insert disk 2 and press a key, or press Esc to go without.
Everything is in memory by then, so disk 1 can come out. The parent does the
swapping; nothing in the room asks a child to change disks. A second press of the
same prompt is not offered: this happens once, at launch.

### ROMs: not possible as the program stands

The emulator was deleted on 13 Dec 2026 (`8d375ce`) because it played the one
cartridge badly. There is nothing left that can read a `.nes` file: no loader, no
mapper, no PPU. A disk of ROMs would have nothing to run it. Putting that back is
not an expansion-disk change; it is restoring about 37 KB of dropped source and
then fixing the corruption that got it dropped. Songs on disk 2 are a small,
contained change. ROMs on disk 2 are a different project, and the games the
console plays now are ours and already on disk 1.

## Selected skyline and clean carpet - 15 December 2026

The selected city is the Pike Place Market version preserved in bd63ecf, with
the red PUBLIC MARKET sign and clock. Its extracted city layers and Seattle
modifications are in `assets/source/title/reference_city/`; the original
512/256-pixel loops and 2:1 scrolling are retained. The current persistent title
tune alternation and real-time chip-music stepping are preserved.

`assets/source/room/cat_floor_clean.png` replaces the complete fur/shadow halo
in the fixed room render, at source position (550,780), size 340x205. Both the
room and cat background restoration now use the clean carpet. The original cat
is active. The build retains all nine floppy files, with 1,024 bytes free.
`python tools/verify_title_data.py` reads XMAS.DAT back and verifies the visible
colours and transparency of all twelve packed title images.

Foreground spacing update: the primary landmark silhouettes now have their own
768-pixel placement loop, with at least 14 pixels clear between buildings and
32-pixel gaps following the Space Needle and Kingdome. Pike Place is in the
opening group. Overlap is retained only within the dense background planes;
the original background 512/256-pixel loops and 30/15 px/s speeds are unchanged.
The packed-data verifier checks every primary boundary and the wrap seam.

## Sound on the published page, measured (15 Dec 2026)

The owner reported the browser sounding warbly. Three separate faults were found and fixed,
and the page was then measured at commit 300f23e, bundle byte-identical to the repository:

- The emulator ran at `cycles=max`, which lets the emulated CPU speed wander in a browser
  tab. Since the audio is clocked off emulated time, the pitch wandered with it. Now a fixed
  cycle count, with the mixer's prebuffer raised from 50 ms to 100 ms.
- `fm_service` advances by the real time since its last call, not to the position it is
  handed. It was called once per drawn frame, so the notes moved in whatever lump a frame
  took: 16.8 ms of jump per half-second at the browser's speed. It is now ticked through the
  drawing, including inside the aurora's column loop and the building loop, which are 27 ms
  and 15 ms of a 58 ms frame. Measured result: 1.4 ms.
- On the module's turn the title loaded a random tape about 35 s in, because the hand-over
  branch was guarded by `use_fm`, which is false then. The tape's first module took the one
  module player away from the title and the tune changed mid-screen.

Measured afterwards on the live page: the SNES title tune holds 1.360-1.364 s a bar for 70 s
against 1.364 wanted; the FM title tune 2.43-2.45 against 2.45; a tape song's eight strongest
tones within 1 cent of the reference at four points across 50 s, no gaps; and both tunes
appeared across three visits, so the turn-taking varies.

No known fault remains, and on 16 Dec 2026 the owner listened to the published page and
confirmed it: "Sounds right now." That is the part measurement could not settle, so the
warble is closed.

Worth keeping in mind if it ever comes back: none of the three faults was the one first
guessed, and all three were found by measuring rather than by listening -- but only listening
could say when it was over.

## Dark landmark restyle - 16 December 2026

Space Needle, Kingdome and ferry now use the dark foreground wall palette
instead of bright snow/white fill. Their registered frame sizes, pivots and placement are
unchanged. Saucer windows, roof-panel seams and deck-window grids supply
detail with restrained highlights. Ferry wake/reflections are dimmed too.
Review PNGs are in `assets/source/title/dark_landmarks/`, with the prior
artwork archived. Needle and Kingdome replace the existing indexed ti_l0/ti_l1 sprites; the ferry
remains procedural. Existing pivots, layout and 26-colour palette budget are retained.

### Landmark shape and lighting refinement

Needle now has a shallow lens-shaped top house, narrow high waist and separately
shaded legs. Its red beacon has a compact pixel halo and observation windows use
bright cream/cool office-window colours. Ferry deck/pilot-house windows use the
bright end of the title window ramp. Kingdome roof seams are projected radial
curves from the crown to the perimeter, without the previous rectangular grid.
Indexed frames/pivots and foreground spacing are retained. Authoring script:
`tools/refine_title_landmarks.py`; previous dark art is archived.

## Downtown towers to scale - 16 December 2026

Columbia Center, Smith Tower, Rainier Tower, 1201 Third, Two Union Square and the
Municipal Tower were redrawn from photographs by `tools/title_towers.py`, at one scale
(933 ft = 157 px), and stand in their real order from north to south. The Space Needle
keeps its three-quarter size because it stands farther back. The old six are in
`assets/source/archive/title_towers_v1/`. Drifting clouds, fog and a thinner aurora
were tried the same day; the owner saw them and had the sky put back as it was.

Later the same day: Columbia Center redrawn from the owner's model as one black building (a
single shaft, the top drawn in, one lower piece joined to its flank), and the other five put in
one set of evening blues with lilac, pale blue and amber windows, from `near.png`. The earlier
colours are in `assets/source/archive/title_towers_v2/`.

### The opening pan, and a packed city - 16 December 2026

- **Pan.** The title opens on the stars, holds, and comes down to the waterfront between 1.2 and
  7.2 seconds. `pan_y` is how far the shore still has to rise; each layer moves by its own share
  (`PAN(k)`). The sideways scroll is still until then and gathers way over three seconds, as the
  original's does.
- **Layers.** Mountains, far city (0.30) with a second rank of silhouettes, a packed middle row
  (`midb`, 0.50), the Space Needle (0.60), a packed row close behind the landmarks (`town`, 1.0) and
  the landmarks themselves, still not overlapping, on a 640-pixel loop (was 768). The two packed rows
  are made at start-up by `build_row()` and cost the disk no art.
- **Speed.** At rest the feet of the far rows are not drawn, since the near ones cover them, and
  gapless lines are copied whole: 33 ms a frame through the pan and 50 ms with the lettering up at
  60 000 cycles (40 and 49 before all this).
- **Piers.** Two timber piers fixed to the sea wall, moving with it. They were still before, at the
  owner's word; with the shore passing behind them they looked wrong.

### The intro made fast, and the cassette deck redone - 16 December 2026

- **Intro speed.** 56 ms a frame at 60 000 cycles with the lettering up, now 21. Every building row,
  the mountains and the landmarks are drawn from runs worked out beforehand (`Strip`), and so are the
  big letters (`Words`); those are pixel for pixel what they were. The aurora is done in whole
  numbers off the sine table; half the bay's lines are worked out each frame and the rest kept.
- **The card doubles the picture.** `vid_half()` looks for a 400x300x256 VESA mode with a linear
  framebuffer and the intro uses it; a card without one gets the old way. `/nohalf` turns it off.
  **untested on a real card**
- **See-through black.** `quantize()` let the darkest pixels pick the palette's padding, which came
  round to index 0, the transparent one. That was the speckle in the deck's lettering. They are
  PAL_BLACK now, in every picture.
- **Deck view.** The deck is at the top of the screen. Below it lie the cassette and its case, with
  the track list written on the card: nine kinds of cassette and of card after the owner's own
  photographs and scans, drawn in `src/liner.c`, with house brands.
- **Badge.** `deck_badge()`: black plate, tuning fork in a gold ring, an arrow under DANDY.
- **Spines.** Each tape's spine in the rack has its own drawn pictures (`spine_art()` in `src/rack.c`).
- **Sing-along.** Four more songs on the PC's singing disk, words and tunes original.

## MIDI sing-alongs � 16 December 2026

The Dandy PC's fourth disk now lists Saved by the Bell and Super Mario Brothers
Super Show alongside the seven existing songs. Saved by the Bell uses the
owner-supplied MIDI vocal track and lyrics, with near-simultaneous harmony
attacks reduced for one voice. Its complete timeline is 55.5 seconds.
Mario is an approximate vocal/rap transcription of the supplied MP3, not the
full backing arrangement: 110 word notes, 59.136 seconds, with MIDI lyric
events. Its editable note/word timing JSON and new MIDI are in
`assets/source/pc/midi/`. Rap pitch and sampled interjections remain approximate.

Scores retain the legacy eighth-note format; an optional third header field
sets units per eighth for MIDI precision. `R` is a rest and an optional fourth
token field sets note-off time. Underscores bind words on one attack. The
singer holds 256 events, caches eight raw spoken syllables and fits pitched
syllables to their duration with WSOLA. Existing songs keep their old timing.
Only text scores enter the floppy; MIDI, source audio and review WAVs are not
runtime assets. Open the PC with C, choose disk 4, then select a song with
the arrows and Enter. Esc stops it; Enter after the end replays it.

Verification: real SBTALKER under DOSBox-X rendered Saved by the Bell (158
events, 156 voiced), Mario (126 events, 110 voiced) and legacy Jingle Bells
(51 voiced events). Saved by the Bell was checked in the PC screen as well.
Review harness: `tools/render_singalong.c`; rendered audio stays out of Git.

### Sing-along selection � 17 December 2026

Removed the previous list's entries 4-6: The Plumber Elves' Rap, No School
Snow Day, and Room at Our Table. Scores are archived, not packed at runtime.
Added five short traditional melodies: Silent Night (first verse),
O Christmas Tree (refrain), Twinkle Twinkle Little Star (first verse),
Row Row Row Your Boat, and Are You Sleeping. Eleven active songs fit in the
existing single-column menu. The six retained songs keep their scores.
Fixed the disk menu so its spacing no longer depends on the song-list length.

All five new scores rendered through real SBTALKER in DOSBox-X: 46, 30, 42,
27 and 32 voiced events respectively. This verifies runtime rendering,
not subjective sound quality; the owner's singing-quality complaint remains
separate from this requested change to the selection.

## Optional RAM content and procedural effects � 17 December 2026

Dandy PC I opens disk-to-RAM import, scanning A/B or the current folder for
MOD songs, existing GIFT2 packs, prepared DTV clips and DGA adventures. Loading
and library screens explain that copies live only in RAM and disappear on exit
or reboot. Imports survive closing/reopening the PC and source-disk ejection.
There is no startup disk-2 prompt. Pack songs retain original gain/cassette
placement and refresh the shelf/rack; repeated scans are deduplicated. The
catalogue is bounded, malformed files are skipped, and the fixed room asset
table is never reallocated. Full formats and usage: CONTENT_IMPORT.md.

The optional DANDYADD.IMG includes the extra music and an original TV loop,
cat adventure and tracker chime. The base card starts independently. The
browser provides the optional files on its emulated disk for explicit F scans.

Intro bulbs now vary gently on individual phases, including filament brightness.
Individual window-pane groups switch at independent slow intervals; facade and
cornice pixels are excluded. Columbia Center, Two Union Square and the Municipal
Tower have red roof beacons. Space Needle fireworks are queued by actual MOD
loop counters or FM loop boundaries and launched from the Needle's position;
three salvos use a fixed 112-particle pool. No new title image assets are needed.

The left cassette label has compact pen-stroke game doodles and four dancing
poses. Shared bodies, heads, game props and deterministic per-track flourishes
cover the current game families; only the small doodle area animates at 6 fps.
Actual track changes refresh the title and subject. No bitmap frames are stored.

Goemon fanfare transitions directly into the theme: no 1.5-second player tail
or 3-second inter-track pause, trimmed silent ending for the supplied conversion,
and skipped theme lead-in. An offline render measured the next track at 3.869977
seconds and roughly 30 ms between audible tails/attacks. Original files stay
unchanged; unrelated track spacing is retained.

Space is recovered with linker GC and losslessly optimized LZMA streams. The
redundant XMAS.BAT is omitted; launch XMAS.EXE. The image must include all runtime
files and reserve at least 512 bytes for settings; incomplete images are rejected.


## Intro controls and loop choreography (17 December 2026)

- The fir is single pixels of Christmas green, each with a strength of its own. Six
  parcels of 78 loosely scattered dots, the eight corners slightly larger.
- `[T]` hides/restores the title, year, Enter prompt and bottom help text. `[F]`
  fires at once; rapid presses accumulate (at most 32 waiting). `[M]` changes the
  music; Enter enters the room.
- The song's end: the view slows to a stop where a gap in the waterfront, opened
  while still off screen, has the Needle in its middle. It zooms through the gap,
  the front buildings passing out of the frame, then looks up. Twenty seconds of
  fireworks follow, in all directions and three kinds of burst, each on a note of
  a fanfare written for them, with the northern lights drawn down. Then up to the
  stars, the title song from its beginning, and the opening's pan down.
- The boom is two-operator FM rendered into RAM, varied in pitch. Frame
  presentation limits visible timing precision on slower machines.
- The Kingdome is floodlit from its eaves, after the owner's photograph. A radio
  mast with seven red lamps stands far behind the city.
- Reindeer have phased fore/hind leg gallops. The lead animal has a softly
  pulsing red nose, with the disconnected muzzle speck removed. A small grey
  cat with charcoal stripes, ears, tail and running legs leads the team.
- Camera scratch, particles and note queues cost RAM only. No new bitmap,
  animation-sheet or sampled-audio files are shipped. Cold setup helpers are
  compiled for size while frame rendering retains its faster optimization.


## Small waterfront additions

Three small Christmas boats cross the foreground with colored strings and short
reflections. Road traffic has shared sedan/wagon silhouettes, separate windows,
wheels, tail lamps and headlight pools on the pavement. A short double-deck
Alaskan Way Viaduct section scrolls with the waterfront while preserving the
fireworks gap. An occasional small airliner crosses the sky with navigation
lights and a white strobe. These additions reuse the intro palette and require
no additional bitmap or sampled sound assets. The 1.44 MB release retains all
runtime files and one free 512-byte settings cluster.

## Sky, toggles and phones (17 December 2026, later)

`src/titlesky.h` draws the real eastern sky over Seattle (seen from the Sound, the city is east):
`tools/title_stars.py` writes `src/starmap.h` and checks each star against its constellation. It
turns an hour of the night per 100 s. Aurora: usually one curtain, sometimes two or none, never
near the moon. Keys: C tree, A aurora, O fireworks off (also skips the closing camera move), S
screen saver text; all key help is in the one scrolling line. The Kingdome now uses the towers' blues
(`title_kingdome.py`); the floodlit tan version is in `assets/source/archive/kingdome_floodlit_v3/`.

`docs/index.html`: nothing starts until TAP TO START. That finished tap creates and wakes the
AudioContext that js-dos is later given; do not go back to autostart on load, phones stay silent.
Finger taps are turned into pointer move, then press, in `followMouse()`.

The intro is left only by Enter, or a click or tap on the moon or Santa's team (`on_start()`), at the
owner's request; no other key or tap does it. The page maps the pointer to 800x600 in every mode.

Screen saver ([S], or by itself after 90 s untouched; then any key or the mouse ends it): a 60 s cycle, text
about for 20 s, shrinks for 5 while fading, then 34 s of picture alone. Music goes title song, fireworks, three
shuffled tracker tunes from the disk (`music_shuffle()`), the other title song, and round. [M] skips on.

## Sing-along voice - 21 December 2026

At the owner's request Saved by the Bell and Super Mario Brothers Super Show are off disk 4
(archived in `assets/source/archive/pc_singalongs_removed_2026-12-21.txt`); nine songs remain.

The singer was rebuilt so the songs sound sung rather than spoken on a note. Measured on
renders of the real SBTALKER under DOSBox-X: before, 19 to 36 notes per song were more than a
semitone off (the speech was resampled, which also squeezed the vowels, and WSOLA with a window
one pitch period long blurred the pitch); after, every note is within a semitone and steady
(pitch spread inside a note about 0.3 semitone). `talker_sing_pcm()` (src/talker.c) finds
SmoothTalker's pitch pulses and lays them down one sung period apart (TD-PSOLA), keeps the
consonants at spoken length and holds the loud vowel, adds a 5.5 Hz vibrato to notes longer
than 0.4 s, and levels every vowel (spread of syllable loudness about 10 dB before, 4 after).
Consonants before a vowel start up to 0.12 s early so the vowel is on the beat. Slurs
(`night-` then `-`) are one held word that glides to the next pitch; Silent Night uses them.
Some respellings tested better with speech recognition (mor-ning, heh-vun, jah-lee, faa laa).
Loading at Pentium 200 speed is faster than before (pitch search in whole numbers on a
quarter-rate copy, a table for the window).
