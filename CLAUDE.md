# XMAS 2026 — current art handoff

Read `AGENTS.md` for project requirements.

## Use the refined Seattle title landmarks

The owner requested that these assets be used in the title scene. They are
already integrated in commit `67379e8`; keep that integration when making changes.

- Space Needle: `assets/source/title/reference_city/landmark0.png`, indexed
  41×110, pivot (20,110), transparent index 0. Use its corrected shallow saucer,
  narrow waist, separate legs, bright observation windows and red beacon halo.
- Kingdome: `assets/source/title/reference_city/landmark1.png`, indexed 105×34,
  pivot (52,32), transparent index 0. Keep the roof ribs radial, converging on
  the crown, rather than a rectangular grid.
- Ferry: the active art is `draw_ferry()` in `src/title.c`, called by
  `draw_waterfront()`. Keep its bright deck and pilot-house windows with the
  subdued hull. `assets/source/title/dark_landmarks/ferry.png` is a review
  capture, not a separately loaded runtime sprite.

`tools/build_assets.py` packs the Needle and Kingdome as `ti_l0` and `ti_l1`;
`src/title.c` loads and renders them. Use these existing asset slots, not a
second set of landmark sprites. Keep the shared landmark palette within 26
colours and preserve registration and parallax placement. Primary foreground
buildings must remain separated; overlapping buildings belong on secondary layers.

`tools/refine_title_landmarks.py` authors the current Needle/Kingdome PNGs.
The older `tools/title_landmark_art.h` is historical offline geometry, not the
source of the active refined sprites. Review images and notes are in
`assets/source/title/dark_landmarks/`; superseded artwork under
`assets/source/archive/` must not replace the active art.

When changing runtime art, rebuild and check the DOS title, indexed palette,
sprite registration and floppy budget. Publish the rebuilt `docs/xmas.jsdos`
and its cache-busted `docs/index.html` together with the source changes.
The live page uses branch `xmas-program`, directory `/docs`:
https://synchrite.github.io/xmas2026/ . Leave the separate `xmas2026b` preview alone.

## Current Dandy PC sing-alongs

On 21 December 2026 the owner removed Saved by the Bell and Super Mario Brothers
Super Show from disk 4 ("get rid of saved by the bell and mario sing alongs").
Keep them out of the active list. Their sections are archived in
assets/source/archive/pc_singalongs_removed_2026-12-21.txt; the MIDI sources and
notes stay in `assets/source/pc/midi/`, and `tools/import_sbaitso_midi.py --write`
and `tools/build_mario_singalong.py` now rebuild only that archive, never pc.txt.
`assets/source/pc/pc.txt` holds the active text scores (nine songs).
Use the existing live SBTALKER path; do not bundle WAVs or sampled audio.
Keep the optional score timing units, rests and gates.

Singing (21 December 2026): `talker_sing_pcm()` in src/talker.c sings each syllable by
TD-PSOLA from SmoothTalker's unslowed speech (`talker_say_raw()`): exact, steady note pitch
with the speaker's formants, the loud vowel held to fill the note while consonants keep their
spoken length, a light vibrato on held notes, every vowel brought to one level. The written key
is moved by octaves so the tune's middle note sits near 116 Hz. Consonants before the vowel
start early (`syl[].pre`, at most 0.12 s) so the vowel lands on the beat. A word followed by
"-" notes is one sound held over them, gliding between pitches, shown as "night~". The old
resample + WSOLA path remains only as a fallback for very short speech. Before/after was judged
with `tools/render_singalong.c` (now mixing with the program's 0.4 s lead and early consonants).

### Song selection, 17 December 2026

The owner removed previous entries 4-6: The Plumber Elves' Rap, No School
Snow Day and Room at Our Table. Keep them out of the active list. They are
archived in assets/source/archive/pc_singalongs_removed_2026-12-17.txt.
Five replacements were added: Silent Night, O Christmas Tree, Twinkle Twinkle
Little Star, Row Row Row Your Boat and Are You Sleeping. There were then 11
songs; since 21 December there are 9. Preserve the compact song-list layout and independent disk-menu layout.
This changes selection; it does not establish that the singing quality is good.

## Dandy RAM importer and current title/cassette effects

Optional content is now loaded through C -> I on the Dandy PC, never by a
startup disk-2 prompt. Supported MOD/GIFT2, DTV and DGA formats and authoring
tools are described in docs/CONTENT_IMPORT.md. Loaded content and extra cassette
availability are RAM only and must not be saved into XMAS.CFG. Preserve the
separate stable asset ownership and duplicate/malformed-file handling.

Title: src/titlelights.h switches individual office panes at slow randomized
intervals, pulses red rooftop beacons and launches three Space Needle fireworks
when the actual title music loops. Bulbs vary gently with individual phases.
The aircraft beacons and fireworks are drawn at runtime, not baked into PNGs.
/titleloopshots is a diagnostic capture of a real music loop.

Cassette: src/linerart.h draws a jointed pen-stroke dancer (angles from the clock, twelve steps a
second: sway, hop, punch, squat-kick, a turn on the spot) with shared heads, hand props and companions
as short hex pen paths; `keys[]` there ties each game's name to its figure. Subjects follow music_song_title(), change
with the actual track, and refresh only a small cassette-label rectangle.
Do not replace these with per-song bitmap frame sheets.

Goemon - Title Fanfare has no player tail or inter-track gap. For the supplied
5.454545-second conversion, playback trims the silent ending at 3.87 seconds;
the following Theme of Goemon skips its 0.36-second silent lead-in. Original
module bytes remain untouched. Other track gaps retain their previous timing.

Keep function/data section GC and lossless DAT packing. Every required file
plus at least one settings cluster must fit the 1.44 MB card image; the packer
now fails if it cannot, instead of dropping files. See tools/test_imports.c,
tools/test_title_lights.c and tools/test_goemon_join.c for DOS checks.


### Intro controls / camera update

`src/titlecamera.h` owns the ending. Nothing on the ground may ever slide sideways
by itself (owner's instruction). About 75 s before the song ends the camera picks
the next stop that centres the Needle, trims its speed to arrive on time, and
`lot_split()` opens an empty lot in the waterfront while that stretch is still off
screen; `front_x()` places town and landmarks around it. The zoom scales the front
layer faster than the back one (`cam_scale`, two 120 KB scratch pictures).
The show lasts 20 s to its own tune (`S_LEAD` etc. in title.c, played by the games'
synth while the title song waits); the song then starts again for the pan down.
F fires at once from wherever the view is, without moving the camera. T toggles
all overlay text, M changes songs (after the show, if one is on).
`src/notetime.c` is a bounded note-event queue: rockets wait at their apex for a
real note. `g_firework()` in audio.c is the FM boom. No sampled audio.
`/titleloopshots` captures the approach, the show and the return.

Kingdome: `tools/title_kingdome.py` authors `landmark1.png` (floodlit, after the
owner's photo); `refine_title_landmarks.py` no longer writes it. The shared landmark
palette is now full at 26. `draw_mast()` is the distant radio tower.

XMAS.DAT, PC.DAT and GIFT.DAT entries may carry an LZMA literal setting in the top
4 bits of the packed length (`lc ^ 3`; see `unpack()` in dat.c and compact_dat.py).
GIFT2.DAT must stay plain: the importer reads it.


### Small waterfront traffic details

`src/titletraffic.h` draws three small Christmas boats (one with a mast), their
colored light reflections, a periodic passing airliner with navigation/strobe
lights, and a short double-deck Alaskan Way Viaduct section. All use existing
palette entries and code; there are no new bitmap frames or audio samples.
Cars in title.c share a small silhouette routine with roof/window variants,
wheels/hubs, tail lamps and projected headlight pools. Viaduct spans use
front_x(), and spans crossing the fireworks lot are omitted, keeping it clear.
The end-of-show particle check now uses NFW rather than the obsolete 112.
The full release still fits 1.44 MB, with 512 bytes free for XMAS.CFG. More
large skyline art will require additional savings or moving optional content.

### Sky, toggles and phones (17 December 2026, later)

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

Later on 17-18 December: the tree stays see-through (the owner rejected a fill under its needles); it is drawn
after the sky and city, so the aurora is behind it. MERRY CHRISTMAS / PRESS ENTER show at full size only: 20 s,
gone at the first key or mouse movement, and never back once the first fireworks show has started (`fired`).
The owner rejected the small returning text and the rippling saver text. The scrolling key line is gone:
"[O] ALL THE KEYS" shows 7 s in every 40 and [O] lists the keys; fireworks off moved to [X]. Screen saver
([S], or a whole title song untouched, or 5 minutes) hides the tree and all text. After the first show the
music goes round the disk's tunes as in the saver, and firework booms drop to `fw_gain` 0.12.
Easter eggs: the cat leads one sleigh crossing in five; a firework burst near Santa sends him tumbling down;
the airliner rolls one crossing in three; a fish jumps every 6.5 s. `draw_ferry()` is now a white and green
Bremerton-run ferry with one stack; it comes in to the terminal shed on the second pier, lies there and leaves,
placed by that pier's position. Single-pixel office panes no longer switch (a guess at the tapered-base tower's flicker).

### Title speed (18 December 2026)

Compile title.c with `-DTPERF=45` for a PERF.LOG of milliseconds per pass (`PT(n)` marks; empty otherwise).
The fir's points and Santa's voxels are projected in whole numbers with table lookups; bulb glow is refreshed
one bulb in eight per frame. Below about 30 frames a second (`slow`) the sky, mountains and far city are drawn
every other frame from `far_pic`, and half the needles are turned each frame. Not during the camera show.

### Aiming game and floppy room (18 December 2026, later)

[G] on the intro turns on the fireworks aiming game: a gun sight follows the mouse, a click or Space sends a rocket
from the Needle to that spot (`aim_fire`, rocket kind 2 in `fireworks_draw`: it goes off on arrival, not on a note).
Marks are the moon (shakes), Santa (tumbles) and the airliner (`plane_hit`: spins down). While it is on, a click never
leaves the intro; Enter still does. The owner moved Castlevania II - Town and both Daze Before Christmas tunes to disk 2
(`#DISK2` in gift/tunes.txt) to make room for the games; the floppy then had 63,488 bytes free.
Branch `lossless-pictures` (local, not for release) holds an exact neighbour-predicting picture packer: it frees 79 KB
but takes about 8 s to unpack the room at Pentium 200 speed.

### Saucer rescue (18 December 2026, night)

[R] on the intro: `src/titlerescue.h`. A rocket is sent at Santa (`santa_ph` brings his crossing on screen); whenever he is
shot down he and four elves parachute onto rooftops (`rescue_drop`, `roof_y`). The Needle's saucer lifts off (`ndl_gone`
leaves its rows out of the Needle), flown with the arrow keys through `key_state`, Space fires the way it last headed.
Ice rocks split, invaders drop snowballs, the town scrolls on near the right edge (`game_want` in titlecamera.h; the
closing camera show is held off while it runs). Hovering over somebody beams them up; five saved wins, three knocks loses.
The tree is hidden while it is on. All drawn in code from the title palette; no keyboard on phones, so not playable there.

### Screen saver for Windows 95/98 (18 December 2026, night)

`XMAS /S` runs the intro as a screen saver only (`title_saver_only`): tree and text hidden, the first key, click or
mouse move of more than 12 pixels ends the program. Before it starts, the importer reads the program's own folder, so
any .MOD there (and GIFT2.DAT) joins `music_shuffle()`'s round; RAM only as ever. MIDI files from the folder: not yet.
`tools/win95/xmasscr.c` is XMAS.SCR, a 3.5 KB doorway with no C library (KERNEL32 and USER32 only, subsystem 4.0) that
starts `XMAS.EXE /S` from `[XMAS2026] Dir=` in WIN.INI (default C:\XMAS2026) and waits. `tools/win95/build.sh` builds
it with zig; the built file is kept in Git so the main build needs no zig. `tools/package.py` puts XMAS.SCR and
INSTALL.BAT on the floppy. Never run on a real Windows 95: only its PE header and imports were checked.

### MIDI devices and MIDI files (19 December 2026)

Setup's "Tape music" (`music=` in XMAS.CFG) is now fm, synth, gm (SC-55 / General MIDI), mt32 or xg; the last three play on
the MPU-401 port (`mpu=`, default 330) and `fm_init()` falls back to the FM chip when nothing answers there. `MID_XG` in
midiplay.c is the General MIDI path plus XG System On, Hall 2 and Chorus 3; the SC-55 gets a GS reset and a longer reverb.
The program is linked with `-DMID_FULL_GM` (all General MIDI FM instruments, a superset of the project's own table).
`.MID` files from the folder (C -> I, or `XMAS /S`) go through `smf_flatten()` in src/midfile.c (formats 0 and 1, every byte
checked, one track out) and become RAM entries in `fmt_` (`music_midi_add`); `music_shuffle()` draws them with the modules
and the title calls `music_fm_service()` while a disk tune plays. Tracker modules still play through the Sound Blaster on
every setting. Checked in DOSBox-X only (FM and its emulated MPU-401): no real MT-32, SC-55 or XG synth has been heard.

### Phone speed (19 December 2026)

`docs/index.html` `bundle()`: on a phone (or with `?speed=N` on any device) the page fetches the one bundle, rewrites
`cycles=fixed 60000` in its dosbox.conf to 30000 (or N) and fixes that zip entry's checksum. For this, package.py stores
dosbox.conf uncompressed and the figure must stay five digits. The status line then says "Running at phone speed N".

### Way in, moon and ferry (19 December 2026, later)

Only Enter leaves the intro now (owner's instruction): a click or tap on the moon or Santa no longer does, and
`on_start()` is gone. Every 20 s a line shows for 7 s, by turns "PRESS ENTER TO COME IN" and "[O] ALL THE KEYS".
`docs/index.html` has a row of on-screen keys (`#pad`, shown once the program runs): ENTER, O, F, G, M, S, sent with
`ci.sendKeyEvent`; that is the phone's way in. In the aiming game each hit takes a bite from the moon (`moon_dmg`,
`draw_moon`), the fifth blows it up, and a new one grows after `MOON_AWAY` seconds. The stars now go on below the
horizon (`sky_turn`) and are clipped where the mountains are (`low` in `draw_sky`), so the panned-up view has stars
to its bottom edge. The ferry eases off the pier and leaves at a steady 0.6 px per px of scroll, not a square law.

### Rescue game, longer (19 December 2026, evening)

`titlerescue.h`: four levels (`NLEVEL`); when everyone is aboard a new lot parachutes in farther along (`rescue_drop`
again), with more rocks, more and faster invaders and quicker snowballs. Weapons as of 21 December are below
("Rescue guns"). Instructions show for
10 s, "ALL SAVED! LEVEL n" and the win line flash. `music_game()` in music.c queues Metroid - Kraid, Mario Kart -
Battle Mode and Metroid from the disk; `resc_tune` asks title.c for it and hands back to the title song afterwards.
The whole expansion cost about 512 bytes of floppy, so no tune had to move for it (Singing Mountain went to disk 2
for an hour and came back at the owner's word).

### 20 December 2026

The rescue game's saucer is drawn from the Needle's own top rows (`ndl`, `ndl_cut` in `draw_saucer`), not a separate
graphic (owner's instruction); since 21 December no gun is drawn on it at all. The owner removed Xmas - Goto80 and Christmas
Tune - unknown ("bad"): commented out in gift/tunes.txt, on no disk, so SLEIGH BELLS is off the rack without disk 2.
Deck: a click on a title on the card switches the deck on if it was off, winds there and plays; winding back to the
first title used to stop at the start of the tape instead of playing.

### Looping tunes stored once (20 December 2026)

Twelve of the SNES conversions held their loop twice. `gift/loops.txt` (FILE period start, in rows) lists them;
`tools/package.py` cuts each to the end of its first pass (`cut()` in `tools/xm/modloop.py`: byte 951 = 0x80 | order,
byte 19 = row) and `src/modplay.c` goes back there when it runs off the end, until `mod_limit()`: every tune plays as
long as before. The files in gift/ are untouched. Each start was moved on a pattern at a time until the cut tune
rendered like the whole one (a host build of modplay.c; loudness curve 0.97 alike or better), because notes still
ringing at the jump made an early seam louder. DKC - Northern Hemispheres, DKC3 - Jangle Bells and EarthBound -
Winters White have no clean repeat and are stored whole. Saved 16.7 KB. Since 24 December eight of disk 2's tunes
are cut too (17.3 KB); its other 30 have no clean repeat, or reuse patterns, which `cut()` cannot handle.

### Car race and boat race (20 December 2026, later)

`src/titlerace.h`: [D] is a car race along Alaskan Way, [B] a boat race on the bay (`race_on` 1 or 2, declared in title.c
before titletraffic.h so the ordinary cars and Christmas boats keep out of the way). Three heats against three rivals;
Right goes, Left slows, Up/Down change lane, and it cruises by itself. Presents boost, traffic / buoys / ice cost a second.
The camera follows the racer through `game_want`, so the town passes at its speed. `music_game(set)`: 0 the rescue's
tunes, 1 Mario Kart - Main Theme, Mario Circuit, Donut Plains, 2 Koopa Beach, Vanilla Lake, Ghost Valley. Cost 2.5 KB.

### Reindeer, the sleigh and Katmai (20 December 2026, evening)

`src/titlekatmai.h`. A burst near the team spooks it (`team.spook`: faster gallop and crossing); a burst on a reindeer
(`team_burst`) sends that one off by itself (`team.st` 1), then it hides at one of eight spots (`deer_at`: by the
Kingdome, peeping over the market, on a roof, on a far tower, fishing off the first pier, on the ferry's car deck, on the
masted Christmas boat, waving from the moon). The sleigh sags and wobbles with each one missing. A burst on the sleigh
itself still shoots Santa down for the rescue; during the rescue's opening shot any hit does. The cat never reacts.
With all six gone the rig falls and scatters (`team_scatter`): Santa and five pieces on roofs, his hat on the Needle's
point; "[K] PLAY AS KATMAI AND SAVE CHRISTMAS!" flashes (left alone 150 s, the team comes back by itself). [K]: Katmai the
cat flies with the arrows, picks things up by touching them, drops them at the flashing first pier; with all seven there
she pulls the sleigh and Space drops cookies of cheer, a 26 px burst; "REINDEER n/6". `music_game(4)` plays Mario Kart - Ghost Valley while she gathers, `music_game(3)` Christmas
tracker tunes. Cost 4.5 KB.

### Cookies, boats and gentler fireworks (20 December 2026, evening)

Katmai's cookies burst beside a hiding reindeer within 24 px (whatever roof is above him), otherwise on roofs or low in
the bay; a cookie on one of the three Christmas boats (`boat_bx/by/bw`, `boat_joy` in titletraffic.h) makes its lights
chase and twinkle for 3 s, with three sleigh-bell jingles and `SFX_TOOT` (a small horn, twice). `g_firework` is now a warm
pop (a falling sine, soft air, a low hush), not a bang; `SFX_CRACKLE` follows crackler bursts. `firework_burst` picks one
of six kinds (`spk[]`): double ring, ball, two-colour willow, twinkler (winks out), gold falling shower, crackler (white pops).

### Boat race, Excitebike style (20 December 2026, evening)

titlerace.h: the boat race opens on a chooser (`race.st` 0: four boats with their own top speed, grip and turbo heat;
Left/Right, then Space or Enter, `race_go`), has four lanes, Space for turbo with a heat gauge that stalls the engine at
full, and timber ramps (obstacle kind 3): in the air Up/Down tip the nose, a level landing (|tilt| < .55) boosts and a bad
one splashes. Heat one has only ramps and presents; buoys and moored boats come from heat two. `race_music()`: the chooser
plays Mario Kart - Choose Your Driver, then Koopa Beach, Vanilla Lake, Battle Mode by heat (`music_game` sets 5-8).

### Fireworks by hand on the drums; game tunes loop (20 December 2026, evening)

`src/modplay.c` marks samples named drum, kick or snare (`Smp.drum`) and calls `mod_drum_hook` when one is struck; in the
title song that is sample 3, "drum": from about 10 s in, a hit every 0.33 s. For 4 s after an [F], outside the closing
show, `note_drums(1)` makes the rockets wait at their apex for a drum instead of any note (notetime.c), so a held or
hammered F pops on the beat; with no drum in the last 1.5 s they go on any note as before. The show is unchanged.
`music_game()` loads with `game_round`, so a loop-marked tune goes round with no limit and no reload gap; Choose Your
Driver is now in gift/loops.txt (one pass of 1133 rows from row 19, past its silent lead-in).

### Letters and boats (20 December 2026, evening)

Dandy PC letter: F4 switches between a letter to Santa and a Christmas letter to anyone (`l_kind`; "Dear Family," and no
stamp or North Pole mail on the second). The printed page (`letter_page`) is portrait, 440x570, with ruled lines; the monitor
shows it at half size from `page_px`. The web page prints the most common colour (the paper) as white, portrait, with a
0.25 in margin. Boat race: CANDY CANE striped runabout, HOLLY (yellow) short deep hull with a round cabin, JINGLE long
low pointed racer with a gold flash and exhaust, SNOWFLAKE a tug with a high bow and a stack (`race_boat(..., st)`).

Boat race, later: no heat gauge; a TURBO tank (`race.fuel`) drains while Space is held and turbo cans (kind 4) refill it; empty,
turbo simply stops helping. Coins (kind 5, and coin arcs after ramps) add 2 to top speed each. Ramps are 24 px red and yellow;
`extra` 1 puts a fire ring 100 px on (+2 coins and a boost), 2 a coin arc. In the air speed decays 3%/s, Up/Down tip the nose,
Z or X rolls (`race.roll`, drawn by squashing with `bsq`); a level, upright landing boosts per roll, mid-roll is a splash. The
ferry is not drawn during the boat race (`ferry_at` -999) except the last heat's finale: ramps in all four lanes at
`FERRY_AT - 40`, the ferry beyond, an orca and five fish leaping (`leap`). Fish also leap beside some jumps; landing throws spray.

### Rescue guns (21 December 2026)

Owner: W A S D fly the saucer like the arrows, no visible gun, guns that cross the whole screen, mouse aiming "missile
command style". In `titlerescue.h`: `resc_beam()` is a hitscan beam (white core, gold glow, `z[]`, 0.14 s) from the
saucer's rim; Space sends it to the screen edge the way last flown (`fx`,`fy`, diagonals too), a left click or tap
exactly to `mouse/2` (held: repeats). Everything within its radius along the line is hit (`foe_hit`), so the sight's
dot can never miss. Muzzle and hit flashes (`fl[]`), sparks (`sp[]`) and a kick that shifts the picture drawn so far
(`kick`, before text and sight). Mortar: Z/Ctrl lob up as before; a right click sends a shell straight to the spot with
a Missile Command trail (`b[].m` 2) and it bursts there: 36x30 reach, two firework bursts, big flash, 3 px kick.
While the rescue runs, title.c ignores W A S D (no aurora, saver or car race); `resc_sight` shows the gun sight.
No bitmaps or samples; FM/synth SFX only.
Checked with a test build: compile title.c with `-DRESC_TEST` (`resc_test()`): it starts the rescue, flies with the
W A S D scan codes, clicks on a real invader, fires Space and a right-click mortar, and writes RESC.LOG and R*.BMP.

### README is the manual (21 December 2026)

`README.md` is an operator's manual: requirements, starting, every key and feature, short and technical. `tools/readme_page.py`
(run by `tools/package.py` on every build) copies it into `docs/index.html` between `<!-- manual -->` and `<!-- /manual -->`, so
the web page shows it at the foot. Edit the README, not the page. The HTML5 port at xmas2026-web should show the same manual.

### The cat's walk and gallop, drawn by the program (21 December 2026)

At the owner's request ("push our cat in engine drawn graphics") her side-on walk and gallop are no longer painted
frames: `src/catgait.c` draws 16 of each from the one painted step `cw_0` (the other seven `cw_` frames left the
floppy, about 16 KB). A jointed skeleton puts the paws down and keeps them still while down; one cycle carries her
`CG_WALK_PX` (71.9 px) walking or `CG_RUN_PX` (274.1 px) galloping, and props.c picks the frame from `walk_dist` by those.
The trunk is her painting carried by the pelvis, spine, thigh and upper arm; legs are strips round the bones with fur
read from the painted legs. She gallops whenever she dashes after a snack (`snack_run`, CS_ZOOM). The frames are made
in the room a slice a pass (`catgait_step`, seven steps a frame, walk first in an order that gives a usable stride
after 0.7 s); until a frame is made the nearest made one is used.

Since 22 December (owner: "integrate the newer cat animations and drawing into all of her animations") everything
she does awake is drawn too. Standing, getting up and lying down are held poses on the same skeleton (`Spec`,
`STILLS[]` in catgait.c; `poses.py`): getting up, her painted curl melts by ordered dither into a sphinx, she
stretches with her rump up, then stands (`catgait_rise`, `CG_RISE_N` steps of `CG_POSE_T`); lying down runs back to
the curl. Head-on and tail-on she is `cf_0` / `cb_0` cut into body, legs and tail (`views.py`, `view_frame`), moved by
the gait clock, `CG_VIEW_PX` a cycle; a lifted hind paw going away shows drawn pads. Only cw_0, cf_0 and cb_0 are
packed; the sleeping curl (`cat_0`-`cat_3`) stays painted. The Codex tabby on `origin/codex/christmas-cat-replacement`
was tried and taken out on 15 December at the owner's word; do not bring it back for this.

Later on 22 December (owner): Santa Mario is one photo. His garland slot (card1) starts as a bare tack (`W_EMPTY`,
`mario_slot` in props.c; a shade-lighter patch of the room's own wall pixels, which also hides the corner of him that
the poinsettia card's cut-out carries) until the cat brings him on her first snack run and he is sent up; then he is an
ordinary card there. `wall_full()` counts the slots that can come down. Whatever she carries is held in her jaws:
`catgait_mouthf()` gives each drawn frame's mouth and head tilt (the painted muzzle corner, 151,26, carried like every
other pixel) and `held_in_jaws()` draws it first so her muzzle closes over its top; head-on it hangs under her chin; she
keeps it while lying down. Every exit off screen (`CS_EXIT`) is the drawn gallop at 170 px/s. The reference and the Python preview
it was copied from are in `assets/source/cat_code/gait/` (gait.py, dress.py, check.py: paw slip 0 px).

### Title greeting and key ticker (21 December 2026, night)

Owner: less "Press Enter", Merry Christmas sooner, scroll every key. MERRY CHRISTMAS 2026 now rises at bar 2 (about 2.3 s,
`title_in`) and stays 30 s; the big rippling PRESS ENTER plane is gone (`build_press`, `pe[]` removed). The alternating
hint line is replaced by one ticker along the foot (`tick[]` in title.c, 55 px/s) listing every key, Enter last among them.
This reverses the 17 Dec "scrolling key line is gone" note at the owner's word.

### Sleigh, presents, scrolling, turbo (21 December 2026, night)

Owner: a hit on Santa no longer brings him down outside the rescue's opening shot; it frees the two nearest reindeer
(`team_force` in titlekatmai.h; hit boxes 30x18 on Santa, 20 px on a reindeer). With all six gone the sleigh flies into Mt Rainier (`team.crash` 1, `team.dest`: a forward glide,
no spin, shrinking (`crash_sc`) into Rainier's flank when the mountain lies ahead, else (and one time in three) down onto
Alaskan Way, skidding with sparks; a burst, then `team.done`) and the pieces scatter in the city as before. The sag with
reindeer missing is slow and heavy, applied before the hit tests; Santa (vox groups 8, 9) leans to the reins and shakes
them. `src/titlegifts.h`: presents fall off the sleigh every 16-36 s; click one (`gift_click`) for a burst, two rockets
and a counter; else a seagull may take it, or it sinks in the bay. `game_want` may be negative now (`NO_GAME` is the
sentinel): in the rescue and Katmai, flying at either edge scrolls that way, never left of the start. Boat turbo never
runs out; the TURBO rating is its strength. [K] does it all at once (`team.kick`): every reindeer bolts, the crash, then the
game starts. Test build: `-DGIFT_TEST` (add `-DK_TEST` for the K path) shoots Santa, catches a present, writes G*.BMP.

Later the same night (owner): a rocket on Santa never brings him down, only spooks the team; scaring off the last reindeer
is the only way to the crash (plus [K]). The tree hides while the aiming game [G] is on. `src/titleicons.h`: a 6x2 icon grid
bottom right (XMAS text, tree, aurora, fireworks, cassette = next song, screen saver; aim, saucer, car, boat, Katmai, key
list), red cross when off, gold frame on the running game, click = the key (`title_key()`, which the keyboard uses too).
Crash, final form (owner): always into Mt Rainier's side (`team.dest` 1; `team.mir` turns the rig round when the nearest
Rainier lies behind him), shrinking away (`crash_sc`); the empty sleigh and its crater stay there (`team.wrx`, drawn while
`team.crash == 2` until Katmai has the pieces at the pier). Santa jumps at impact and parachutes onto the masted Christmas
boat (`kat.it[5]`: wx -2, st 3 while falling; `item_at()`), where Katmai fetches him. Each reindeer has its own place
(`place[]` in `team_burst`): Kingdome, market, far tower, fishing off the pier (rod, bobber, a fish every 6.5 s), water-skiing
behind the cabin boat (`draw_skier`, spot 8), the lead on the moon (a roof while the moon is away). The icon grid shows only
for 4 s after the mouse moves (and the first seconds), so the bay is clear.

### Window visitors and the secret bonus tape (21 December 2026, night)

Owner: an in-engine bird and squirrel come in at the open window, take a photo and leave another, do
their own things, leave a tape, the cat chases them; the tape's music is not decided yet. Later the same night:
draw them in the cat's style, and the squirrel eats a few cat snacks.
`src/visitors.h` (included by props.c) runs them: while the window is open (both come once, alternately,
then two openings in three, at least 30 s apart; the window is held open while one is inside) Ruby the
cardinal flies to a wall picture, Hazel the red squirrel climbs the chimney breast to one; each hangs
her own polaroid there (only on a slot that is `W_WALL`) and carries the old picture off (it joins the cat's
spare-picture queue, `NIMG` 12). Ruby then pecks the red bauble (its own swing); Hazel goes to the cat's
present, opens it if need be (`present_open`) and eats a few of the Kitty Krunch (`kib_n`, a little heap). The
cassette drops on the carpet; the cat (`CS_CHASERISE`, `CS_CHASE`, `CS_STARE`, `CS_CHASEHOME`) gallops
after her on the same strip of carpet she always walks (x 250-700, y 530-585; on Hazel's lap round the
rug she keeps to the track a third of a turn behind) and stares at the window when she gets away.
Style: like the cat, a painting posed by a skeleton. `assets/source/room/critters/` holds each animal painted
in parts (`paint_hazel.py` paints the squirrel; the cardinal's sheet is kept as painted; packed as `cr_sq`, `cr_bird` by build_assets.py, about 2 KB);
`src/critters.c` poses the parts on bones at start-up (two-bone legs by IK, paws planted, tail curve) into
the bound (`CR_SQ_RUN_PX` a cycle), climb, wingbeat, hop and held poses, plus both polaroids and the cassette.
`visitors.h` picks gait frames by the distance she has gone (`vis.dist`), so planted feet stay put. Codex
painted and rigged them; `tools/critters_preview.py` previews on a room screenshot. The first pixel-art
version is archived as `assets/source/archive/critters_pixel_v1.c`.
On 23 December the owner said the squirrel looked bad (a small muddy brown shape). She was repainted as a bright red
squirrel a quarter larger: flat tones of the room's warm colours lit as round volumes, a dark rim, cream belly and cheek,
a big eye with a pale ring, tufted ears, a plume tail with a pale ragged fringe (`paint_hazel.py`, sheet 128x72; frames
136x104; `CR_SQ_RUN_PX` 60, `CR_SQ_CLIMB_PX` 32). Her sitting poses rest on the haunches. The taupe one is in
`assets/source/archive/critters_firelight_v2/`. Do not go back to fine fur strokes or a grey coat: neither survives the palette.
On 25 December Ruby was repainted to match (`paint_ruby.py`, sheet 120x72, `CR_BIRD_HOP_PX` 24, a quarter larger, a face of
her own when she looks round), and Hazel's tones were taken from the palette the program really shows: `firelight_palette.bin`
is an old one, and through it her red coat came out tan-gold in DOS. Every build makes the palette afresh, so the painters use
plain RGB tones and build_assets.py puts these two sheets at the nearest entries without dither. For the preview give a
screenshot of the current build: `python tools/critters_preview.py --room shot.BMP`. `SFX_CHIRP`, `SFX_CHITTER` are synthesized.
Clicking the cassette sets `music_secret`: tape 3 (was the empty CHRISTMAS 80s) becomes SECRET BONUS on the
rack and shelf, black and gold, for the session only (not in XMAS.CFG). Its tunes are the `#SECRET` lines in
gift/tunes.txt (the owner's list): each names a disk-one module already on the floppy, so it costs only a
table line; the placeholder is the 4-Mat Jingle Bells. `-DVIS_FIRST=1` makes the squirrel come first, for tests.

### Rescue without a shot, sleigh rebuilt, saucer depth (21 December 2026, night)

Owner: never shoot the sleigh down for [R]; scaring off the last reindeer is the only crash; rescuing the elves rebuilds the
sleigh; the saucer flies behind and in front of the towers. `titlerescue.h`: R with the team flying waits for Santa's crossing
(`resc.need`) and five elves jump from it (`rescue_drop` at `santa_at`, Santa stays aboard); with `team.crash == 2` it is
`resc.sleigh` mode: elves and one sleigh piece a lot (`s[].pc`, `draw_item` kinds 0-3) come down from the sky. Aboard (st 4)
they must be flown to the first pier (`resc_dock`, Katmai's spot) out in front, where they get off (st 5, `crew`, `built`
bits) and the pier shows the sleigh as built so far (`draw_rig`); after level 4 it rises with Santa, the reindeer fly in, and
`team_mend()` clears the crash (deer st 3, coming home). title.c answers `team_down/keep/mend` because titlekatmai.h comes
later. `resc.layer` (E or Tab): 0 behind, drawn by `rescue_back()` before `draw_front`, as low as CITY_Y-6; 1 in front, drawn
by `rescue_fore()` after the waterfront, down to TH-8; no roof collision either way. The beams, flashes, sparks and the kick
are drawn in `rescue_fore`. `resc_auto` / `resc_autopilot()` flies it by computer (test, screen saver). While the rescue
rebuilds, Katmai's scattered pieces and hat are not drawn. `-DRESC_TEST` now runs both rescues on the autopilot (R*.BMP, RESC.LOG).

### Car race shortcut over the viaduct (21 December 2026, night)

Owner: a tunnel entered left to right brings the car out on the Alaskan Way Viaduct, which stretches farther across the
skyline, with Mario Kart bonus music. `titletraffic.h`: `VIA0` 120, `VIA_N` 24 spans of 18 px in every LOOPW (was 7 from
210). `titlerace.h`: a race position is a fixed column of the waterfront (`race_world()`: pos + 110 + off0 - camera.lost),
so in every third stretch (`via_here(k)`, k % 3 == 1) `race_tunnels()` draws a mouth on the inner lane VIA_T (54) px before
the viaduct, a covered ramp up, a portal on the deck and a ramp down at its far end. `race.via`: 1 in the tunnel (car not
drawn), 2 on the deck (y CITY_Y-16, top speed x1.5, no traffic, no lane changes), 3 down the ramp. `race_music()` gives set 6
(Koopa Beach, not otherwise in the car race) for via 1-2; entering and leaving set `resc_tune = 1`. `race_auto` /
`race_pilot()` drive either race by computer. `-DRACE_TEST` drives two heats and writes V*.BMP and RACE.LOG.

### The screen saver plays the games (21 December 2026, night)

Owner: in screen-saver mode the races, Katmai saving Christmas, the fireworks and the saucer take turns playing themselves.
`src/titlepilot.h`: `saver_play()` (called every frame) alternates a 14 s quiet look with the next game (`sv_game` 1-5: car
race 80 s, aiming fireworks 40 s, Katmai 220 s, boat race 90 s, rescue 120 s; a game that ends sooner ends its turn). It
starts each by its key (`race_key`, `aim_on`, `kat.key`, `resc_key`, retried while the camera is busy) with the pilot flag
on (`race_auto`, `resc_auto`, `kat_auto`); `aim_pilot()` fires at the team (leading it), the plane or the moon, and
`kat_autopilot()` flies Katmai to what lies about, to the pier and over each reindeer with a cookie. `sv_stop()` ends the
game when the turn or the saver ends. `if (saver) resc_tune = 0` keeps the saver's own music round. A Katmai turn that times
out leaves the sleigh down; the rescue turn then builds it again. `-DSAVER_TEST` runs the saver for 640 s (S*.BMP, SAVER.LOG).

### One game at a time (21 December 2026, late)

Owner: no game mode may glitch another. `title_key()`: G R D B are refused while another game runs or while K's crash is
under way (`team.kick`); K during a crash already falling sets `team.kick = 2`, so Katmai starts once it is down. A game key
in the screen saver calls `sv_stop()` at once and the key then works. R quit before the saucer is up ends at once (no
saucer flying home, no elves left); a quit sets `resc.won = -1` (no words). The rescue ignores clicks on the icon grid
(`ic_hover`). If the team is scared off while R waits, it becomes the wreck's rescue. The text line order is rescue, race,
aiming, then Katmai's call (shown whenever the sleigh is down). The gun sight is hidden in the saver. `-DMIX_TEST`
presses the keys through `title_key()` across all of this, the closing camera show included, and writes MIX.LOG checks.

### Katmai easier to see; notebook pages beside the PC (22 December 2026)

Owner: "cat seems to disappear when you press k". She was there, but nine dark pixels at the top left among the stars.
`draw_katmai` now draws her at twice the size (`kq()`, 2x2 blocks), in lighter greys, with a gold sparkle behind; she starts
top centre (TW/2, 46) with "KATMAI" flashing by her for 5 s, and the big MERRY CHRISTMAS text is not drawn while her game runs.
`docs/index.html`: the notebook pages sit beside the PC whenever the gap holds them at 5/8 size or more (`--ns`, `data-sided`
on `#pc`; not a class, the TURBO button rewrites `className`), about 1270 px of window; narrower, they go under the keys.

### Keyboard template and closed manual on the web page (22 December 2026)

Owner: controls as a keyboard overlay "like old lotus 123", less clutter round the monitor, the manual near the monitor "but not
always show". `docs/index.html`: the notebook sheets are gone (this replaces the note above about them). A cream template card
(`.tpl`) lies over the drawn keyboard with each command above its key; three cards picked by the bands along its top (opening
scene and games, living room, Dandy PC); Enter in the opening scene turns it to LIVING ROOM. The manual (`#manual`, still the
README between the manual marks) is closed by default: a red spiral book beside the monitor (`#mbook`) from 1240 px, a slim bar
under the PC when narrower; a click slides the page in, the book, the cross or Esc closes it, `#manual` in the address opens it.
On phones the desk stays hidden; the key row and game pad carry the controls.

### Disk 2 is the boot disk (22 December 2026)

Owner: "lets make disk 2 the boot disk. Use freedos". `tools/freedos/` holds the unchanged FreeDOS 1.3 files (386 kernel as
KERNEL.SYS, FreeCOM, HimemX, CuteMouse, the FAT12 boot sector BOOT.BIN; provenance in its README.txt, licences in FREEDOS.TXT,
which goes on the disk). `fat12_image(..., bootsec=)` in package.py gives disk 2 the standard two FATs and 224 root entries the
boot sector expects and puts the system files first, then GIFT2.DAT and the content as before; the importer ignores the rest.
AUTOEXEC.BAT sets BLASTER, loads CTMOUSE (no /Q: this version refuses it) and ends in XMASGO.COM (`xmasgo.s`, built by
`tools/freedos/build.sh`, kept in Git): it stays in memory, asks for disk 1, runs A:\XMAS.EXE (B: at once on a two-drive
machine, found with INT 21h 440Eh), hands its command tail on, and asks again when the program ends; Esc goes to DOS.
Checked in DOSBox-X with disk 2 in A: and disk 1 in B: only; the one-drive swap and real hardware are untried.

### Reindeer easier to scare and to save; the call for Katmai (23 December 2026)

Owner: "multiple reindeer cant be saved from katmai mode. It should be much easier to scare the reindeer away and it should
prompt for entering katmai rescue mode". `team_burst()`: a burst within 46 px of a reindeer, anywhere in the team's box
(sleigh - 150 to sleigh + 30, 46 px above or below), or on the sleigh (`team_force` 1), sends the nearest one off; one
reindeer a burst (`team.hit_t`); K's kick is `team_force` 2. Spooked, they speed up only by half. In Katmai's hunt
(`kat.st` 2) a gold arrow bobs over each hiding one, "LOOK: DOME MARKET ..." names the places left, flying up to one
(`deer_cheer`) wins it as a cookie does, and the cookie's reach is 40x34. The far-tower one peeps over a nearer roof when a
front building hides his tower. `katmai_ask()`: with the sleigh down a framed panel asks for K (15 s, then one line at the
top); a click on it is K (`ask_box`, tested in `skipped()`), and it shows over the aiming game's line too.
`-DGIFT_TEST -DK_TEST -DKAT_PLAY -DASK_TEST` scatters the team with near misses, takes the prompt and plays the hunt (GIFT.LOG).

### Reindeer that could not be found, and a pass over all the games (23 December 2026)

Owner: "the reindeer cant be collected because some cant be found". Causes: the Kingdome and market ones were looked for in
the first six rounds of the town only (`lm_sx`, gone: nothing after 2 1/2 minutes); the moon one after the moon had set
(`moon_up`, else `deer_to_roof`); and K left half way and pressed again counted from 0 with some already home, so 6/6 never
came, and a carried piece was lost (`kat_drop`, `it[].ord`; won is now counted from `team.st`). Use `resc_sx`/`resc_wx` for
anything on the waterfront: they know the empty lot and any number of rounds. Anything wanted but out of the picture gets a gold
arrow at that edge (`edge_dir`, `edge_sign`, `deer_dir`; pieces, Santa, hat, pier, reindeer, and elves in the rescue). One unseen
40 s in the hunt moves to a roof in view. Katmai's lines are at the top: at the foot they hid the skier and Santa's boat.
Games and the camera: a show only planned no longer blocks a game (`camera_free` calls it off); `camera_hold` keeps shows away
from aiming, a crash and Katmai; a game key during the show or the opening pan waits in `wait_key` with "GET READY!  NEXT: ..."
(the same key again cancels). W A S D fly Katmai and steer the races (D still quits the car race; X no longer turns the
fireworks off in the boat race); in the screen saver they keep their own meanings. G turns fireworks on, an aimed rocket never waits
for room, race and rescue fireworks scare no reindeer. With no sound card the title module is not used (`title_module`): its
clock never moves, so the show never came. `-DHUNT_TEST`: six awkward starts, HUNT.LOG must say SAVED six times. `-silent`
DOSBox-X has no sound card.

### Slow computers in the browser (24 December 2026)

Owner: the page "ran extremely poorly" on a ThinkPad P52; "dosbox in browser should be very capable of running on very slow
machines". Measured: js-dos's DOSBox-X tops out near 105,000 cycles/ms on a Ryzen 9800X3D whatever the conf says (frameskip,
core, cputype, mixer rate: all within noise), so a laptop cannot hold the bundle's 60000, and then everything runs in slow
motion with the sound in pieces. Two halves to the fix:
- `docs/index.html` `fit()`: every 2 s it reads `ci.asyncifyStats()`; under 93% of the 93.75 sound messages a second for two
  readings brings `limit` down to what was delivered less 15% (floor 8000); over half the time asleep for 12 s takes it up
  20%, not past a figure that failed twice. Kept a week in localStorage `xmas-fit`. `cyclesSet()` is the one place that
  sends "cycles:N" (TURBO goes through it). `?fit=0` turns it off; `window.xmasFit` shows its last reading. A watchdog
  shows the restart panel if 15 s after `ci-ready` there has been no sound message and under two frames (js-dos sometimes
  starts and sits there: seen twice in about fifteen starts, once before any of this).
- The living room cost far more than the opening scene: at 30000 cycles it made 8.8 frames a second. `XMAS /script F /perf`
  (PERF.CSV now ends in eight more columns, `perf_upd[]`: room, deck, rack, games, pc, tv, the cat's frames, the mixer) showed
  why. The cat's drawn frames took 36%: `props_update` now rests three times a slice's length after each slice while she
  sleeps. The empty Mario slot (`W_EMPTY`) was redrawn pixel by pixel for every dirty rectangle: it now checks the clip.
  `fire_step` reads its odds from a table (`fire_tab`) at a random offset per row. `frame()` waits for the retrace only
  while the room keeps 25 frames a second. `audio_mix` skips the tone filter with both knobs at the middle, clips in whole
  numbers (`irn`, within 2 of 32000 of the old curve) and writes silence when nothing plays.
  Room, frames a second in the browser, before -> after: 60000 40 -> 58, 30000 14 -> 45, 20000 10 -> 33, 15000 8 -> 14,
  10000 4 -> 10. The opening scene has no single hog (15 a second at 15000, spread over its passes) and was left alone.
Instructions are what cost in DOSBox, one cycle each, so count instructions, not Pentium timings. Not heard by anyone.

### Glitch pass, faster start, a scene that answers (24 December 2026, later)

Owner: "find glitches and easy improvements", both web versions level, then "fun and efficient without sacrificing current art".
- `src/titletouch.h`: outside the games a click or tap in the opening scene is answered: a wave of white glints through the tree's
  bulbs, its star sets their colours running, the moon smiles and winks, Santa laughs and drops a present, the plane rolls, the
  Needle fires a rocket, ferry and boats toot, camera flashes over the Kingdome, a fish leaps, a shooting star. Enter alone still
  leaves the scene. `-DTOUCH_TEST` clicks each in turn (T*.BMP, TOUCH.LOG).
- Start: at 60000 cycles 8.5 s became 4.1 s. The visitors' frames (`critters_step`) and sound effects (`audio_prepare`) are made
  a slice at a time while the program runs, or at once if wanted sooner. In the browser 27 s became 12: no emulated drive speed, no
  welcome box, and the bundle's XMAS.EXE is not UPX-packed (`build/XMASWEB.EXE`); the floppy's still is. Do not set `fastbioslogo`.
- `ta_mix` in titleasm.S is the tracker mixer's inner loop, the same numbers as the C loop beside it (`-DMIX_IN_C`; the HTML5 port
  uses that); audio.c is compiled -O2. The opening scene with the tracker song at 15000 cycles: 6.4 frames a second became 8.2.
- js-dos now and then dies or stands still while the program loads. The cause is not known: it happened with core=auto and normal,
  with and without a "cycles:N" message, and mostly after six or more starts in one tab. The page now watches all the time (18 s
  without any message from the worker, 40 s until the 800-wide picture: a slow computer shows nothing while it loads, so disk reads count;
  restart panel, taken away again if the emulator revives). `cyclesSet()` puts the first figure in the
  bundle's dosbox.conf and sends a later one only after ten seconds and with the disk quiet; `fit()` ignores time spent on the disk.
  In the first 45 s after `ci-ready` the page starts a new emulator by itself instead (`again()`, twice at most, the same tap's
  sound kept); seen to work on a real crash. Reading files out of the emulator early is not the cause (tried 10 starts each way).
  The crash ("unreachable") always has one stack: DOS CON write, called by the shell as it starts, resumed after a sync sleep. So
  `diskWatch` holds back the sleeps until XMAS.DAT is opened: 0 deaths in about 36 starts, against 7 in about 77 without. Forcing a sleep
  at every chance did not bring the crash on, so the cause is likely, not proven. After some 14 starts in one tab every start stands
  still (26 if workers, sound and WebGL are closed each time): test in fresh tabs.
  The browser timings here were taken on a machine other programs kept at 100%: do not trust them to the second.
- Races: heats two and three used to be empty (the course is now measured from where the heat starts: `race.off0`).
- `key_hit[]` (platform.c, `KEYD`) catches a key tapped between two frames. A game left by its own key frees W A S D at once.
- Ruby and Hazel drop the tape on the open rug: it used to fall behind the unpacked Dandy PC.
- `docs/index.html`: settings (graphics, printer, last tune) are kept between visits; typing box and more buttons on phones; full
  screen button; screenshots saved from the menu are downloaded; keys in the open manual stay there.

### Final touches (24 December 2026, night)

- `src/titleday.h`: the opening scene asks DOS for the date (INT 21h 2Ah, not libc). The ticker opens in gold with the days to go,
  Christmas Eve, Christmas Day or New Year; presents fall twice as often on the 24th and 25th; midnight between them is 12 s of
  rockets that scare no reindeer (`day_party`). `-DDATE_TEST=20` plays that midnight 20 s in.
- `tools/make_icon.py` draws `docs/xmas.ico` (browser tab, desktop shortcuts) and `docs/icon-180.png`; `docs/preview.png` is the
  picture shown when the link is shared. The disk menu is one row higher so its last lines no longer touch (`MENU_TOP` in pc.c).
- Page: a click that comes with no movement before it now lands where it was made; in full screen a tap of Esc goes to the program
  (keyboard lock), holding it leaves. Full screen itself could not be opened in a test browser, only its layout checked.
- `tools/dosbox-xmas.conf` is what the desktop shortcuts run, on `dist/`. `output=surface` on purpose: with opengl or direct3d the
  window stayed blank in screen captures on the owner's PC.

- `src/titlesnow.h`: [N] snow, by itself on Christmas Day (so from the midnight above); 160 flakes at three depths, white caps on the
  front roofs. `src/titlebest.h`: best scores of the five games, `best=car,boat,rescue,katmai,aim` in XMAS.CFG (tenths of a second,
  hits last), never from a computer-played or quit game; `-DBEST_TEST`. Rushed in at the owner's word: the boat race and rescue
  records, snow during games and the show, and damaged `best=` lines have not been tried. Tag `final-2026-12-24` is the version before.
- Page: game controllers (Gamepad API, end of `gamePad()`), tried with a pretend one only; `KEEP` now keeps `best=` too.
- Page: js-dos's DOS wakes up on 24 July 1998, so `bundle()` writes `date MM/DD/YYYY` (slashes only: it refuses dashes) and `time` into
  the bundle's autoexec before XMAS.EXE. Without them the web version never knew it was Christmas.
- `Agent` worktrees are cut from the old `main`: `git merge --ff-only xmas-program` in them first.

### XMAS TALK: a second story (24 December 2026, night)

Side B's fourth track is now The Gift of the Magi (`=B4=` in assets/source/talk/xmastalk.txt), retold in the computer's own
words after O. Henry (1905, public domain). The winter safety lines that were there are the end of "Winter evenings" (`=B1=`),
word for word: the tape has exactly ten tracks. The title is in `talk[]` in music.c. A track may have 64 spoken pieces (`MAXSENT`)
after the parser's cuts at commas and full stops, and this one has 61, so adding to it means raising that. Write "O Henry" and
the like without the stop: the parser ends a sentence at every full stop followed by a space.

### The cat eats, and can be brushed (24 December 2026, night)

The two open cat items of SPEC.md, rushed at the owner's word. Both are in `src/props.c`, with no new pictures or sounds.
- Eating: `snack_feed()` now starts `CS_EAT` (`eat_step`, `eat_frame`, `eat_draw`): curl, sphinx, the bag tips over in front of
  her, two rounds of four bites and a chew (`EAT_T` 3.2 s, `SFX_CHOMP` at each bite), then `CS_SNACKRISE` from the sphinx on (the
  two feeds that bring a photo) or `CS_LIEDOWN` from the sphinx on. Four held poses more in `STILLS[]` (`catgait_eat(0..3)`).
  `CS_EAT` stands before `CS_CHASERISE` in the enum on purpose: everything from `CS_CHASE` up is drawn walking.
- Brushing: `brush_*` just above the include of visitors.h. The brush lies at `BR_HX, BR_HY` (288, 477), clear of every hotspot and
  of where the candy cane lands. Held, the hand is on its handle and the bristles are `BR_GX, BR_GY` from the pointer; `brushing()`
  counts either over her own pixels, so a tapping finger can brush too (each tap is a stroke). It is put
  back by a click off her, the right button, any close-up opening, or the cat getting up. Idle it is one test a frame.
- Hearts: their area is redrawn for 3.2 s, not 2.6; the last two used to stay on the bricks until something else redrew them.

### Cookies and milk (25 December 2026)

`src/cookies.h` (included by props.c), art written into it by `tools/paint_cookies.py` from an 8-bit room screenshot: a full plate that
can be nibbled up to 24 December; crumbs, an empty glass and Santa's note from the 25th to 1 January, also if midnight comes while the
room is up. `today_mmdd()` (titleday.h) is DOS's date; `-DDATE_TEST=16` plays midnight 16 s in. Nothing is saved. The same day: the small
Dandy PC is not drawn while the big one talks (`crt_big_up()`), and with the brush in hand every room click goes to the brush first.

### KATMAI on disk 2 (25 December 2026)

Owner: "improve this game, can we include it on our disk 2?" Disk 2 carries *KATMAI: NINE LIVES TO MIDNIGHT*, a game of its own:
`KATMAI.NES` (an NES cartridge, MMC3, built from `games/katmai` in the owner's wings-editor repository at commit c135104; its
project is written by `games/katmai/tools/make.py` there) and `KATMAI.EXE`, a small NES for DOS in `tools/katmai/` (main.c, nes.c,
tiles.S; README.txt there has the speed table and what was compared). Both built files and KATMAI.TXT are kept in Git and put on
the disk by `tools/package.py` (`game`); they are not in the web bundle and not on disk 1. `XMASGO.COM` runs `A:\KATMAI.EXE` on K.
The emulator does exactly what agnes (wings-editor's emulator) does: `tools/katmai/test/compare.c` found memory and every picture
the same over the 15,000 frames of the game's recorded playthrough, and `KATMAI /RPLAY.TXT /B15000` in DOSBox-X ends with the same
checksums (memory 57FAAE38, picture C18DF6BF). 60 frames a second at 60000 and 30000 cycles, not at 15000. Its sound is its own
synthesis, not agnes's, and nobody has heard it. The boot disk image was booted in DOSBox-X and K started the game; a real PC, a
real monitor on the 256x240 timing (`/13` is the fallback) and a real sound card are untried. A new ROM: `python tools/katmai/export.py` (builds it from
the wings-editor folder, compares, copies, writes `SOURCE.txt`, packs the disks; commits nothing). The owner develops the game in
wings-editor (working copy `Documents\wings-editor-katmai`); disk 2 gets a new version only when that export is run.
Never test keys with `keybd_event` or SendKeys: on 25 December a test typed into whatever window was in front. Use DOSBox-X's AUTOTYPE.

### Black starts in the browser, and the last checks (26 December 2026)

The start that stays black with only a cursor was not a crash: js-dos had PAUSED the emulator. It notes `document.hidden` when its script
loads and listens for changes only once `Dos()` is called, so a page opened in a background tab, then brought to the front and started, was
paused for good. `lookAgain()` in docs/index.html sends it a "visibilitychange" after `Dos()` and at `ci-ready`. The watchdog never noticed,
because the page's own read of XMAS.CFG every 10 s counted as life; only disk use over 4 KB does now. To see it: make `document.hidden` true
while js-dos.js loads. In the worker `Module.paused` tells a paused emulator from a dead one. A hidden browser pane pauses it too, rightly.
The "unreachable" crash above is a different thing and was not seen in some 20 starts this day; its save area (`Asyncify.StackSize`, 4096) is
not the cause: 572 bytes at most are used.
Checked in DOS with snow on: all five games, the closing show, `-DMIX_TEST` 28 ok, `-DHUNT_TEST` and `-DTOUCH_TEST`; the boat race and
rescue records; damaged `best=` lines (dropped whole; XMAS.CFG stays under 512 bytes); disk 2 imports its 38 tunes and plays them. The boat
race's "TRICK!" no longer lies under "NEW BEST", nor the midnight greeting over the race's instructions.

### KATMAI for two, and what an export touches (26 December 2026)

Owner: "make sure we build the co op version and replace the 1P version". The game on disk 2 is now for one or two players
(wings-editor commit 805dd17: `rules.two_players`; a grey cat joins on the second controller's START, not on the map).
`KATMAI.EXE` (`pad_now()` in tools/katmai/main.c) gives the second player W A S D, G (jump), F (swipe, run), T (START), R (SELECT);
either Alt and either Ctrl still count for player 1. The same commit redrew the rooftops (the owner: "looks like a sewer") and
fixed a door that shut for good when a life was lost after its key was used. Checked: a two-player recording gives the same
checksums in KATMAI.EXE under DOSBox-X as in the host comparison; T typed by AUTOTYPE brings the second row of hearts up; the
whole 18,243-frame playthrough again (memory D1C30B62, picture F2885312); the image boots and K starts the game. Two people
have not played it, and a real keyboard may not report that many keys at once.
`tools/katmai/export.py` now leaves disk 1, the web bundle and the page's cache stamp alone (it puts them back after
package.py, which packs them from `dist/` however old that is) and commits only `docs/DANDYADD.IMG`, with the manual on the page
refreshed from README.md.

### The desk's keyboard is a Model M (29 December 2026)

Owner: "it should appear to be a standard PC keyboard, similar to an IBM Model M". `keyboard()` in `docs/index.html` draws all 101 keys
with their legends, packed as on the real board (no Windows keys, stepped Caps Lock, grey F5-F8 and modifiers, a DANDY badge, lamps that show
the player's own locks). This replaces the 22 December template card that lay over the keys and pushed the rows apart: the commands (`TPL`)
now stand on a cue card behind the keyboard, same three cards and bands, and a key the card names has a coloured strip on its front.
