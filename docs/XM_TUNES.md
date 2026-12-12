# Tape music: FM tunes (MIDI on the sound card) and the XM module

**Direction (decided 11 Dec 2026): straight MIDI played by the sound card's FM chip.** The tapes
play Standard MIDI Files on the OPL2/OPL3 chip; the built-in synth song book is the fallback when
the card has no FM chip. The first part of this document is that pipeline as it stands. The rest
(from "XM module" on) is the earlier sample-based XM work on **Winter Harvest**, kept because the
XM build is where Winter Harvest's MIDI comes from.

No AI in this project can hear. Everything below marked "measured" is a number from a render;
whether a tune or an instrument sounds good is the owner's call from the MP3 previews.

## FM tunes on the tapes

### One command per tune

```
python tools/xm/xmasify.py tools/xm/tunes/silent_night.json   # one tune: MIDI file, report, two MP3s
python tools/xm/xmasify.py --all                              # every tune
python tools/xm/xmasify.py --inspect some.mid                 # what is in a supplied MIDI file
python tools/xm/fm_check.py --all                             # host tests, every tune
python tools/xm/fm_table.py --all                             # what goes on which tape
```

Input: any format 0 or 1 MIDI file and a small settings file `tools/xm/tunes/<name>.json`.
Output: `assets/source/music/midi/<name>.mid` (format 0, 96 ticks per quarter, what the DOS driver
plays), `build/preview/fm/<name>_opl3.mp3` and `_opl2.mp3` (the same file played by the real driver
into the chip emulator with 18 and with 9 voices), and `<name>_report.txt`.

A supplied MIDI goes in `assets/source/music/midi/incoming/` (or `src/`); copy a settings file,
point `source` at it, run the command, read the report, listen.

What the pipeline does, in order:

1. **Clean-up.** Tracks merged; the sustain pedal folded into note lengths; pitch bend, every
   controller and all system messages dropped (the report counts them); empty bars at the start
   removed; the tempo map kept. The report prints any text in the file and flags copyright or
   credit notices: the repository is public, so only public-domain tunes or the owner's own ship.
2. **Roles.** The melody (the high, mostly one-note-at-a-time part, or the channel named in the
   settings), the bass, and a chord for every half bar (every bar in 3/4), found from the notes.
3. **Band.** `"restyle": "full"` (the default when the file is only a melody and chords) replaces
   the accompaniment with one in the tape's style and plays several verses that build up, with a
   two-bar introduction made from the tune's last line. `"light"` (the default for a full
   arrangement) keeps the supplied parts and instruments as they are.
4. **Christmas layer**, each amount 0-1 in the settings: sleigh bells on the beat, glockenspiel or
   celesta doubling the melody an octave up, tubular bells on phrase starts and the last chord, a
   warm string pad, a ritard through the last bar and a held last chord with a rising bell figure.
5. **Voices.** MIDI channel number is priority in the driver (channel 1 most important). Our own
   arrangements never need more than 9 notes at once on the essential parts (melody, bass,
   doubling, bells, accompaniment, drum kit), so an OPL2 plays all of those; pad and other extras
   sit on channels 12 and up and an OPL2 plays them only when a voice is free. An OPL3 plays
   everything, plus each instrument's second voice when a voice is spare. A supplied arrangement
   is not thinned; on an OPL2 the priorities decide (melody and bass first, kick and snare next).
6. **Levels.** Each part is rendered alone through the driver and emulator on both chips and set
   to the style's mix (dB below the melody), then the whole tune is brought to the same loudness
   as every other tune (-28.8 on `fmtools.loudness`, Winter Harvest's level) with the peak at
   least 6 dB under full scale on both chips.
7. **Checks** (in the report and in `fm_check.py`): see "Checks" below.

### Settings file

```json
{
  "title": "SILENT NIGHT",
  "source": "assets/source/music/midi/src/silent.mid",
  "style": "classic",
  "tape": 0, "side": "A", "slot": 4,
  "approved": false,
  "christmas": {"amount": 1.0}
}
```

| Key | Meaning | Default |
| --- | --- | --- |
| `title` | Shown on the deck (at most 39 characters) | required |
| `source` | The supplied MIDI file | required |
| `style` | The tape's character: `classic`, `chip`, `16bit`, `80s`, `cny`, `jazz`, `rock` (table below) | `classic` |
| `tape`, `side`, `slot` | Where it goes: tape 0-7 (0 Christmas 2026, 1 8-bit, 2 16-bit, 3 80s, 4 Chinese New Year, 5 Restaurant, 6 Jazz, 7 Rock), side A or B, place 1-5. It replaces the synth song in that place when the card has FM | not on a tape |
| `approved` | `true` once the owner has said yes. Only approved tunes are packed into `XMAS.DAT` | `false` |
| `christmas` | `amount` scales the whole layer (0 = none, 1 = the style's normal amount). `sleigh`, `glock`, `bells`, `pad` set one ingredient (0-1) instead of the style's value; `ritard` and `hold` (0-1, or more) the ending | amount 1, ritard 1, hold 1 |
| `restyle` | `full`, `light` or `auto` (see step 3) | `auto` |
| `melody`, `bass` | Channel number (1-16) when the automatic choice is wrong; `"bass": null` for none | `auto` |
| `mix` | Level of named parts in dB relative to the melody, e.g. `{"bass": 6, "drums": 5}`; part names are in the report | the style's mix |
| `verses`, `intro_bars` | Full restyle: how many times through, and the introduction | by length; 2 bars |
| `transpose`, `tempo`, `lead_octave` | Semitones; tempo factor; move the melody by octaves | 0, 1.0, 0 |
| `max_seconds` | A light arrangement longer than this is cut at a phrase end; a full one gets fewer verses | 170 |
| `phrase_bars` | Phrase length for bells and cuts | 8 |
| `beats_per_bar` | Bar length in quarter notes if the file's time signature is missing or wrong | from the file |
| `level` | dB louder or quieter than the common loudness | 0 |
| `stereo` | OPL3 only: accompaniment left, doubling right (the chip has left, both, right) | false |
| `asset` | Name of the entry in `XMAS.DAT` (at most 15 characters) | `fm_` + file name |
| `notes` | Free text for people | |

Styles (programs are General MIDI numbers, 1-based as in the reports):

| Style | Tape | Lead | Bass | Accompaniment | Drums | Doubling |
| --- | --- | --- | --- | --- | --- | --- |
| `classic` | Christmas 2026 | flute 74 | acoustic bass 33 on the down beats | harp 47 in running eighths, strings 49 | none (sleigh bells) | glockenspiel 10 |
| `chip` | XMAS 8-bit | square 81 | synth bass 39, octave bounce | one square voice running the chord in sixteenths | kick, snare, hat | the melody again a dotted eighth later (echo); no pad |
| `16bit` | Christmas 16-bit | saw 82 | fingered bass 34 in eighths | electric piano 5 on the off beats, synth strings 51 | kit with fills | glockenspiel |
| `80s` | Christmas 80s | synth brass 64 | synth bass 39 in eighths | FM electric piano 6 held, synth strings 51 | electric snare with claps, tom fills | glockenspiel, more bells |
| `cny` | Chinese New Year | violin 41 | acoustic bass | koto 108: root, fifth, octave only | wood blocks, a Chinese cymbal on verse starts | glockenspiel, light |
| `jazz` | XMAS Jazz | vibraphone 12 | walking acoustic bass | electric piano, Charleston rhythm | ride and pedal hat, swung | celesta 9, light |
| `rock` | XMAS Rock | distortion guitar 31 | picked bass 35 in eighths | power chords (root and fifth) in eighths | rock kit with crashes and fills | glockenspiel |

The Restaurant tape has no style: it stays on the synth as it is.

### Instruments

`tools/xm/fm_patches.py` is the instrument set: the Freedoom General MIDI set
(`tools/xm/freedoom_bank.json`, BSD 3-clause, notice below) with the project's own on top.
`tools/xm/make_opl_bank.py` writes `tools/xm/dos/oplbank.h` (only what the packed tunes use: what
ships) and `oplbank_gm.h` (everything; the host tools use it). `tools/build_assets.py` runs it, so
the program's table always matches the tunes.

Every instrument has a two-operator voice an OPL2 plays alone. Most also have a second voice
(detuned or an octave apart) that an OPL3 adds. Measured with both voices an instrument is up to
9 dB louder than with one, which would change the balance between the chips, so the bank carries
a per-instrument make-up level (`boost`, 0.75 dB steps, from `bank_levels.json`) that the driver
adds when only the first voice plays. After it the two chips are within about 1 dB for most
instruments; at full volume there is no headroom left for it, so the quietest single voices
(distortion guitar, koto) stay 3-4 dB down on OPL2.

```
python tools/xm/bank_check.py 9 14 d83      # measure programs (0-based) and drums (d + note)
python tools/xm/bank_check.py --demo        # build/preview/fm_instruments_opl3.mp3 / _opl2.mp3: a listening sheet
python tools/xm/bank_check.py --levels      # after changing an instrument: re-measure all, rebuild the bank
```

Review by measurement (note C5, velocity 100; level = loudest 50 ms in dBFS on OPL2 / OPL3; ring =
ms to fall 20 dB after the strike or the release; centroid = brightness):

| Instrument (GM, 1-based) | Level | Attack | Ring | Centroid | Verdict |
| --- | --- | --- | --- | --- | --- |
| Celesta 9 | -30.7 / -30.7 | 0 ms | 716 ms | 1.0 kHz | Freedoom's, kept |
| Glockenspiel 10 | -30.5 / -30.5 | 0 | 547 | 2.3 kHz | Freedoom's, kept (our own attempt rang only 90 ms) |
| Music box 11 | -31.9 / -31.6 | 0 | 720 / 272 | 2.0 kHz | kept |
| Vibraphone 12 | -29.3 / -29.5 | 0 | 183 after release | 0.8 kHz | kept |
| Tubular bells 15 | -35.7 / -35.6 | 0 | 1450 | 2.6 kHz | kept |
| Harp 47 | -31.3 / -30.7 | 0 | 713 | 1.4 kHz | kept |
| Strings 49 | -44.3 / -45.8 | 35-47 | 315 | 2.0 / 4.3 kHz | kept; quiet, the mix makes up for it |
| Slow strings 50 | -39.8 / -40.8 | 281-307 | 634 | 1.9 / 4.0 kHz | kept |
| Synth strings 51 | -37.1 / -37.7 | 22-29 | 686 | 1.4 / 2.0 kHz | kept |
| Choir 53 | -35.7 / -35.6 | 84-122 | 358 | 1.2 kHz | kept; on OPL3 it fades 12 dB while held |
| Church organ 20 | -34.5 / -34.8 | 20 | 177 | 1.3 kHz | kept |
| Brass 62, synth brass 64 | -32.0, -33.2 | 0, 36 | 96 | 2.8 / 1.7 kHz | kept; synth brass 63 is 8 dB quieter, not used |
| Flute 74 | -31.5 | 40 | 13 | 1.1 kHz | kept |
| Square lead 81 | -25.8 / -25.7 | 0 | 97 | 1.6 kHz | **own**: Freedoom's was 10-14 dB quieter than everything else and buried Winter Harvest's melody. Soft pulse wave with vibrato; odd harmonics only (third -10 dB, fifth -7, seventh -20) |
| Saw lead 82 | -33.2 | 1 | 13 | 6.3 kHz | kept |
| Electric pianos 5, 6 | -30.1, -37.5 | 0 | 47, 718 | 1.5-2.1 kHz | kept |
| Distortion guitar 31 | -37.9 / -33.4 | 2-4 | 23-66 | 5-6 kHz | kept; weaker on OPL2 |
| Basses 33, 34, 35, 39 | -32.0, -30.6, -35.6, -32.0 | 0 | 11-275 | 1.4-1.7 kHz | kept |
| Violin 41, koto 108 | -33.9, -37.3 / -34.4 | 41, 4 | 195, 712 | 1.3, 5.6 kHz | kept; fiddle 111 measured 11 kHz centroid and is not used |
| Sleigh bells, drum 83 | -33.3 / -33.1 | 0 | 155 | 8-10 kHz | **own**: the Freedoom kit stops at note 81. A burst of high inharmonic partials; the second voice is another cluster a minor third lower |
| Kick 36, snare 38, electric snare 40 | -33.5, -32.1, -32.4 | 0 | 45-96 | 1.4-2.2 kHz | kept |
| Closed hat 42, crash 49, ride 51 | -41.3, -36.8, -42.3 | 0 | 105, 668, 351 | 7.7 kHz | kept; hat and ride are quiet |

Pitch was checked for every pitched instrument above: within 0.11 semitone of the note.

### In the program

- `tools/xm/fm_table.py` reads the settings files; `tools/build_assets.py` packs each approved
  tune into `XMAS.DAT` under its asset name and writes the `fmtunes` entry, one line per tune:
  `asset|TITLE|seconds|tape|side|slot`. `XMAS_FM_ALL=1 sh build.sh` packs unapproved tunes too
  (for testing only).
- `src/music.c` reads the table. When the card has an FM chip, a tune replaces the synth song in
  its place on the tape; its entry is silent and only keeps time (length = the tune + 1.5 s for
  the last notes to ring), so PLAY, PAUSE, F.FWD, REW, the counter, the title and the end of the
  side work as for any song. Sides stay at five minutes: FM tunes are never shortened, synth
  songs on the same side lose repeats first; `fm_table.py` refuses a side whose FM tunes alone
  would not fit. Without an FM chip, with sound off, and in the browser song player, nothing
  changes: the synth song book plays.
- `src/fm.c` plays the selected tune with the driver; `src/fm.h` declares `fm_select`.
- Cost on the floppy: a tune is 5-24 KB of MIDI but packs to about 1-6 KB inside `XMAS.DAT`
  (repeated verses compress well). See `docs/SPEC.md` for bytes free.

### Checks

`python tools/xm/fm_check.py` (packed tunes, with the instrument table the program ships) and
`--all` (every tune). For each tune, on both chips, through the real driver: the file is format 0
and re-reads with the same notes; every program and drum has an instrument; the driver reaches
the end at the right time, starts every note, leaves no voice keyed on, never uses more voices
than the chip has and never clips; an OPL3 refuses or cuts no note; starting from the middle
(what winding does) also ends cleanly and makes sound; the output is silent two seconds after the
end. Per side: the FM tunes fit in five minutes. `python tools/xm/dos/hosttest.py FILE.mid` still
checks the driver's MIDI-port output, MT-32 mode and the General MIDI controllers.

### What the tools need

Python with numpy, `zig cc`, ffmpeg, and one thing that is deliberately not in the repository:
**Nuked-OPL3** (LGPL 2.1), `opl3.c` and `opl3.h` from `github.com/nukeykt/Nuked-OPL3`, in
`build/third_party/nuked-opl3/`. `tools/xm/fmrender.c` links it with the real driver. The Freedoom
instrument data is in the repository (`freedoom_bank.json`), so the Freedoom download described
under "FM preview" is only needed by the older `opl_preview.py`.

### Tunes built so far

Only Winter Harvest is approved and packed. The carols are public domain; their melodies and
chords come from the song book (`python tools/xm/carols.py SILENT DECK ...` writes plain source
files to `assets/source/music/midi/src/`). Numbers from `fm_check.py --all`:

| Tune | Style | Would go on | MIDI bytes | Packed about | Length | Notes | OPL2 notes dropped |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Winter Harvest | owner's arrangement, rebalanced | 16-bit A1 (**approved, shipped**) | 15,112 | 5.2 KB | 2:34 | 1947 | 3 |
| Winter Harvest with the Christmas layer | preview only | - | 19,888 | 6.6 KB | 2:38 | 2601 | 315 (all decoration) |
| Silent Night | classic | Christmas 2026 A4 | 5,430 | 0.9 KB | 1:49 | 667 | 6 (pad) |
| Deck the Halls | chip | 8-bit A2 | 23,441 | 1.1 KB | 2:07 | 3039 | 0 |
| Carol of the Bells | 16bit | 16-bit A2 | 23,763 | 1.4 KB | 1:57 | 3218 | 233 (pad) |
| Hark the Herald Angels Sing | 80s | 80s B4 | 18,192 | 1.4 KB | 2:16 | 2521 | 170 (pad) |
| Xin Nian Hao | cny | Chinese New Year A1 | about 8,100 | 0.8 KB | 1:14 | 1038 | 16 (pad) |
| God Rest Ye Merry Gentlemen | jazz | Jazz A2 | 12,044 | 1.1 KB | 1:55 | 1629 | 0 |
| Joy to the World | rock | Rock A3 | 20,780 | 1.4 KB | 1:56 | 2872 | 2 |

Winter Harvest's balance: measured alone, its melody played 17 dB below the arpeggio on FM (the
Freedoom square lead is that quiet). In the owner's stems the vocal is 8 dB below the synth
arpeggio, 6 below the bass, 5 below the drums, 4 below the keyboard and 2 above the woodwinds
(`fmtools.loudness` of each stem). The tune's `mix` now sets exactly those, with the new square
lead. Nothing else in it changed: same notes, no Christmas layer, no ritard.

Known limits: bar lines come from the file's first time signature (no changes of metre); a tune
that starts with a pick-up needs its file to start with the rest of that bar; 6/8 is treated as
three quarter beats; pitch bends are dropped; one tempo for a full restyle.

## XM module

Real FastTracker II modules for the tape deck, built from a song's MIDI parts and audio stems.
The first one is Winter Harvest. Not played by the DOS program (see "What the DOS program needs
to play XM"); it stays as the sample-based version.

## Files

| Path | What |
| --- | --- |
| `assets/source/music/winter_harvest/` | Source material: 11 MP3 stems, 10 MIDI parts (no MIDI for Strings) |
| `tools/xm/songs/winter_harvest.json` | The song file: which part feeds which channel, which samples to cut |
| `tools/xm/build_xm.py` | Builds the module from a song file |
| `tools/xm/check_xm.py` | Builds, validates, renders, writes the MP3 preview and compares with the stems |
| `tools/xm/midi.py`, `samples.py`, `xmfile.py` | MIDI reader, sample cutting/looping/synthesis, XM writer and strict reader |
| `tools/xm/build_mid.py` | Builds the Standard MIDI File from the same song file |
| `tools/xm/opl_preview.py`, `opl_render.c` | Renders the MIDI as OPL3 / OPL2 FM for listening (needs two downloads, see "FM preview") |
| `assets/source/music/xm/winter_harvest.xm` | The module |
| `assets/source/music/midi/src/winter_harvest.mid` | The MIDI file from this pipeline; `xmasify.py` makes the tape's `midi/winter_harvest.mid` from it |
| `build/preview/winter_harvest_xm.mp3` and `_report.txt` | Preview and measurement report (not in git) |

Needs only what is already on the machine: Python with numpy and scipy, and an ffmpeg built with
libopenmpt (it decodes the MP3 stems and renders the XM for checking).

```
python tools/xm/check_xm.py tools/xm/songs/winter_harvest.json     # build + validate + preview + report
python tools/xm/build_xm.py tools/xm/songs/winter_harvest.json     # build only
python tools/xm/build_xm.py SONG.json --only lead,echo --out build/xm/lead.xm   # hear one part
python tools/xm/xmfile.py assets/source/music/xm/winter_harvest.xm # validate any XM
```

The build is deterministic: the same inputs give the same bytes.

## Winter Harvest as built

- 67,165 bytes (29,940 after zlib), 12 channels, 10 instruments, 17 patterns, 1070 rows, 2 min 34 s.
- Speed 6, 105 BPM for the body, slowing to 98 over the last bars as the recording does.
- All samples 8-bit mono, 11-22 kHz: 44.0 KB of samples, 19.8 KB of patterns, 3.4 KB of headers.

| Ch | Part | Instrument | Where the notes come from |
| --- | --- | --- | --- |
| 1 | kick | cut from Drums stem | Drums + Percussion MIDI, note 36 |
| 2 | snare / clap | cut from Drums stem | notes 38, 39 |
| 3 | hat | cut from Drums stem | notes 42, 46, 54 |
| 4 | crash | cut from Drums stem | note 49 |
| 5 | bass | looped note cut from Bass stem | Bass MIDI, "Synth Bass 1" tracks |
| 6 | lead | synthesised soft pulse with vibrato | Vocals MIDI, "Synth Choir" tracks (the clean melody line) |
| 7 | lead echo | same, 3 rows later at 35 %, panned right | copy of channel 6 |
| 8 | counter melody | looped note cut from Woodwinds stem | Woodwinds MIDI, "Synth Choir" tracks |
| 9 | arpeggio | plucked note cut from Guitar stem | Synth MIDI, "Electric Piano 1", thinned to one note per row |
| 10-12 | pad | synthesised string ensemble | Keyboard MIDI, "Synth Strings 1", reduced to three voices |

Left out: the piano comping in the Keyboard part (the arpeggio and pad carry the harmony), Brass
(13 notes), FX sweeps, and the Strings stem (no MIDI; it is only audible in two bars).

To reach about 60 KB: shorten the crash to 0.45 s and cut kick, snare, clap and pluck at 11 kHz
instead of 16.7 kHz. That was measured at 56,046 bytes; the cost is duller drums and a shorter
cymbal. Going lower means a 4 KB pad loop (faster beating) or thinning the arpeggio channel, which is
the largest share of the pattern data.

## Straight MIDI

```
python tools/xm/build_mid.py tools/xm/songs/winter_harvest.json
```

`build_mid.py` runs the same arrangement as the XM build and writes it as a format 0 Standard MIDI
File, so one song file gives both. It now writes to `assets/source/music/midi/src/winter_harvest.mid`,
the source that `xmasify.py` turns into the tape's file (see "FM tunes on the tapes"). The `midi` block in the song file maps arrangement channels to
MIDI channels, General MIDI programs, volume, pan, reverb and chorus.

Winter Harvest as MIDI: 15,349 bytes (6,109 after zlib), 1947 notes, 12 tempo events, 2 min 34 s.

| MIDI ch | Part | GM program |
| --- | --- | --- |
| 1 | lead | 81 Lead 1 (square) |
| 2 | counter melody | 74 Flute |
| 3 | arpeggio | 47 Orchestral Harp |
| 4 | bass | 39 Synth Bass 1 |
| 5 | pad, three voices | 51 Synth Strings 1 |
| 10 | drums | GM kit: 36 kick, 38 snare, 39 clap, 42 hat, 49 crash |

The echo channel is not sent; reverb (controller 91) and chorus (93) do that job on a wavetable
synth and are ignored by FM.

Written to play on every rung of the ladder:

- **Only General MIDI programs in bank 0** and the standard drum kit, so nothing depends on one
  maker's sound set. The file opens with GM System On and XG System On; a device that knows
  neither ignores them. XG-only voices could be added later behind bank select without breaking
  the others.
- **Few notes at once:** at most 7 melodic and 3 drum notes. OPL3 (18 voices) never runs out.
  OPL2 used as 9 plain voices is short in 0.3 % of rows; OPL2 with its built-in rhythm section
  (6 melodic voices) is short in 25.6 % of rows, where the driver would have to drop a pad voice.
  Release tails on FM can add to this.
- **Format 0, running status, 480 ticks per quarter**, tempo as ordinary tempo events, set-up
  messages one sixteenth after the reset messages so a synth has time to reset.

Checked by measurement: the file is read back with `midi.py`, note count and length match the
arrangement, and the voice counts above come from the re-read file. The FM case is rendered by
`opl_preview.py` (below). The wavetable case is not rendered here; opening the `.mid` in Windows
plays it through the built-in wavetable synth, which is the closest quick check for XG and
Sound Blaster Live.

### Sound cards and what the program would need

| Card | How it would be played | Notes |
| --- | --- | --- |
| Yamaha XG (DB50XG, SW60XG, YMF7xx with its DOS driver) | MIDI bytes to the MPU-401 port (usually 330h) | Best sound; reverb and chorus honoured |
| Sound Blaster Live | Same, through its DOS driver's MPU-401 emulation | Driver must be loaded |
| Sound Blaster AWE32 / AWE64 | MPU-401 emulation (AWEUTIL), else the OPL3 on the card | Driving the wavetable chip directly is a separate, larger job |
| Sound Blaster 16, Pro 2, and other OPL3 cards | Program's own FM driver, 18 voices | Main FM target |
| AdLib, Sound Blaster 1.x / 2.0, Pro 1 | Same FM driver, 9 voices | Voice stealing as measured above |

The driver now exists in `tools/xm/dos/` (see "DOS driver"); what follows was the estimate made
before it was written, kept for the reasoning. Pieces the DOS program needs:

- A format 0 MIDI reader and sequencer on a timer: about 150 lines.
- MPU-401 output with a reset-and-acknowledge probe: about 50 lines.
- OPL2/OPL3 driver: detection at 388h, voice allocation, note to frequency, volume: about 300
  lines, 3-5 KB of code in all with the above.
- FM patches. A full General MIDI set is about 2.5 KB; this tune needs 5 programs and 5 drums,
  about 130 bytes, if only the patches in use are shipped. The patches still have to be written or
  taken from an existing set with a suitable licence, and tuned by ear.
- Card choice: the `BLASTER` variable gives the ports (`P330` for MIDI); otherwise probe.

Disk: 15 KB raw or 6 KB compressed per tune plus the driver is a tenth of the XM route, but the
floppy's 3.5 KB free still does not hold it without giving something up.

### FM preview

```
python tools/xm/opl_preview.py tools/xm/songs/winter_harvest.json
```

(Older tool, superseded by `xmasify.py` and `fmrender.c`, which use the real driver.) Plays the
MIDI file through a small General MIDI FM driver (in `opl_preview.py`) into an OPL3 chip emulator
and writes `build/preview/winter_harvest_opl3.mp3` and `..._opl2.mp3`. It is a
preview tool for the build machine, not the DOS driver, but the driver logic is the same job.

It needs two things that are deliberately not in the repository. Fetch them into
`build/third_party/` (not in git):

- **Nuked-OPL3** (LGPL 2.1), `opl3.c` and `opl3.h` from `github.com/nukeykt/Nuked-OPL3`, into
  `build/third_party/nuked-opl3/`. Compiled with `zig cc` on first run.
- **Freedoom FM instruments** (BSD 3-clause), `config.py` and the `instruments/*.sbi` files from
  `github.com/freedoom/freedoom`, folder `lumps/genmidi`, into
  `build/third_party/freedoom-genmidi/`. `config.py` is read as text, never run.

Measured on Winter Harvest:

| | OPL3 (18 voices) | OPL2 (9 voices) |
| --- | --- | --- |
| Most voices sounding at once | 17 | 9 |
| Notes that had to steal a voice | 0 | 3 |
| Onsets against the stems | +20 ms, correlation 0.76 | +20 ms, correlation 0.67 |
| Pitch content per beat (wrong-key baseline) | 0.84 (0.27) | 0.86 (0.30) |
| Register writes for the whole tune | 49,728 | 29,207 |

On OPL3 the driver also plays each instrument's second, detuned voice, which is why it uses
17 voices; on OPL2 it plays the first voice only.

Things learned that the DOS driver must copy:

- The Freedoom instruments are written for a driver that sounds **one octave above** the standard
  note-to-frequency mapping; the note offsets in `config.py` (mostly -12) undo that. Without the
  extra octave every part plays an octave low. Bass, flute and the OPL3 lead were measured at the
  intended octave after the fix; harp and strings mostly so (their second voice sits lower by
  design).
- Volume: velocity x channel volume on the General MIDI curve (40 log10), applied to the carrier's
  total level in 0.75 dB steps, and to the modulator too for additive instruments.
- Voice stealing: reuse the voice released longest ago, else the oldest sounding one.
- Shipping these instruments in the program means carrying the Freedoom copyright notice and
  BSD licence text with it. Five programs and five drums are about 130 bytes of data.

## DOS driver

`tools/xm/dos/` holds the player; `build.sh` compiles `midiplay.c` into `XMAS.EXE` and
`src/fm.c` drives it.

| File | What |
| --- | --- |
| `midiplay.c`, `midiplay.h` | The driver: format 0 MIDI sequencer, OPL2/OPL3 FM, MPU-401 output |
| `oplbank.h`, `oplbank_gm.h` | Generated FM instruments and tables (`python tools/xm/make_opl_bank.py`): the first holds only what the packed tunes use, the second the whole set. Both contain Freedoom data; keep the notice |
| `midtest.c` | `MIDTEST.EXE file.mid [opl2\|opl3\|gm\|mt32] [port]`, a stand-alone DOS player for testing |
| `hosttest.py`, `hosttest.c`, `mock/pc.h` | Runs the driver on the build machine against fake ports and checks every byte it writes |

Devices (`mid_open`):

| Device | Cards | What the driver does |
| --- | --- | --- |
| `MID_OPL3` | Sound Blaster Pro 2, 16, AWE; Yamaha OPL3 cards | 18 FM voices, both voices of two-voice instruments |
| `MID_OPL2` | AdLib, Sound Blaster 1.x / 2.0 / Pro | 9 FM voices, first voice only |
| `MID_GM` (same as `MID_MPU`) | Any General MIDI synth or module; Roland SC-55, Yamaha XG; Sound Blaster Live and AWE through their DOS drivers | Sends the file's bytes, reset messages included, to the MPU-401 port |
| `MID_MT32` | Roland MT-32 and compatibles | Same port; channels moved up one (an MT-32 listens on 2-9 and 10), programs translated to MT-32 presets, reset messages and effect sends dropped |

**General MIDI.** The tune files are General MIDI, and the driver plays General MIDI two ways:

- On the MIDI port every channel message goes through untouched (programs, controllers, pitch
  bend, notes), so any General MIDI device plays the file as written.
- On FM the driver follows program changes, volume, expression, pan (OPL3: left, both, right),
  pitch bend (+-2 semitones), the sustain pedal, all-notes-off and reset-controllers. When voices
  run out, MIDI channel number is priority (1 highest; on the drum channel kick and snare rank
  with channel 3, sleigh bells just below the kit): a note takes a voice only from a part that is
  no more important, else it is not played. A second voice only ever takes a free voice. Built with `-DMID_FULL_GM` it carries all
  128 programs and drums 35-81 (the Freedoom set has no drum 69) and can play any General MIDI
  file; without it only the instruments the project's own tunes use, and a program that is not in
  the table falls back to the first one that is.

**Decided (11 Dec 2026): the program ships the tune's own instrument set**, the default build
(4.8 KB), not the full General MIDI set. `oplbank_gm.h` stays in the tree as an option only. Run
`make_opl_bank.py` again whenever a tune is added, so its instruments are in `oplbank.h`.

Limits: format 0 files only (what `build_mid.py` writes; most downloaded files are format 1 and
would need converting), pitch bend range fixed at two semitones, pan and effect sends ignored on
FM.

Not covered: Gravis UltraSound. It has no FM chip and no MIDI port of its own; playing MIDI on it
means loading instrument samples from the user's patch directory into the card and driving its
voices directly. That is a separate, larger driver.

How to use it from the program: `mid_detect_opl()` and `mid_detect_mpu(port)` say what is there,
`mid_open(device, port)`, `mid_play(data, length, loop)`, then call `mid_update(microseconds)`
often with the time that has passed (main loop or timer interrupt), and `mid_close()` at exit.
It allocates nothing and has no timer of its own.

Size as compiled by DJGPP (`-Os`): 4.8 KB with the project's own instruments (10 of them,
280 bytes), 9.4 KB with the whole General MIDI set (174 instruments, 4.9 KB). About 0.5 KB of
state.

Verified:

- **Host test** (`python tools/xm/dos/hosttest.py assets/source/music/midi/winter_harvest.mid`):
  on the MIDI port the driver sends exactly the file's 1947 notes, each within 1 ms of its time,
  with the two reset messages; in MT-32 mode the same notes on channels 2-6 and 10 with MT-32
  program numbers and no reset messages; it recovers when the port was left in UART mode. FM
  writes stay within 18 (OPL3) and 9 (OPL2) chip channels. General MIDI checks: all 174
  instruments of the full set key the chip; expression lowers the level, pitch bend retunes a
  sounding note and the sustain pedal holds it; on the MIDI port a file with those messages comes
  out unchanged.
- **In DOSBox-X**: `MIDTEST.EXE` built with DJGPP detected the chip (OPL3 on a Sound Blaster 16,
  OPL2 on a Sound Blaster 2.0), played the whole tune and exited. The captured audio matches the
  emulated preview: long-term spectrum correlation 0.99 for both, pitch content 0.93 (OPL3) and
  0.98 (OPL2), onsets in step throughout.
- **Not tested**: real hardware; a real MPU-401 device (DOSBox-X was run with no MIDI device, so
  only the handshake and the byte stream are checked); the MT-32 program table by ear.

Timing (fixed 11 Dec 2026 after the main session found `MIDTEST.EXE` finishing the tune in about
two seconds under `core=dynamic`, `cycles=max`):

- **Cause.** DJGPP's `uclock()` sometimes returns a value one timer tick (55 ms) too low and then
  jumps forward again; under those DOSBox-X settings it did so 45 times in 5 seconds. The test
  player subtracted readings as unsigned numbers, so one backwards step became an enormous
  elapsed time and the driver played the rest of the file at once. The driver itself was not at
  fault, but it trusted whatever it was given.
- **Driver.** `mid_update` now advances at most 100 ms of music per call, whatever it is told. A
  bad clock reading costs a brief slow-down, never a run-away. The host test feeds it ten absurd
  steps and checks the last note still starts on time.
- **Test player.** `midtest.c` uses a clock that never runs backwards (two readings that agree,
  highest value kept) and says how long it played and whether it reached the end.
- **Checked.** The old build finishes in seconds under those settings; the new one played for
  153.6 s and reached the end, twice, and the captured audio is in step with the reference for
  the whole tune (onset lag 0 ms in every 30 s window, spectrum correlation 0.99). One earlier run
  of the fixed build stopped at 49 s; it printed nothing because output was still buffered then,
  and it did not happen again in the two runs after, so its cause is unknown.
- **Chip detection** now waits for the chip's timer flag instead of a fixed number of port reads.
  The earlier note that detection failed in DOSBox-X's turbo mode was wrong: DOSBox-X started
  with `-silent` provides no FM chip unless `oplmode` is set explicitly, which is what those runs
  lacked. Detection works at `cycles=max`. The program should still let the user pick the device.
- When the program calls `mid_update` from its own loop, give it the loop's `dt`; do not call
  `uclock()` for it.

Freedoom licence (applies to the instrument data in `oplbank.h`):

> Copyright (c) 2001-2024 Contributors to the Freedoom project. All rights reserved.
> Redistribution and use in source and binary forms, with or without modification, are permitted
> provided that the following conditions are met: redistributions of source code must retain the
> above copyright notice, this list of conditions and the following disclaimer; redistributions in
> binary form must reproduce the above copyright notice, this list of conditions and the following
> disclaimer in the documentation and/or other materials provided with the distribution; neither
> the name of the Freedoom project nor the names of its contributors may be used to endorse or
> promote products derived from this software without specific prior written permission.
> THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR
> IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
> FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
> CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
> DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
> DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
> WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY
> WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

## How the pipeline works

1. **Time grid.** The MIDI files carry a beat-by-beat tempo map taken from the recording. Beat *b*
   becomes row *b* x 4, so notes land on sixteenths however the tempo wanders. `plan_tempo` then
   picks whole-number XM BPM values (`Fxx` commands) that keep the module within 20-30 ms of that
   map; a steady song gets one tempo, a ritardando gets a few steps.
   `downbeat_beat` says which beat is the first bar line, so the first pattern holds the pickup and
   every later pattern starts on a bar.
2. **Notes.** Each entry under `lines` turns MIDI tracks into channel events:
   - `mono`: one line (melody, bass). Where notes collide the longest wins (or `high` / `low`).
     Optional `echo` copies the line to another channel, delayed and quieter.
   - `arp`: a dense keyboard part thinned to one note per row, the highest that is not a repeat.
   - `chords`: sustained chords folded into one octave and shared between the listed channels;
     voices that do not change are left ringing.
   - `drums`: General MIDI drum notes mapped to channel and instrument; several parts are merged.
   The transcriptions are noisy (bleed from other instruments, octave ghosts), so every note is
   checked against its own stem: the stem's level at that moment sets the note's volume, and
   notes where the stem is nearly silent are dropped.
3. **Samples.** `note` instruments search the stem for the cleanest single note of the part: long
   enough, nothing else sounding in that stem's MIDI, strongly periodic at the expected pitch. The
   note is cut at its real onset, resampled, looped over a whole number of periods with a
   crossfade, and tuned from its measured pitch. `hit` instruments take the most isolated drum hit.
   If nothing clean is found the instrument falls back to a synthesised one of the same kind
   (`fallback`), and `synth` instruments are always synthesised. The build report says which
   happened and how clean each loop join is.
4. **Module.** Patterns of 4 bars, packed, identical patterns shared. Volume goes in the volume
   column, per-channel panning in `8xx` only where it differs from the instrument's own.

## Adding the next tune

1. Put the stems and MIDI parts in `assets/source/music/<song>/`.
2. Copy `tools/xm/songs/winter_harvest.json` to `<song>.json`. Set `title`, `source_dir`,
   `file_pattern`, `output`, `preview`, `stems` and `tempo_part` (any part whose MIDI has the tempo
   map).
3. Look at what the MIDI holds before choosing sources. Track names repeat and one file can hold
   several instruments, so select with `"names": [...]` or `"tracks": [...]`:
   ```
   python -c "import sys; sys.path.insert(0,'tools/xm'); import midi; m=midi.read(sys.argv[1]); print(m.names, len(m.notes))" "path/to/part.mid"
   ```
4. Set `downbeat_beat` (0 if the song starts on a bar line), then fill in `channels`,
   `instruments` and `lines`. Keep the channel count even (FastTracker requires it).
5. Run `check_xm.py`. Read the report: instruments that fell back to synthesis, notes dropped, and
   the section table. Fix sources or volumes and run again.

Song file keys worth knowing: `vol` (0-64 per line), `drop_below` (stem level under which a note is
discarded), `min_rows`, `range`, `transpose`, `level_from` (use another stem for levels),
`bpm` (force one tempo), `bars_per_pattern`, `tail_rows`, `part_checks` (which channels to compare
with which stems). Instruments take `rate`, `bits` (8 or 16), `pan`, `env`, `sustain_point`,
`fadeout`, `vib` (type, sweep, depth, rate), `pitch_range`, `loop_t`, `length`, `highpass`.

A song with no stems can still be built from MIDI alone by making every instrument `synth`, but
note levels are read from stems today, so that path needs a small change (`level()` returning a
constant).

## Sample budget

Sizes are for 8-bit mono; 16-bit doubles them.

| Kind | Rate | Length | Bytes |
| --- | --- | --- | --- |
| kick, snare, clap | 16.7 kHz | 0.20-0.22 s | 3.3-3.7 KB each |
| closed hat | 22 kHz | 0.07 s | 1.5 KB |
| crash | 11 kHz | 0.9 s | 9.9 KB |
| looped note cut from a stem (bass, wind) | 11-16.7 kHz | attack + about 0.1 s loop | about 3 KB |
| plucked one-shot | 16.7 kHz | 0.45 s | 7.7 KB |
| synth lead | 16.7 kHz | 256-sample loop | 0.3 KB |
| synth pad | 16.7 kHz | 8192-sample loop | 8.2 KB |

A tune like this one is 55-70 KB: about 45 KB of samples and 20 KB of patterns. Pattern data is
roughly 1 byte per empty cell and 3-5 per note, so channels and song length cost more than they
seem. Nine such tunes are about 600 KB raw, 270 KB zlib-compressed (estimated from this one's
ratio).

## Checking

`check_xm.py` measures; it cannot listen.

- Structure: `xmfile.read` re-parses every header, pattern and sample and fails on any stray or
  missing byte, bad loop, or pattern cell that points at a missing instrument.
- Playback: ffmpeg's libopenmpt renders the module; libmodplug is tried as a second decoder.
- Against the stems mix: length, tempo, beat alignment, and per 4-bar section the level, onset
  timing and pitch content (chroma). Each pitched part is also rebuilt alone and compared with its
  own stem, next to a wrong-key baseline so the number means something.

Renders are made at 44.1 kHz because players use a whole number of samples per tick; at 48 kHz
and 105 BPM libopenmpt runs 0.075 % fast (about 0.1 s over the song), which is the player's
rounding and not an error in the module.

## What the DOS program needs to play XM

Not implemented. Facts and estimates for the decision:

- **Player features this module uses:** linear frequency table, 8-bit delta samples with forward
  loops, volume column set-volume, key-off, volume envelope with sustain point, fadeout,
  instrument auto-vibrato, effects `8xx` (pan) and `Fxx` (BPM). No pattern jumps, slides,
  arpeggio, retrigger, panning envelopes or ping-pong loops. Keeping later tunes inside this set
  keeps the player small.
- **Code size (estimate, not built):** a purpose-written C player for exactly this subset is
  roughly 600-900 lines, about 6-10 KB in the DJGPP executable. A general XM player is 15-25 KB.
- **Memory:** the module itself (67 KB) plus 12 channel states. Samples can be played in place
  after delta decoding; under 150 KB in all, with 16-bit mixing buffers.
- **CPU:** 12 channels mixed at 22 kHz with linear interpolation is comfortable on a Pentium.
  At 22050 Hz and 105 BPM a tick is exactly 525 samples.
- **Disk:** the floppy has about 3.5 KB free. Neither the player nor one module fits. The options,
  not chosen here:
  1. **Second disk.** Nine tunes at this size fit easily (about 600 KB raw). The program would
     look for the music disk or directory and fall back to the built-in song book.
  2. **Web version only.** The js-dos bundle has no 1.44 MB limit; the DOS floppy keeps the
     built-in synth.
  3. **Make room on disk one.** Replace part of the song book for that tape with the module. Even
     zlib-compressed this tune is 30 KB plus the player, so something of that size has to go.
- The existing synth in `src/music.c` already feeds the Sound Blaster stream; an XM mixer would
  produce the same kind of buffer, so the tape deck logic (play, stop, counter, VU meters) can stay
  as it is.
