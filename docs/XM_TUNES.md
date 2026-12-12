# XM tunes for the cassettes

Real FastTracker II modules for the tape deck, built from a song's MIDI parts and audio stems.
The first one is **Winter Harvest**, for the CHRISTMAS 16-BIT cassette.

**Direction (decided 11 Dec 2026): straight MIDI played by the sound card.** The same pipeline now
also writes a Standard MIDI File, `assets/source/music/midi/winter_harvest.mid`; see
"Straight MIDI" below. The XM module stays as the sample-based version (web or second disk).

Nothing here is wired into the DOS program yet. `src/music.c` still plays the built-in song book;
see "What the DOS program needs" below.

## Files

| Path | What |
| --- | --- |
| `assets/source/music/winter_harvest/` | Source material: 11 MP3 stems, 10 MIDI parts (no MIDI for Strings) |
| `tools/xm/songs/winter_harvest.json` | The song file: which part feeds which channel, which samples to cut |
| `tools/xm/build_xm.py` | Builds the module from a song file |
| `tools/xm/check_xm.py` | Builds, validates, renders, writes the MP3 preview and compares with the stems |
| `tools/xm/midi.py`, `samples.py`, `xmfile.py` | MIDI reader, sample cutting/looping/synthesis, XM writer and strict reader |
| `tools/xm/build_mid.py` | Builds the Standard MIDI File from the same song file |
| `assets/source/music/xm/winter_harvest.xm` | The module |
| `assets/source/music/midi/winter_harvest.mid` | The MIDI file for sound-card playback |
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
File, so one song file gives both. The `midi` block in the song file maps arrangement channels to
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
arrangement, and the voice counts above come from the re-read file. Not rendered to audio here:
the installed ffmpeg has no MIDI synthesiser, and an OPL render needs an FM chip emulator and an
FM patch set, neither of which is on this machine. Opening the `.mid` in Windows plays it through
the built-in wavetable synth, which is the closest quick check for the XG / Sound Blaster Live
case.

### Sound cards and what the program would need

| Card | How it would be played | Notes |
| --- | --- | --- |
| Yamaha XG (DB50XG, SW60XG, YMF7xx with its DOS driver) | MIDI bytes to the MPU-401 port (usually 330h) | Best sound; reverb and chorus honoured |
| Sound Blaster Live | Same, through its DOS driver's MPU-401 emulation | Driver must be loaded |
| Sound Blaster AWE32 / AWE64 | MPU-401 emulation (AWEUTIL), else the OPL3 on the card | Driving the wavetable chip directly is a separate, larger job |
| Sound Blaster 16, Pro 2, and other OPL3 cards | Program's own FM driver, 18 voices | Main FM target |
| AdLib, Sound Blaster 1.x / 2.0, Pro 1 | Same FM driver, 9 voices | Voice stealing as measured above |

Pieces the DOS program needs, none written yet (sizes are estimates):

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
