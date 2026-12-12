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
| `tools/xm/opl_preview.py`, `opl_render.c` | Renders the MIDI as OPL3 / OPL2 FM for listening (needs two downloads, see "FM preview") |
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

Plays the MIDI file through a small General MIDI FM driver (in `opl_preview.py`) into an OPL3
chip emulator and writes `build/preview/winter_harvest_opl3.mp3` and `..._opl2.mp3`. It is a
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

`tools/xm/dos/` holds the player for the real DOS program. It is kept out of `src/` on purpose:
`build.sh` compiles every file in `src/`, so dropping it there would change the floppy build
before anyone has decided what to give up for it.

| File | What |
| --- | --- |
| `midiplay.c`, `midiplay.h` | The driver: format 0 MIDI sequencer, OPL2/OPL3 FM, MPU-401 output |
| `oplbank.h`, `oplbank_gm.h` | Generated FM instruments and tables (`python tools/xm/make_opl_bank.py "assets/source/music/midi/*.mid"`): the first holds only what the project's tunes use, the second the whole General MIDI set. Both contain Freedoom data; keep the notice |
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
- On FM the driver follows program changes, volume, expression, pitch bend (+-2 semitones), the
  sustain pedal, all-notes-off and reset-controllers. Built with `-DMID_FULL_GM` it carries all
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
