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
   least 6 dB under full scale, on each chip separately (each chip's block has its own volumes).
7. **Devices.** A set-up block for each of the four output devices is written at the start of
   the file (see "Four output devices").
8. **Checks** (in the report and in `fm_check.py`): see "Checks" below.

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
| `title` | Shown on the deck and written on the liner-notes card (at most 34 characters) | required |
| `targets` | Per-device instrument, level, place, effects, muting and drum substitutions (see "Four output devices") | the style's choices |
| `source` | The supplied MIDI file | required |
| `style` | The tape's character: `classic`, `chip`, `16bit`, `80s`, `cny`, `lounge`, `jazz`, `rock` (table below) | `classic` |
| `tape`, `side`, `slot` | Where it goes: tape 0 Christmas 2026, 1 8-bit, 2 16-bit, 3 80s, 4 Chinese New Year, 5 Restaurant, 6 Jazz, 7 Rock, 9 Bonus Stage (8 is XMAS TALK, which is speech and takes no tune), side A or B, place 1-5. It replaces the synth song in that place when the card has FM | not on a tape |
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
| `lounge` | Restaurant | vibraphone 12 | walking acoustic bass | electric piano 5 in running eighths, strings 49 | ride and pedal hat, lightly swung | flute 74 over the melody |
| `cdchanger` | Restaurant | soprano sax 65 | synth bass 39 in eighths | FM electric piano 6 held, synth strings 51 well forward | gated kit with claps | pan flute 76 over the melody |
| `teahouse` | Restaurant and Tea and Tinsel | flute 74 | acoustic bass 33 on the down beats | koto 108 in running eighths, strings 49 | none | orchestral harp 47 |
| `jazz` | XMAS Jazz | vibraphone 12 | walking acoustic bass | electric piano, Charleston rhythm | ride and pedal hat, swung | celesta 9, light |
| `rock` | XMAS Rock | distortion guitar 31 | picked bass 35 in eighths | power chords (root and fifth) in eighths | rock kit with crashes and fills | glockenspiel |

The `lounge` style is the Restaurant tape's: a hotel lounge trio rather than the Chinese
restaurant the synth once played there. It is the only style whose doubling is a flute rather
than a glockenspiel, and the only one whose lead and doubling are both melody instruments.
`cdchanger` is the Restaurant tape's other style, added on 14 Dec 2026 when the owner described
the tape as the CD changer of a Chinese American restaurant about 1990: soprano sax and pan
flute over an FM electric piano and synthesised strings, no swing. Its pad sits higher in the
mix than any other style's, because on those records the strings are the arrangement.

### Four output devices

Every tune is specified for four devices, each with its own instrumentation:

| Device | Limits | What it is good at, and how the tunes use it |
| --- | --- | --- |
| AdLib and other OPL2 cards | 9 two-operator FM voices, mono | The essential parts only need 9 notes; pad and extras play when a voice is free. Each instrument's single voice is made up in level (see Instruments) |
| Sound Blaster 16 and other OPL3 cards | 18 voices, left / both / right | Everything plays. Instruments get their second, detuned voice, and for accompaniment, doubling, bells and pad the two voices go one to each speaker, which gives width without moving a part to one side. Melody and bass stay in the middle |
| Roland SC-55 (or any General MIDI synth) on the MPU-401 port | 24 voices, 16 parts, reverb and chorus | Sampled celesta, glockenspiel, tubular bells, harp, strings and the real jingle bell (drum 83); a reverb and chorus send per part; variation tones (Orchestra strings, Square, Saw, Synth Bass 101); a drum kit per style (Standard, Power, Electronic, Brush) |
| Roland MT-32 on the MPU-401 port | 8 parts on channels 2-9 plus rhythm on 10, 32 partials, one reverb | Its own presets by number (Fantasy, Soundtrack, Syn Brass 1, Celesta 1, Tube Bell, Glock, Harp 1, Koto, Sho, SquareWave), the unit's reverb set per style (room, hall or plate). It has no jingle bell, wood block, Chinese cymbal or pedal hat: tambourine, claves and rim shot, crash and closed hat stand in |

**One file per tune, not four.** The notes are shared; what differs between devices is small
(instrument, level, place, effects, which parts play, drum substitutions), so each tune file
opens with one set-up block per device and the driver applies the block for the device that is
open. Measured on the floppy: the four blocks add about 350 bytes of MIDI and about 150 bytes
packed per tune. Four separate files per tune would cost three more packed copies of the notes
(about 1-6 KB each) and four entries per tune in `XMAS.DAT`. The price of one file is that a
device cannot have different notes for the same part; it can have a part of its own (a channel
only its block plays) or leave a part out.

The block is a sequencer-specific meta event (`FF 7F`) at the start of the file; a player that
does not know it ignores it and plays the plain General MIDI set-up that follows. Layout:
`'X' 'M' device kit reverb-mode reverb-time reverb-level`, then 10 bytes per part
(`channel, device channel or 7F for "not played", flags, program, variation, volume, pan, reverb
send, chorus send, transpose + 64`), `FF`, then pairs `drum note, replacement` (0 = leave out).
Device numbers: 1 OPL2, 2 OPL3, 3 General MIDI / SC-55, 4 MT-32. Once a block is applied the
driver ignores program, bank, volume, pan and effect messages in the file.

Where the instrumentation comes from:

- A full restyle uses the style's choice for each role on each device (`tools/xm/devices.py`,
  table below).
- A supplied arrangement keeps its General MIDI programs on FM and SC-55 and goes through the
  General MIDI to MT-32 table for the MT-32.
- The settings file overrides any of it per device and part:

```json
"targets": {
  "sc55": {"kit": 17, "parts": {"lead": {"program": 81, "bank": 1, "reverb": 70, "chorus": 0, "pan": 64, "volume": 100}}},
  "mt32": {"reverb": [1, 5, 4], "drums": {"83": 54}, "parts": {"pad": {"program": 33}, "comp": {"mute": true}}},
  "opl2": {"parts": {"pad": {"mute": true}}},
  "opl3": {"parts": {"comp": {"wide": 0, "pan": 20}}}
}
```

  Programs are 1-based as in the instrument lists (`"kit"` too); `transpose` is in semitones;
  part names are the ones in the tune's report. MT-32 `reverb` is mode (0 room, 1 hall, 2 plate,
  3 tap delay), time 0-7, level 0-7.

Levels: on the two FM chips every part is measured and the whole tune is matched to the common
loudness on each chip separately (each block has its own volumes). On the SC-55 and MT-32
nothing can be measured here, so each part gets the same level relative to the melody that was
decided for FM, as a channel volume on the General MIDI volume curve, loudest part 112.

In the program the VOLUME and BALANCE knobs act on an FM chip through the card's mixer, on an
SC-55 through GS master volume and master pan, and on an MT-32 through its master volume (it has
no balance). BASS and TREBLE do not reach any of the four. The driver resets the synth when the
device is opened and when it is closed (General MIDI System On and GS reset, or the MT-32
reset), and on every stop, pause or jump sends all-notes-off and reset-controllers on all 16
channels, then applies the block again when playing resumes.

**Not verified on real units.** The SC-55 version can now be heard through a SoundFont stand-in
and the MT-32 version through an emulator if the listener has the ROM files (see "Tune test
page"); neither has been played on real hardware, and the MT-32 version has not been played at all. The byte streams are checked (see Checks); the instrument choices come from the units'
documentation and memory of their sound sets, the SC-55 voice counts and MT-32 partial counts
per note are estimates, and nobody has heard a note of it. The MT-32 preset numbers and the
SC-55 variation numbers used are listed in `devices.py` so they can be checked against a manual.
Four-operator OPL3 voices are not implemented: the driver plays two two-operator voices per
note instead, and there is no four-operator instrument data to use.

Style choices per device (`classic` to `rock`, roles lead / bass / accompaniment / pad /
doubling / bells; FM columns are in the Styles table above):

| Style | Roland SC-55 | Roland MT-32 | Why |
| --- | --- | --- | --- |
| `classic` | lead Flute (74), bass Acoustic Bass (33), comp Harp (47), pad Orchestra (49 var 8), double Celesta (9), bell Tubular Bells (15); Standard kit | lead Flute 1 (73), bass Acou Bass 1 (65), comp Harp 1 (58), pad Str Sect 1 (49), double Celesta 1 (23), bell Tube Bell (103); reverb hall, time 5, level 4 | SC-55: sampled flute, harp, celesta and tubular bells over the Orchestra strings, long hall reverb. MT-32: its Flute, Harp, Celesta and Tube Bell presets over Str Sect 1, hall reverb. |
| `chip` | lead Square (81 var 1), bass Synth Bass 101 (39 var 1), comp Square Wave (81), double Square (81 var 1), bell Tubular Bells (15), glock Glockenspiel (10); Electronic kit | lead SquareWave (48), bass Syn Bass 1 (29), comp SquareWave (48), double SquareWave (48), bell Tube Bell (103), glock Glock (102); reverb room, time 2, level 1 | Kept dry and square on every device: SC-55 Square variation and Synth Bass 101 with the Electronic kit, MT-32 SquareWave and Syn Bass 1, almost no reverb. |
| `16bit` | lead Saw (82 var 1), bass Fingered Bass (34), comp E.Piano 1 (5), pad Synth Strings 1 (51), double Glockenspiel (10), bell Tubular Bells (15); Power kit | lead DoctorSolo (45), bass Elec Bass 1 (67), comp ElecPiano 1 (4), pad Str Sect 2 (50), double Glock (102), bell Tube Bell (103); reverb room, time 3, level 3 | SC-55: Saw lead, electric piano with chorus, fingered bass, Power kit. MT-32: DoctorSolo lead, ElecPiano 1, Elec Bass 1, Str Sect 2. |
| `80s` | lead Synth Brass 1 (63), bass Synth Bass 1 (39), comp E.Piano 2 (6), pad Warm Pad (90), double Glockenspiel (10), bell Tubular Bells (15); Electronic kit | lead Syn Brass 1 (25), bass Syn Bass 1 (29), comp Fantasy (33), pad Soundtrack (37), double Glock (102), bell Tube Bell (103); reverb plate, time 5, level 5 | The MT-32 is the sound of this decade: Syn Brass 1 over Fantasy and Soundtrack with plate reverb. SC-55: synth brass, FM-style E.Piano 2, Warm Pad, Electronic kit. |
| `cny` | lead Fiddle (111), bass Acoustic Bass (33), comp Koto (108), pad Strings (49), double Glockenspiel (10), bell Tubular Bells (15); Standard kit | lead Violin 1 (53), bass Acou Bass 1 (65), comp Koto (106), pad Sho (107), double Glock (102), bell Tube Bell (103); reverb hall, time 4, level 3 | SC-55 has sampled fiddle and koto, wood blocks and a Chinese cymbal. MT-32 has Koto and Sho presets; its rhythm part has no wood block (claves and rim shot stand in). FM: violin and koto patches. |
| `lounge` | lead Vibraphone (12), bass Acoustic Bass (33), comp E.Piano 1 (5), pad Strings (49), double Flute (74), bell Tubular Bells (15); Brush kit | lead Vibe 1 (98), bass Acou Bass 1 (65), comp ElecPiano 2 (5), pad Str Sect 1 (49), double Flute 1 (73), bell Tube Bell (103); reverb hall, time 5, level 4 | A hotel lounge trio, soft and reverberant: SC-55 vibraphone and flute over a Rhodes, upright bass, Strings and the Brush kit. MT-32: Vibe 1 and Flute 1 over ElecPiano 2 and Str Sect 1, hall reverb. |
| `cdchanger` | lead Soprano Sax (65), bass Synth Bass 1 (39), comp E.Piano 2 (6), pad Synth Strings 1 (51), double Pan Flute (76), bell Tubular Bells (15); Electronic kit | lead Sax 1 (79), bass Syn Bass 1 (29), comp ElecPiano 2 (5), pad Str Sect 1 (49), double Pan Pipes (78), bell Tube Bell (103); reverb hall, time 5, level 5 | The disc in the changer: SC-55 Soprano Sax and Pan Flute over E.Piano 2, SynthStrings 1 and Synth Bass 1 with the Electronic kit, long hall reverb. MT-32: Sax 1 and Pan Pipes over ElecPiano 2, Str Sect 1 and Syn Bass 1. |
| `teahouse` | lead Flute (74), bass Acoustic Bass (33), comp Koto (108), pad Strings (49), double Orchestral Harp (47), bell Tubular Bells (15); Standard kit, unused | lead Flute 1 (73), bass Acou Bass 1 (65), comp Koto (106), pad Str Sect 1 (49), double Harp 1 (58), bell Tube Bell (103); reverb hall, time 6, level 4 | Silk and bamboo: SC-55 Flute over Koto and Orchestral Harp with Acoustic Bass, no kit, long hall reverb. MT-32: Flute 1 over Koto and Harp 1, hall reverb. |
| `jazz` | lead Vibraphone (12), bass Acoustic Bass (33), comp Jazz Guitar (27), double Celesta (9), bell Tubular Bells (15); Brush kit | lead Vibe 1 (98), bass Acou Bass 1 (65), comp ElecPiano 2 (5), double Celesta 1 (23), bell Tube Bell (103); reverb room, time 3, level 3 | SC-55: vibraphone, jazz guitar comping, acoustic bass and the Brush kit. MT-32: Vibe 1, ElecPiano 2, Acou Bass 1. |
| `rock` | lead Overdrive Guitar (30), bass Picked Bass (35), comp Distortion Guitar (31), double Glockenspiel (10), bell Tubular Bells (15); Power kit | lead Elec Gtr 2 (63), bass Elec Bass 2 (68), comp Elec Gtr 1 (62), double Glock (102), bell Tube Bell (103); reverb plate, time 3, level 3 | SC-55: overdrive lead over distortion power chords, picked bass, Power kit. MT-32 guitars are thin: Elec Gtr 2 lead, Elec Gtr 1 chords, Elec Bass 2. |

Per tune (generated by `python tools/xm/xmasify.py --table`):

**CANDLELIGHT AND CARPET** (candle, style `lounge`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Vibraphone (12) | Vibraphone (12) | Vibraphone (12), ch 1, vol 112, pan 64, reverb 63, chorus 0 | Vibe 1 (98), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 89, pan 64, reverb 18, chorus 0 | Acou Bass 1 (65), ch 3, vol 89, pan 64 |
| double | Flute (74) | Flute (74), two voices spread left and right | Flute (74), ch 3, vol 71, pan 84, reverb 81, chorus 0 | Flute 1 (73), ch 4, vol 71, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 99, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | E.Piano 1 (5) | E.Piano 1 (5), two voices spread left and right | E.Piano 1 (5), ch 5, vol 67, pan 44, reverb 54, chorus 20 | ElecPiano 2 (5), ch 6, vol 67, pan 44 |
| drums | drums | drums | drums (Brush kit), ch 10, vol 71, pan 64, reverb 45, chorus 0 | drums, ch 10, vol 71, pan 64 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 63, pan 64, reverb 81, chorus 50 | Str Sect 1 (49), ch 7, vol 63, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 19 of 24 voices (est.) | 28 of 32 partials (est.) |

**CARP UNDER THE STONE BRIDGE** (carpstone, style `teahouse`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Flute (74) | Flute (74) | Flute (74), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Flute 2 (74), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 75, pan 64, reverb 20, chorus 0 | Acou Bass 2 (66), ch 3, vol 75, pan 64 |
| double | Harp (47) | Harp (47), two voices spread left and right | Harp (47), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Harp 2 (59), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 71, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 71, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 79, pan 44, reverb 60, chorus 20 | Sho (107), ch 6, vol 79, pan 44 |
| drums / sleigh bells | drums | drums | drums (Standard kit), ch 10, vol 63, pan 52, reverb 60, chorus 10 | drums, ch 10, vol 63, pan 52 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 59, pan 64, reverb 90, chorus 50 | Str Sect 2 (50), ch 7, vol 59, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 31 of 32 partials (est.) |

**THE DIM SUM TROLLEY** (dimsum, style `teahouse`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Flute (74) | Flute (74) | Flute (74), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Flute 2 (74), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 75, pan 64, reverb 20, chorus 0 | Acou Bass 2 (66), ch 3, vol 75, pan 64 |
| double | Harp (47) | Harp (47), two voices spread left and right | Harp (47), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Harp 2 (59), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 71, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 71, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 79, pan 44, reverb 60, chorus 20 | Sho (107), ch 6, vol 79, pan 44 |
| drums / sleigh bells | drums | drums | drums (Standard kit), ch 10, vol 63, pan 52, reverb 60, chorus 10 | drums, ch 10, vol 63, pan 52 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 59, pan 64, reverb 90, chorus 50 | Str Sect 2 (50), ch 7, vol 59, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 31 of 32 partials (est.) |

**THE FLOWER-NAMING SONG** (duihua, style `cny`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Violin (41) | Violin (41) | Fiddle (111), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Violin 1 (53), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 84, pan 64, reverb 20, chorus 0 | Acou Bass 1 (65), ch 3, vol 84, pan 64 |
| double | Glockenspiel (10) | Glockenspiel (10), two voices spread left and right | Glockenspiel (10), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Glock (102), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 71, pan 44, reverb 60, chorus 20 | Koto (106), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Standard kit), ch 10, vol 75, pan 64, reverb 50, chorus 0 | drums, ch 10, vol 75, pan 64 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 56, pan 64, reverb 90, chorus 50 | not played: left out to stay within 32 partials |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 18 of 32 partials (est.) |

**FENGYANG FLOWER DRUM** (fengyang, style `cny`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Violin (41) | Violin (41) | Fiddle (111), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Violin 1 (53), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 84, pan 64, reverb 20, chorus 0 | Acou Bass 1 (65), ch 3, vol 84, pan 64 |
| double | Glockenspiel (10) | Glockenspiel (10), two voices spread left and right | Glockenspiel (10), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Glock (102), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 71, pan 44, reverb 60, chorus 20 | Koto (106), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Standard kit), ch 10, vol 75, pan 64, reverb 50, chorus 0 | drums, ch 10, vol 75, pan 64 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 56, pan 64, reverb 90, chorus 50 | not played: left out to stay within 32 partials |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 16 of 32 partials (est.) |

**FIBRE-OPTIC NIGHTFALL** (fibreoptic, style `cdchanger`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Soprano Sax (65) | Soprano Sax (65) | Soprano Sax (65), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Sax 2 (80), ch 2, vol 112, pan 64 |
| bass | Synth Bass 1 (39) | Synth Bass 1 (39) | Synth Bass 1 (39), ch 2, vol 89, pan 64, reverb 20, chorus 0 | Syn Bass 2 (30), ch 3, vol 89, pan 64 |
| double | Pan Flute (76) | Pan Flute (76), two voices spread left and right | Pan Flute (76), ch 3, vol 67, pan 84, reverb 90, chorus 0 | Sax 1 (79), ch 4, vol 67, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | E.Piano 2 (6) | E.Piano 2 (6), two voices spread left and right | E.Piano 2 (6), ch 5, vol 71, pan 44, reverb 60, chorus 20 | ElecPiano 3 (6), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Electronic kit), ch 10, vol 79, pan 64, reverb 50, chorus 0 | drums, ch 10, vol 79, pan 64 |
| pad | Synth Strings 1 (51) | Synth Strings 1 (51), two voices spread left and right | Synth Strings 1 (51), ch 12, vol 75, pan 64, reverb 90, chorus 50 | Str Sect 1 (49), ch 7, vol 75, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 19 of 24 voices (est.) | 28 of 32 partials (est.) |

**THE SNOW FORTRESS** (fortress, style `16bit`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Saw Wave (82) | Saw Wave (82) | Saw (82 var 1), ch 1, vol 112, pan 64, reverb 56, chorus 0 | DoctorSolo (45), ch 2, vol 112, pan 64 |
| bass | Fingered Bass (34) | Fingered Bass (34) | Fingered Bass (34), ch 2, vol 94, pan 64, reverb 16, chorus 0 | Elec Bass 1 (67), ch 3, vol 94, pan 64 |
| double | Glockenspiel (10) | Glockenspiel (10), two voices spread left and right | Glockenspiel (10), ch 3, vol 71, pan 84, reverb 72, chorus 0 | Glock (102), ch 4, vol 71, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 84, pan 74, reverb 88, chorus 0 | Tube Bell (103), ch 5, vol 84, pan 74 |
| comp | E.Piano 1 (5) | E.Piano 1 (5), two voices spread left and right | E.Piano 1 (5), ch 5, vol 71, pan 44, reverb 48, chorus 20 | ElecPiano 1 (4), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Power kit), ch 10, vol 89, pan 64, reverb 40, chorus 0 | drums, ch 10, vol 89, pan 64 |
| pad | Synth Strings 1 (51) | Synth Strings 1 (51), two voices spread left and right | Synth Strings 1 (51), ch 12, vol 59, pan 64, reverb 72, chorus 50 | Str Sect 2 (50), ch 7, vol 59, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 19 of 24 voices (est.) | 28 of 32 partials (est.) |

**FROSTBYTE ZONE** (frostbyte, style `16bit`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Saw Wave (82) | Saw Wave (82) | Saw (82 var 1), ch 1, vol 112, pan 64, reverb 56, chorus 0 | DoctorSolo (45), ch 2, vol 112, pan 64 |
| bass | Fingered Bass (34) | Fingered Bass (34) | Fingered Bass (34), ch 2, vol 94, pan 64, reverb 16, chorus 0 | Elec Bass 1 (67), ch 3, vol 94, pan 64 |
| double | Glockenspiel (10) | Glockenspiel (10), two voices spread left and right | Glockenspiel (10), ch 3, vol 71, pan 84, reverb 72, chorus 0 | Glock (102), ch 4, vol 71, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 84, pan 74, reverb 88, chorus 0 | Tube Bell (103), ch 5, vol 84, pan 74 |
| comp | E.Piano 1 (5) | E.Piano 1 (5), two voices spread left and right | E.Piano 1 (5), ch 5, vol 71, pan 44, reverb 48, chorus 20 | ElecPiano 1 (4), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Power kit), ch 10, vol 89, pan 64, reverb 40, chorus 0 | drums, ch 10, vol 89, pan 64 |
| pad | Synth Strings 1 (51) | Synth Strings 1 (51), two voices spread left and right | Synth Strings 1 (51), ch 12, vol 59, pan 64, reverb 72, chorus 50 | Str Sect 2 (50), ch 7, vol 59, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 19 of 24 voices (est.) | 28 of 32 partials (est.) |

**THE GOLDEN FISH TANK** (goldfish, style `cdchanger`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Soprano Sax (65) | Soprano Sax (65) | Soprano Sax (65), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Sax 2 (80), ch 2, vol 112, pan 64 |
| bass | Synth Bass 1 (39) | Synth Bass 1 (39) | Synth Bass 1 (39), ch 2, vol 89, pan 64, reverb 20, chorus 0 | Syn Bass 2 (30), ch 3, vol 89, pan 64 |
| double | Pan Flute (76) | Pan Flute (76), two voices spread left and right | Pan Flute (76), ch 3, vol 67, pan 84, reverb 90, chorus 0 | Sax 1 (79), ch 4, vol 67, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | E.Piano 2 (6) | E.Piano 2 (6), two voices spread left and right | E.Piano 2 (6), ch 5, vol 71, pan 44, reverb 60, chorus 20 | ElecPiano 3 (6), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Electronic kit), ch 10, vol 79, pan 64, reverb 50, chorus 0 | drums, ch 10, vol 79, pan 64 |
| pad | Synth Strings 1 (51) | Synth Strings 1 (51), two voices spread left and right | Synth Strings 1 (51), ch 12, vol 75, pan 64, reverb 90, chorus 50 | Str Sect 1 (49), ch 7, vol 75, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 19 of 24 voices (est.) | 28 of 32 partials (est.) |

**JASMINE FLOWER** (jasmine, style `cny`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Violin (41) | Violin (41) | Fiddle (111), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Violin 1 (53), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 84, pan 64, reverb 20, chorus 0 | Acou Bass 1 (65), ch 3, vol 84, pan 64 |
| double | Glockenspiel (10) | Glockenspiel (10), two voices spread left and right | Glockenspiel (10), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Glock (102), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 71, pan 44, reverb 60, chorus 20 | Koto (106), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Standard kit), ch 10, vol 75, pan 64, reverb 50, chorus 0 | drums, ch 10, vol 75, pan 64 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 56, pan 64, reverb 90, chorus 50 | not played: left out to stay within 32 partials |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 16 of 32 partials (est.) |

**THE SECOND POT OF JASMINE** (jasminetea, style `teahouse`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Flute (74) | Flute (74) | Flute (74), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Flute 2 (74), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 75, pan 64, reverb 20, chorus 0 | Acou Bass 2 (66), ch 3, vol 75, pan 64 |
| double | Harp (47) | Harp (47), two voices spread left and right | Harp (47), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Harp 2 (59), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 71, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 71, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 79, pan 44, reverb 60, chorus 20 | Sho (107), ch 6, vol 79, pan 44 |
| drums / sleigh bells | drums | drums | drums (Standard kit), ch 10, vol 63, pan 52, reverb 60, chorus 10 | drums, ch 10, vol 63, pan 52 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 59, pan 64, reverb 90, chorus 50 | Str Sect 2 (50), ch 7, vol 59, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 31 of 32 partials (est.) |

**KANGDING LOVE SONG** (kangding, style `cny`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Violin (41) | Violin (41) | Fiddle (111), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Violin 1 (53), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 84, pan 64, reverb 20, chorus 0 | Acou Bass 1 (65), ch 3, vol 84, pan 64 |
| double | Glockenspiel (10) | Glockenspiel (10), two voices spread left and right | Glockenspiel (10), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Glock (102), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 71, pan 44, reverb 60, chorus 20 | Koto (106), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Standard kit), ch 10, vol 75, pan 64, reverb 50, chorus 0 | drums, ch 10, vol 75, pan 64 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 56, pan 64, reverb 90, chorus 50 | not played: left out to stay within 32 partials |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 18 of 32 partials (est.) |

**PAPER LANTERNS, PLASTIC PLANTS** (lantern, style `cdchanger`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Soprano Sax (65) | Soprano Sax (65) | Soprano Sax (65), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Sax 2 (80), ch 2, vol 112, pan 64 |
| bass | Synth Bass 1 (39) | Synth Bass 1 (39) | Synth Bass 1 (39), ch 2, vol 89, pan 64, reverb 20, chorus 0 | Syn Bass 2 (30), ch 3, vol 89, pan 64 |
| double | Pan Flute (76) | Pan Flute (76), two voices spread left and right | Pan Flute (76), ch 3, vol 67, pan 84, reverb 90, chorus 0 | Sax 1 (79), ch 4, vol 67, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | E.Piano 2 (6) | E.Piano 2 (6), two voices spread left and right | E.Piano 2 (6), ch 5, vol 71, pan 44, reverb 60, chorus 20 | ElecPiano 3 (6), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Electronic kit), ch 10, vol 79, pan 64, reverb 50, chorus 0 | drums, ch 10, vol 79, pan 64 |
| pad | Synth Strings 1 (51) | Synth Strings 1 (51), two voices spread left and right | Synth Strings 1 (51), ch 12, vol 75, pan 64, reverb 90, chorus 50 | Str Sect 1 (49), ch 7, vol 75, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 19 of 24 voices (est.) | 28 of 32 partials (est.) |

**LANTERNS ON THE RIVER** (lanternriver, style `teahouse`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Flute (74) | Flute (74) | Flute (74), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Flute 2 (74), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 75, pan 64, reverb 20, chorus 0 | Acou Bass 2 (66), ch 3, vol 75, pan 64 |
| double | Harp (47) | Harp (47), two voices spread left and right | Harp (47), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Harp 2 (59), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 71, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 71, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 79, pan 44, reverb 60, chorus 20 | Sho (107), ch 6, vol 79, pan 44 |
| drums / sleigh bells | drums | drums | drums (Standard kit), ch 10, vol 63, pan 52, reverb 60, chorus 10 | drums, ch 10, vol 63, pan 52 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 59, pan 64, reverb 90, chorus 50 | Str Sect 2 (50), ch 7, vol 59, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 31 of 32 partials (est.) |

**LASERDISC SUNSET** (laserdisc, style `cdchanger`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Soprano Sax (65) | Soprano Sax (65) | Soprano Sax (65), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Sax 2 (80), ch 2, vol 112, pan 64 |
| bass | Synth Bass 1 (39) | Synth Bass 1 (39) | Synth Bass 1 (39), ch 2, vol 89, pan 64, reverb 20, chorus 0 | Syn Bass 2 (30), ch 3, vol 89, pan 64 |
| double | Pan Flute (76) | Pan Flute (76), two voices spread left and right | Pan Flute (76), ch 3, vol 67, pan 84, reverb 90, chorus 0 | Sax 1 (79), ch 4, vol 67, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | E.Piano 2 (6) | E.Piano 2 (6), two voices spread left and right | E.Piano 2 (6), ch 5, vol 71, pan 44, reverb 60, chorus 20 | ElecPiano 3 (6), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Electronic kit), ch 10, vol 79, pan 64, reverb 50, chorus 0 | drums, ch 10, vol 79, pan 64 |
| pad | Synth Strings 1 (51) | Synth Strings 1 (51), two voices spread left and right | Synth Strings 1 (51), ch 12, vol 75, pan 64, reverb 90, chorus 50 | Str Sect 1 (49), ch 7, vol 75, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 19 of 24 voices (est.) | 28 of 32 partials (est.) |

**THE LAST CUP** (lastcup, style `teahouse`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Flute (74) | Flute (74) | Flute (74), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Flute 2 (74), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 75, pan 64, reverb 20, chorus 0 | Acou Bass 2 (66), ch 3, vol 75, pan 64 |
| double | Harp (47) | Harp (47), two voices spread left and right | Harp (47), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Harp 2 (59), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 71, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 71, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 79, pan 44, reverb 60, chorus 20 | Sho (107), ch 6, vol 79, pan 44 |
| drums / sleigh bells | drums | drums | drums (Standard kit), ch 10, vol 63, pan 52, reverb 60, chorus 10 | drums, ch 10, vol 63, pan 52 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 59, pan 64, reverb 90, chorus 50 | Str Sect 2 (50), ch 7, vol 59, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 31 of 32 partials (est.) |

**LAST ORDERS, LAST SNOW** (lastorders, style `lounge`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Vibraphone (12) | Vibraphone (12) | Vibraphone (12), ch 1, vol 112, pan 64, reverb 63, chorus 0 | Vibe 1 (98), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 89, pan 64, reverb 18, chorus 0 | Acou Bass 1 (65), ch 3, vol 89, pan 64 |
| double | Flute (74) | Flute (74), two voices spread left and right | Flute (74), ch 3, vol 71, pan 84, reverb 81, chorus 0 | Flute 1 (73), ch 4, vol 71, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 99, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | E.Piano 1 (5) | E.Piano 1 (5), two voices spread left and right | E.Piano 1 (5), ch 5, vol 67, pan 44, reverb 54, chorus 20 | ElecPiano 2 (5), ch 6, vol 67, pan 44 |
| drums | drums | drums | drums (Brush kit), ch 10, vol 71, pan 64, reverb 45, chorus 0 | drums, ch 10, vol 71, pan 64 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 63, pan 64, reverb 81, chorus 50 | Str Sect 1 (49), ch 7, vol 63, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 19 of 24 voices (est.) | 28 of 32 partials (est.) |

**DRAGON BOAT SONG** (longchuan, style `cny`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Violin (41) | Violin (41) | Fiddle (111), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Violin 1 (53), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 84, pan 64, reverb 20, chorus 0 | Acou Bass 1 (65), ch 3, vol 84, pan 64 |
| double | Glockenspiel (10) | Glockenspiel (10), two voices spread left and right | Glockenspiel (10), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Glock (102), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 71, pan 44, reverb 60, chorus 20 | Koto (106), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Standard kit), ch 10, vol 75, pan 64, reverb 50, chorus 0 | drums, ch 10, vol 75, pan 64 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 56, pan 64, reverb 90, chorus 50 | not played: left out to stay within 32 partials |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 16 of 32 partials (est.) |

**THE LOTUS POND AT NOON** (lotuspond, style `teahouse`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Flute (74) | Flute (74) | Flute (74), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Flute 2 (74), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 75, pan 64, reverb 20, chorus 0 | Acou Bass 2 (66), ch 3, vol 75, pan 64 |
| double | Harp (47) | Harp (47), two voices spread left and right | Harp (47), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Harp 2 (59), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 71, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 71, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 79, pan 44, reverb 60, chorus 20 | Sho (107), ch 6, vol 79, pan 44 |
| drums / sleigh bells | drums | drums | drums (Standard kit), ch 10, vol 63, pan 52, reverb 60, chorus 10 | drums, ch 10, vol 63, pan 52 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 59, pan 64, reverb 90, chorus 50 | Str Sect 2 (50), ch 7, vol 59, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 31 of 32 partials (est.) |

**RAINY DAY** (luoshui, style `cny`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Violin (41) | Violin (41) | Fiddle (111), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Violin 1 (53), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 84, pan 64, reverb 20, chorus 0 | Acou Bass 1 (65), ch 3, vol 84, pan 64 |
| double | Glockenspiel (10) | Glockenspiel (10), two voices spread left and right | Glockenspiel (10), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Glock (102), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 71, pan 44, reverb 60, chorus 20 | Koto (106), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Standard kit), ch 10, vol 75, pan 64, reverb 50, chorus 0 | drums, ch 10, vol 75, pan 64 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 56, pan 64, reverb 90, chorus 50 | not played: left out to stay within 32 partials |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 18 of 32 partials (est.) |

**THROUGH THE MOON GATE** (moongate, style `teahouse`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Flute (74) | Flute (74) | Flute (74), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Flute 2 (74), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 75, pan 64, reverb 20, chorus 0 | Acou Bass 2 (66), ch 3, vol 75, pan 64 |
| double | Harp (47) | Harp (47), two voices spread left and right | Harp (47), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Harp 2 (59), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 71, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 71, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 79, pan 44, reverb 60, chorus 20 | Sho (107), ch 6, vol 79, pan 44 |
| drums / sleigh bells | drums | drums | drums (Standard kit), ch 10, vol 63, pan 52, reverb 60, chorus 10 | drums, ch 10, vol 63, pan 52 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 59, pan 64, reverb 90, chorus 50 | Str Sect 2 (50), ch 7, vol 59, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 31 of 32 partials (est.) |

**IN THE HALL OF THE MOUNTAIN KING** (mountain_king, style `16bit`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Saw Wave (82) | Saw Wave (82) | Saw (82 var 1), ch 1, vol 112, pan 64, reverb 56, chorus 0 | DoctorSolo (45), ch 2, vol 112, pan 64 |
| bass | Fingered Bass (34) | Fingered Bass (34) | Fingered Bass (34), ch 2, vol 94, pan 64, reverb 16, chorus 0 | Elec Bass 1 (67), ch 3, vol 94, pan 64 |
| double | Glockenspiel (10) | Glockenspiel (10), two voices spread left and right | Glockenspiel (10), ch 3, vol 71, pan 84, reverb 72, chorus 0 | Glock (102), ch 4, vol 71, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 84, pan 74, reverb 88, chorus 0 | Tube Bell (103), ch 5, vol 84, pan 74 |
| comp | E.Piano 1 (5) | E.Piano 1 (5), two voices spread left and right | E.Piano 1 (5), ch 5, vol 71, pan 44, reverb 48, chorus 20 | ElecPiano 1 (4), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Power kit), ch 10, vol 89, pan 64, reverb 40, chorus 0 | drums, ch 10, vol 89, pan 64 |
| pad | Synth Strings 1 (51) | Synth Strings 1 (51), two voices spread left and right | Synth Strings 1 (51), ch 12, vol 59, pan 64, reverb 72, chorus 50 | Str Sect 2 (50), ch 7, vol 59, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 19 of 24 voices (est.) | 28 of 32 partials (est.) |

**STARLIGHT OVERDRIVE** (overdrive, style `16bit`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Saw Wave (82) | Saw Wave (82) | Saw (82 var 1), ch 1, vol 112, pan 64, reverb 56, chorus 0 | DoctorSolo (45), ch 2, vol 112, pan 64 |
| bass | Fingered Bass (34) | Fingered Bass (34) | Fingered Bass (34), ch 2, vol 94, pan 64, reverb 16, chorus 0 | Elec Bass 1 (67), ch 3, vol 94, pan 64 |
| double | Glockenspiel (10) | Glockenspiel (10), two voices spread left and right | Glockenspiel (10), ch 3, vol 71, pan 84, reverb 72, chorus 0 | Glock (102), ch 4, vol 71, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 84, pan 74, reverb 88, chorus 0 | Tube Bell (103), ch 5, vol 84, pan 74 |
| comp | E.Piano 1 (5) | E.Piano 1 (5), two voices spread left and right | E.Piano 1 (5), ch 5, vol 71, pan 44, reverb 48, chorus 20 | ElecPiano 1 (4), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Power kit), ch 10, vol 89, pan 64, reverb 40, chorus 0 | drums, ch 10, vol 89, pan 64 |
| pad | Synth Strings 1 (51) | Synth Strings 1 (51), two voices spread left and right | Synth Strings 1 (51), ch 12, vol 59, pan 64, reverb 72, chorus 50 | Str Sect 2 (50), ch 7, vol 59, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 19 of 24 voices (est.) | 28 of 32 partials (est.) |

**PRAWN COCKTAIL HOUR** (prawn, style `lounge`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Vibraphone (12) | Vibraphone (12) | Vibraphone (12), ch 1, vol 112, pan 64, reverb 63, chorus 0 | Vibe 1 (98), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 89, pan 64, reverb 18, chorus 0 | Acou Bass 1 (65), ch 3, vol 89, pan 64 |
| double | Flute (74) | Flute (74), two voices spread left and right | Flute (74), ch 3, vol 71, pan 84, reverb 81, chorus 0 | Flute 1 (73), ch 4, vol 71, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 99, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | E.Piano 1 (5) | E.Piano 1 (5), two voices spread left and right | E.Piano 1 (5), ch 5, vol 67, pan 44, reverb 54, chorus 20 | ElecPiano 2 (5), ch 6, vol 67, pan 44 |
| drums | drums | drums | drums (Brush kit), ch 10, vol 71, pan 64, reverb 45, chorus 0 | drums, ch 10, vol 71, pan 64 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 63, pan 64, reverb 81, chorus 50 | Str Sect 1 (49), ch 7, vol 63, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 19 of 24 voices (est.) | 28 of 32 partials (est.) |

**RAIN ON THE EAVES** (raineaves, style `teahouse`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Flute (74) | Flute (74) | Flute (74), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Flute 2 (74), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 75, pan 64, reverb 20, chorus 0 | Acou Bass 2 (66), ch 3, vol 75, pan 64 |
| double | Harp (47) | Harp (47), two voices spread left and right | Harp (47), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Harp 2 (59), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 71, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 71, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 79, pan 44, reverb 60, chorus 20 | Sho (107), ch 6, vol 79, pan 44 |
| drums / sleigh bells | drums | drums | drums (Standard kit), ch 10, vol 63, pan 52, reverb 60, chorus 10 | drums, ch 10, vol 63, pan 52 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 59, pan 64, reverb 90, chorus 50 | Str Sect 2 (50), ch 7, vol 59, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 31 of 32 partials (est.) |

**GREEN POMEGRANATE** (shiliu, style `cny`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Violin (41) | Violin (41) | Fiddle (111), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Violin 1 (53), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 84, pan 64, reverb 20, chorus 0 | Acou Bass 1 (65), ch 3, vol 84, pan 64 |
| double | Glockenspiel (10) | Glockenspiel (10), two voices spread left and right | Glockenspiel (10), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Glock (102), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 71, pan 44, reverb 60, chorus 20 | Koto (106), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Standard kit), ch 10, vol 75, pan 64, reverb 50, chorus 0 | drums, ch 10, vol 75, pan 64 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 56, pan 64, reverb 90, chorus 50 | not played: left out to stay within 32 partials |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 16 of 32 partials (est.) |

**SILK AND BAMBOO** (silkbamboo, style `teahouse`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Flute (74) | Flute (74) | Flute (74), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Flute 2 (74), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 75, pan 64, reverb 20, chorus 0 | Acou Bass 2 (66), ch 3, vol 75, pan 64 |
| double | Harp (47) | Harp (47), two voices spread left and right | Harp (47), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Harp 2 (59), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 71, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 71, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 79, pan 44, reverb 60, chorus 20 | Sho (107), ch 6, vol 79, pan 44 |
| drums / sleigh bells | drums | drums | drums (Standard kit), ch 10, vol 63, pan 52, reverb 60, chorus 10 | drums, ch 10, vol 63, pan 52 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 59, pan 64, reverb 90, chorus 50 | Str Sect 2 (50), ch 7, vol 59, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 31 of 32 partials (est.) |

**SLEIGHBELL SPEEDWAY** (speedway, style `16bit`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Saw Wave (82) | Saw Wave (82) | Saw (82 var 1), ch 1, vol 112, pan 64, reverb 56, chorus 0 | DoctorSolo (45), ch 2, vol 112, pan 64 |
| bass | Fingered Bass (34) | Fingered Bass (34) | Fingered Bass (34), ch 2, vol 94, pan 64, reverb 16, chorus 0 | Elec Bass 1 (67), ch 3, vol 94, pan 64 |
| double | Glockenspiel (10) | Glockenspiel (10), two voices spread left and right | Glockenspiel (10), ch 3, vol 71, pan 84, reverb 72, chorus 0 | Glock (102), ch 4, vol 71, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 84, pan 74, reverb 88, chorus 0 | Tube Bell (103), ch 5, vol 84, pan 74 |
| comp | E.Piano 1 (5) | E.Piano 1 (5), two voices spread left and right | E.Piano 1 (5), ch 5, vol 71, pan 44, reverb 48, chorus 20 | ElecPiano 1 (4), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Power kit), ch 10, vol 89, pan 64, reverb 40, chorus 0 | drums, ch 10, vol 89, pan 64 |
| pad | Synth Strings 1 (51) | Synth Strings 1 (51), two voices spread left and right | Synth Strings 1 (51), ch 12, vol 59, pan 64, reverb 72, chorus 50 | Str Sect 2 (50), ch 7, vol 59, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 19 of 24 voices (est.) | 28 of 32 partials (est.) |

**THE TAIHU BOAT** (taihu, style `cny`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Violin (41) | Violin (41) | Fiddle (111), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Violin 1 (53), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 84, pan 64, reverb 20, chorus 0 | Acou Bass 1 (65), ch 3, vol 84, pan 64 |
| double | Glockenspiel (10) | Glockenspiel (10), two voices spread left and right | Glockenspiel (10), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Glock (102), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 71, pan 44, reverb 60, chorus 20 | Koto (106), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Standard kit), ch 10, vol 75, pan 64, reverb 50, chorus 0 | drums, ch 10, vol 75, pan 64 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 56, pan 64, reverb 90, chorus 50 | not played: left out to stay within 32 partials |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 18 of 32 partials (est.) |

**THE TEA HOUSE AT DUSK** (teahouse, style `teahouse`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Flute (74) | Flute (74) | Flute (74), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Flute 2 (74), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 75, pan 64, reverb 20, chorus 0 | Acou Bass 2 (66), ch 3, vol 75, pan 64 |
| double | Harp (47) | Harp (47), two voices spread left and right | Harp (47), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Harp 2 (59), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 71, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 71, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 79, pan 44, reverb 60, chorus 20 | Sho (107), ch 6, vol 79, pan 44 |
| drums / sleigh bells | drums | drums | drums (Standard kit), ch 10, vol 63, pan 52, reverb 60, chorus 10 | drums, ch 10, vol 63, pan 52 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 59, pan 64, reverb 90, chorus 50 | Str Sect 2 (50), ch 7, vol 59, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 31 of 32 partials (est.) |

**THE DESSERT TROLLEY** (trolley, style `lounge`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Vibraphone (12) | Vibraphone (12) | Vibraphone (12), ch 1, vol 112, pan 64, reverb 63, chorus 0 | Vibe 1 (98), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 89, pan 64, reverb 18, chorus 0 | Acou Bass 1 (65), ch 3, vol 89, pan 64 |
| double | Flute (74) | Flute (74), two voices spread left and right | Flute (74), ch 3, vol 71, pan 84, reverb 81, chorus 0 | Flute 1 (73), ch 4, vol 71, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 99, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | E.Piano 1 (5) | E.Piano 1 (5), two voices spread left and right | E.Piano 1 (5), ch 5, vol 67, pan 44, reverb 54, chorus 20 | ElecPiano 2 (5), ch 6, vol 67, pan 44 |
| drums | drums | drums | drums (Brush kit), ch 10, vol 71, pan 64, reverb 45, chorus 0 | drums, ch 10, vol 71, pan 64 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 63, pan 64, reverb 81, chorus 50 | Str Sect 1 (49), ch 7, vol 63, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 19 of 24 voices (est.) | 28 of 32 partials (est.) |

**BLACK VELVET BALLROOM** (velvet, style `lounge`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Vibraphone (12) | Vibraphone (12) | Vibraphone (12), ch 1, vol 112, pan 64, reverb 63, chorus 0 | Vibe 1 (98), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 89, pan 64, reverb 18, chorus 0 | Acou Bass 1 (65), ch 3, vol 89, pan 64 |
| double | Flute (74) | Flute (74), two voices spread left and right | Flute (74), ch 3, vol 71, pan 84, reverb 81, chorus 0 | Flute 1 (73), ch 4, vol 71, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 99, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | E.Piano 1 (5) | E.Piano 1 (5), two voices spread left and right | E.Piano 1 (5), ch 5, vol 67, pan 44, reverb 54, chorus 20 | ElecPiano 2 (5), ch 6, vol 67, pan 44 |
| drums | drums | drums | drums (Brush kit), ch 10, vol 71, pan 64, reverb 45, chorus 0 | drums, ch 10, vol 71, pan 64 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 63, pan 64, reverb 81, chorus 50 | Str Sect 1 (49), ch 7, vol 63, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 19 of 24 voices (est.) | 28 of 32 partials (est.) |

**A TABLE BY THE WINDOW** (window, style `lounge`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Vibraphone (12) | Vibraphone (12) | Vibraphone (12), ch 1, vol 112, pan 64, reverb 63, chorus 0 | Vibe 1 (98), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 89, pan 64, reverb 18, chorus 0 | Acou Bass 1 (65), ch 3, vol 89, pan 64 |
| double | Flute (74) | Flute (74), two voices spread left and right | Flute (74), ch 3, vol 71, pan 84, reverb 81, chorus 0 | Flute 1 (73), ch 4, vol 71, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 99, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | E.Piano 1 (5) | E.Piano 1 (5), two voices spread left and right | E.Piano 1 (5), ch 5, vol 67, pan 44, reverb 54, chorus 20 | ElecPiano 2 (5), ch 6, vol 67, pan 44 |
| drums | drums | drums | drums (Brush kit), ch 10, vol 71, pan 64, reverb 45, chorus 0 | drums, ch 10, vol 71, pan 64 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 63, pan 64, reverb 81, chorus 50 | Str Sect 1 (49), ch 7, vol 63, pan 64 |
| most at once | 14 of 9 notes | 14 of 18 notes | 19 of 24 voices (est.) | 28 of 32 partials (est.) |

**WINTER HARVEST, WITH BELLS** (winter_harvest_xmas, style `16bit`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Square Wave (81) | Square Wave (81) | Square (81 var 1), ch 1, vol 71, pan 64, reverb 56, chorus 0 | SquareWave (48), ch 2, vol 71, pan 64 |
| bass | Synth Bass 1 (39) | Synth Bass 1 (39) | Synth Bass 1 (39), ch 2, vol 100, pan 64, reverb 16, chorus 0 | Syn Bass 1 (29), ch 3, vol 100, pan 64 |
| part5 | Synth Strings 1 (51) | Synth Strings 1 (51), two voices spread left and right | Synth Strings 1 (51), ch 3, vol 89, pan 64, reverb 90, chorus 40 | Str Sect 3 (51), ch 4, vol 89, pan 64 |
| part3 | Harp (47) | Harp (47), two voices spread left and right | Harp (47), ch 4, vol 112, pan 40, reverb 48, chorus 10 | Harp 1 (58), ch 5, vol 112, pan 40 |
| part2 | Flute (74) | Flute (74), two voices spread left and right | Flute (74), ch 5, vol 63, pan 88, reverb 48, chorus 10 | Flute 1 (73), ch 6, vol 63, pan 88 |
| drums | drums | drums | drums (Power kit), ch 10, vol 94, pan 64, reverb 40, chorus 0 | drums, ch 10, vol 94, pan 64 |
| pad | Synth Strings 1 (51) | Synth Strings 1 (51), two voices spread left and right | Synth Strings 1 (51), ch 12, vol 38, pan 64, reverb 72, chorus 50 | Str Sect 2 (50), ch 7, vol 38, pan 64 |
| double | Glockenspiel (10) | Glockenspiel (10), two voices spread left and right | Glockenspiel (10), ch 13, vol 45, pan 84, reverb 72, chorus 0 | Glock (102), ch 8, vol 45, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 14, vol 53, pan 74, reverb 88, chorus 0 | Tube Bell (103), ch 9, vol 53, pan 74 |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 28 of 32 partials (est.) |

**RAGTIME WENCESLAS** (xenterwences, style `jazz`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Vibraphone (12) | Vibraphone (12) | Vibraphone (12), ch 1, vol 112, pan 64, reverb 56, chorus 0 | Vibe 1 (98), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 100, pan 64, reverb 16, chorus 0 | Acou Bass 1 (65), ch 3, vol 100, pan 64 |
| double | Celesta (9) | Celesta (9), two voices spread left and right | Celesta (9), ch 3, vol 63, pan 84, reverb 72, chorus 0 | Celesta 1 (23), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 88, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | E.Piano 1 (5) | E.Piano 1 (5), two voices spread left and right | Jazz Guitar (27), ch 5, vol 67, pan 44, reverb 48, chorus 20 | ElecPiano 2 (5), ch 6, vol 67, pan 44 |
| drums | drums | drums | drums (Brush kit), ch 10, vol 75, pan 64, reverb 40, chorus 0 | drums, ch 10, vol 75, pan 64 |
| most at once | 9 of 9 notes | 9 of 18 notes | 9 of 24 voices (est.) | 18 of 32 partials (est.) |

**THE COWHERD AND THE MAIDEN** (xiaofang, style `cny`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Violin (41) | Violin (41) | Fiddle (111), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Violin 1 (53), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 84, pan 64, reverb 20, chorus 0 | Acou Bass 1 (65), ch 3, vol 84, pan 64 |
| double | Glockenspiel (10) | Glockenspiel (10), two voices spread left and right | Glockenspiel (10), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Glock (102), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 71, pan 44, reverb 60, chorus 20 | Koto (106), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Standard kit), ch 10, vol 75, pan 64, reverb 50, chorus 0 | drums, ch 10, vol 75, pan 64 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 56, pan 64, reverb 90, chorus 50 | not played: left out to stay within 32 partials |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 18 of 32 partials (est.) |

**THE MOUNT YIMENG TUNE** (yimeng, style `cny`)

| Part | AdLib (OPL2) | SB16 (OPL3) | Roland SC-55 | Roland MT-32 |
| --- | --- | --- | --- | --- |
| lead | Violin (41) | Violin (41) | Fiddle (111), ch 1, vol 112, pan 64, reverb 70, chorus 0 | Violin 1 (53), ch 2, vol 112, pan 64 |
| bass | Acoustic Bass (33) | Acoustic Bass (33) | Acoustic Bass (33), ch 2, vol 84, pan 64, reverb 20, chorus 0 | Acou Bass 1 (65), ch 3, vol 84, pan 64 |
| double | Glockenspiel (10) | Glockenspiel (10), two voices spread left and right | Glockenspiel (10), ch 3, vol 63, pan 84, reverb 90, chorus 0 | Glock (102), ch 4, vol 63, pan 84 |
| bell | Tubular Bells (15) | Tubular Bells (15), two voices spread left and right | Tubular Bells (15), ch 4, vol 79, pan 74, reverb 110, chorus 0 | Tube Bell (103), ch 5, vol 79, pan 74 |
| comp | Koto (108) | Koto (108), two voices spread left and right | Koto (108), ch 5, vol 71, pan 44, reverb 60, chorus 20 | Koto (106), ch 6, vol 71, pan 44 |
| drums | drums | drums | drums (Standard kit), ch 10, vol 75, pan 64, reverb 50, chorus 0 | drums, ch 10, vol 75, pan 64 |
| pad | Strings (49) | Strings (49), two voices spread left and right | Strings (49), ch 12, vol 56, pan 64, reverb 90, chorus 50 | not played: left out to stay within 32 partials |
| most at once | 14 of 9 notes | 14 of 18 notes | 20 of 24 voices (est.) | 16 of 32 partials (est.) |

### Tune test page

`docs/tunes.html` (GitHub Pages: `tunes.html` next to the program) plays every tune on each of
the four devices in a browser. It is the place to hear the SC-55 and MT-32 versions, and the
quickest way to compare devices.

```
python tools/xm/build_tunes_page.py                              # docs/tunes.html and docs/tunes/
node tools/xm/web/render_node.mjs TUNE.mid opl2|opl3|sc55 out.raw  # the same engine without a browser
```

How it works: the DOS driver itself (`dos/midiplay.c`) is compiled to WebAssembly with a fake
sound card around it (`tools/xm/web/tune_glue.c`). Its FM port writes go into the Nuked-OPL3 chip
emulator in the same module; the bytes it sends to the MPU-401 port are handed to a synth in the
page (`tools/xm/web/engine.js`). So the page exercises the same code and the same set-up blocks
as the program.

| Device on the page | What makes the sound | Honest limits |
| --- | --- | --- |
| Sound Blaster 16, AdLib | Nuked-OPL3 (LGPL 2.1), 28 KB of WebAssembly | The same emulator the previews and checks use. Loudness of the browser build equals the host render within 0.1 dB |
| Roland SC-55 | SpessaSynth (`spessasynth_core` 4.4.16, Apache-2.0) with the GeneralUser GS SoundFont (32.3 MB, loaded when the device is first chosen) | A stand-in. GeneralUser GS follows the SC-55's program, variation and drum-kit layout and SpessaSynth understands the GS reset, reverb and chorus sends, but the samples are not Roland's. Good for judging instrumentation and balance, not the exact SC-55 sound |
| Roland MT-32 | Munt (`libmt32emu` 2.8.6, LGPL 2.1 or later), 133 KB of WebAssembly | Needs the MT-32's two ROM files. They are Roland's, are not in this repository and must not be added to it: the page asks the visitor for their own copies and keeps them in the browser. **Not tested here**: without ROM files only "choose your ROM files" and the refusal of a wrong file could be checked |

Checked: under Node the FM render of the page's engine matches the host render (loudness
-29.05 against -29.02) and the SoundFont render of the SC-55 version has the same pitch content
as the FM version (0.95 agreement per second; a semitone off gives 0.05). In a browser the page
loaded with no errors and the tune position advanced on Sound Blaster 16, AdLib and SC-55
(SoundFont loaded); switching device carries on from the same place; MT-32 without ROM files
shows the request for them. Nobody has listened to the page's output.

With the SoundFont on the build machine `xmasify.py` also renders each tune's SC-55 version,
matches it to a common loudness (`SC55_TARGET`) by scaling that device's volumes, and writes
`build/preview/fm/<name>_sc55_soundfont.mp3`. Without it the SC-55 levels stay the FM mix.

Third-party files (kept in `build/third_party`, not in git; copies of what the page needs are
written to `docs/tunes/` with their licences and `NOTICE.txt`): Nuked-OPL3 (`opl3.c`, `opl3.h`,
`LICENSE` from github.com/nukeykt/Nuked-OPL3), `spessasynth_core` from npm unpacked to
`spessasynth/package`, `GeneralUser-GS.sf2` and `documentation/LICENSE.txt` from
github.com/mrbumpy409/GeneralUser-GS in `generaluser-gs/`, and the Munt source tree
(github.com/munt/munt) in `munt/munt-master`. The GeneralUser GS licence allows use and bundling;
its author says he cannot be certain where every sample came from.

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
- `src/fm.c` plays the selected tune with the driver on the device chosen in the settings
  (`cfg.music`, `cfg.mpu`; see `docs/SPEC.md`); `src/fm.h` declares `fm_select`.
  `music_fm_title(tape, side, i)` gives the title of the tune in a place, for the liner notes.
- Cost on the floppy: a tune is 5-24 KB of MIDI but packs to about 1-6 KB inside `XMAS.DAT`
  (repeated verses compress well). See `docs/SPEC.md` for bytes free.

### Checks

`python tools/xm/fm_check.py` (packed tunes, with the instrument table the program ships) and
`--all` (every tune). For each tune, on both chips, through the real driver: the file is format 0
and re-reads with the same notes; every program and drum has an instrument; the driver reaches
the end at the right time, starts every note, leaves no voice keyed on, never uses more voices
than the chip has and never clips; an OPL3 refuses or cuts no note; starting from the middle
(what winding does) also ends cleanly and makes sound; the output is silent two seconds after the
end. The same file is then run through the driver's MPU-401 output as a General MIDI / SC-55
device and as an MT-32 against a fake port (`tools/xm/mpucap.c`), once straight through and once
with a stop and a jump in the middle: the device reset is the first and the last thing sent;
Roland checksums are right; the programs on each channel are the planned ones; an MT-32 only
gets channels 2-9 and 10 and rhythm notes it has; every note is switched off; after the stop
every channel that played gets all-notes-off and nothing starts before the jump; notes at once
stay within 24 voices / 32 partials as estimated. Per side: the FM tunes fit in five minutes. `python tools/xm/dos/hosttest.py FILE.mid` still
checks the driver's MIDI-port output, MT-32 mode and the General MIDI controllers.

### What the tools need

Python with numpy, `zig cc`, ffmpeg, and one thing that is deliberately not in the repository:
**Nuked-OPL3** (LGPL 2.1), `opl3.c` and `opl3.h` from `github.com/nukeykt/Nuked-OPL3`, in
`build/third_party/nuked-opl3/`. `tools/xm/fmrender.c` links it with the real driver. The Freedoom
instrument data is in the repository (`freedoom_bank.json`), so the Freedoom download described
under "FM preview" is only needed by the older `opl_preview.py`.

### Tunes on the tapes

Packed.  The carols and the Chinese folk songs are public domain and their melodies and chords
come from the song book (`python tools/xm/carols.py SILENT DECK ...` writes plain source files to
`assets/source/music/midi/src/`); Winter Harvest is the owner's own.  A song with no chord chart
in the book, which is all ten of the Chinese ones, has its chords worked out by `xmasify.py` from
the melody itself ("chords found" in its report), as the program's own `harmonize()` does.  Seven were approved by the
owner on 12 Dec 2026 from the FM previews; nineteen more were added on 13 Dec 2026, when the
owner asked for the planned tunes and the new songs to go on the tapes, five on 14 Dec 2026 with
the Bonus Stage tape, five more the same day with the Restaurant tape's new brief and Ragtime
Wenceslas, and eleven more the same day again with the ten silk-and-bamboo pieces and Paper
Lanterns Plastic Plants.  **The owner has not heard the forty added on those two days.**  The
five Restaurant tunes of 13 Dec were cut from 1:07-1:31 to about 0:35 so that five FM tunes fit
inside the five minutes a side allows; that gave back 23,636 bytes, more than the five new tunes
cost, so the whole pass left the floppy with 19,456 bytes free.

| Tune | Style | Place | MIDI bytes | Length |
| --- | --- | --- | --- | --- |
| SILENT NIGHT | classic | Christmas 2026 A4 | 5,778 | 1:49 |
| DECK the HALLS | chip | 8-bit A2 | 23,749 | 2:06 |
| JINGLE BELLS / KOROBEINIKI | chip | 8-bit B1 | 22,377 | 1:48 |
| Winter Harvest | owner's arrangement, rebalanced | 16-bit A1 | 15,420 | 2:33 |
| CAROL of the BELLS | 16bit | 16-bit B1 | 24,111 | 1:56 |
| DECK the HALLS CAN-CAN | 80s | 80s A5 | 19,601 | 1:52 |
| HARK the HERALD ANGELS SING | 80s | 80s B4 | 18,540 | 2:16 |
| DRAGON BOAT SONG | cny | Chinese New Year A1 | 4,821 | 0:39 |
| THE COWHERD and the MAIDEN | cny | Chinese New Year A2 | 3,876 | 0:31 |
| FENGYANG FLOWER DRUM | cny | Chinese New Year A3 | 4,129 | 0:39 |
| THE FLOWER-NAMING SONG | cny | Chinese New Year A4 | 6,222 | 0:52 |
| GREEN POMEGRANATE | cny | Chinese New Year A5 | 3,990 | 0:44 |
| JASMINE FLOWER | cny | Chinese New Year B1 | 3,699 | 0:42 |
| KANGDING LOVE SONG | cny | Chinese New Year B2 | 3,788 | 0:33 |
| THE TAIHU BOAT | cny | Chinese New Year B3 | 3,556 | 0:55 |
| THE MOUNT YIMENG TUNE | cny | Chinese New Year B4 | 2,674 | 0:32 |
| RAINY DAY | cny | Chinese New Year B5 | 4,643 | 0:48 |
| BLACK VELVET BALLROOM | lounge | Restaurant A1 | 4,697 | 0:45 |
| THE GOLDEN FISH TANK | cdchanger | Restaurant A2 | 5,429 | 0:53 |
| THE TEA HOUSE AT DUSK | teahouse | Restaurant A3 | 3,725 | 1:10 |
| PAPER LANTERNS, PLASTIC PLANTS | cdchanger | Restaurant A4 | 5,449 | 0:48 |
| THE DIM SUM TROLLEY | teahouse | Restaurant A5 | 3,855 | 0:55 |
| FIBRE-OPTIC NIGHTFALL | cdchanger | Restaurant B1 | 5,486 | 0:41 |
| THE SECOND POT of JASMINE | teahouse | Restaurant B2 | 3,821 | 1:05 |
| LASERDISC SUNSET | cdchanger | Restaurant B3 | 5,407 | 0:46 |
| RAIN on the EAVES | teahouse | Restaurant B4 | 3,813 | 1:07 |
| SILK and BAMBOO | teahouse | Restaurant B5 | 2,849 | 0:47 |
| GOD REST ye MERRY GENTLEMEN | jazz | Jazz A2 | 12,352 | 1:55 |
| RAGTIME WENCESLAS | jazz | Jazz B1 | 7,158 | 0:51 |
| JOY to the WORLD (not packed: `approved` false since the Rock tape went to originals) | rock | - | 21,088 | 1:55 |
| GOD REST ye MOUNTAIN KING | rock | Rock B1 | 25,203 | 2:13 |
| SLEIGHBELL SPEEDWAY | 16bit | Bonus Stage A1 | 8,734 | 0:54 |
| STARLIGHT OVERDRIVE | 16bit | Bonus Stage A2 | 8,958 | 0:59 |
| THE SNOW FORTRESS | 16bit | Bonus Stage A3 | 8,952 | 1:01 |
| FROSTBYTE ZONE | 16bit | Bonus Stage A4 | 8,569 | 0:56 |
| WINTER HARVEST, with BELLS | owner's arrangement, Christmas layer | Bonus Stage B1 | 20,328 | 2:37 |
| IN the HALL of the MOUNTAIN KING | 16bit | Bonus Stage B5 | 3,813 | 0:20 |
| THE DESSERT TROLLEY | lounge | Tea and Tinsel A1 | 4,707 | 0:34 |
| CARP under the STONE BRIDGE | teahouse | Tea and Tinsel A2 | 3,651 | 1:18 |
| CANDLELIGHT and CARPET | lounge | Tea and Tinsel A3 | 5,940 | 0:49 |
| THE LAST CUP | teahouse | Tea and Tinsel A4 | 3,724 | 1:14 |
| LAST ORDERS, LAST SNOW | lounge | Tea and Tinsel A5 | 4,626 | 0:39 |
| THE LOTUS POND AT NOON | teahouse | Tea and Tinsel B1 | 3,590 | 1:20 |
| PRAWN COCKTAIL HOUR | lounge | Tea and Tinsel B2 | 4,635 | 0:32 |
| THROUGH the MOON GATE | teahouse | Tea and Tinsel B3 | 3,677 | 1:05 |
| A TABLE by the WINDOW | lounge | Tea and Tinsel B4 | 4,729 | 0:36 |
| LANTERNS on the RIVER | teahouse | Tea and Tinsel B5 | 3,813 | 0:58 |

Carol of the Bells sits on side B of the 16-bit tape, not next to Winter Harvest on side A as
first previewed: the two together (4 min 40 s) would leave no room for the side's other three
songs within five minutes. `fm_table.py` refuses such a side, and that rule decided several
other places: Jingle Bells / Korobeiniki went to 8-bit B1 rather than next to Deck the Halls on
A, Deck the Halls Can-Can to 80s A5 rather than beside Hark the Herald on B, and God Rest Ye
Mountain King to Rock B1 rather than beside Joy to the World on A. In the Hall of the Mountain
King had no place at all until it was trimmed to 1:05 (`"max_seconds": 72`); on 14 Dec 2026 it
left the 16-bit tape with the song (a Christmas-titled tape shows only Christmas titles) and
moved to Bonus Stage B5, where the song is, and had to come down again to 21 seconds
(`"max_seconds": 33`) to fit beside Winter Harvest with Bells.  That is one verse: the piece is
eight bars and repeats, so it reads as a short closer rather than a cut-off tune, but it is the
shortest FM tune we have.

The same rule put **Ragtime Wenceslas** on Jazz B1: The Entertainer is not a Christmas song, so
it is only heard carrying one.

The **two Restaurant tapes** are the one place the five-minute rule has not pinched: all twenty
places have an FM tune and all four sides fit. Silk-and-bamboo music is sparse - a single flute
line, a plucked figure and one bass note a bar - so each tune packs to about 3.7 KB where a
full-band one of the same length packs to 20 KB and more. The style has no drum part at all,
which is most of the difference.

It did decide which side each piece goes on, though. The slow ones cannot be shortened: The
Lotus Pond at Noon is sixteen bars at 58 bpm, so one verse with an introduction and an ending
is already 1:21, and `max_seconds` below that changes nothing. Putting it and The Last Cup on
one side came to 5:24. Tea and Tinsel's two sides were dealt again to balance them - about 2:54
each, two slow pieces on one side and three on the other - rather than any tune being cut.

The same rule is why **Sleighbell Speedway, Starlight Overdrive, The Snow Fortress and Frostbyte
Zone had no FM version** until 14 Dec 2026: both sides of the 16-bit tape are full (Winter
Harvest 2:34 on A, Carol of the Bells and Mountain King on B), and an FM tune short enough to
fit beside them would be an introduction and one verse with none of the build-up the style is
for. Asked to choose, the owner said to put them on new cassettes rather than take anything off
the 16-bit tape, so they open side A of **Bonus Stage**, the tenth tape, in the same 16-bit
style. There each gets 55 to 62 seconds, which is two verses and a build: four FM tunes and one
synth song come to 4 min 43 s of the five. The Snow Fortress is the odd one at 1:02 - at 60
seconds it was cut back to a single verse, and the side had the room. The four songs still play
on the 16-bit tape too, on the synth, exactly as before.

Side B of Bonus Stage opens with **Winter Harvest with the Christmas layer**, which had been a
preview with nowhere to go: it and the plain one both wanted 16-bit A1 and the five-minute rule
allows only one of the two. It keeps its own asset name (`fm_wh_bells`, since the plain one
already owns `fm_winter_harve`) and is titled WINTER HARVEST, WITH BELLS so the liner card tells
them apart. It is the busiest tune we have on an OPL2: 315 of its 2,601 notes are dropped for
want of a ninth voice, where the plain one drops 3 and Carol of the Bells 233. On an OPL3 it
drops none.

The other new songs all have an FM version too: the ten Chinese folk songs fill both sides of the
Chinese New Year tape, and the five lounge originals take every new place on the Restaurant
tape. Nothing in the song book is now finished and unplaced.

All ten Chinese tunes were replaced on 14 Dec 2026. The first set was written out by ear and the
owner's verdict was that they were all the same song; they shared ten times as many four-note
figures as the carols do. The second set was written from recorded sources, with the owner's
leave, and now matches the carols' own figure-sharing (mean 0.02, worst 0.14, against 0.02 and
0.17). Five of the old titles went with them - Golden Snake Dance, Thunder in a Drought, Purple
Bamboo Melody, The General's Command and Colourful Clouds Chasing the Moon - because no source
for those could be reached; five more traditional folk songs took their places. Nothing fetched
was kept: the melodies are written out in our own notation and the sources are outside the tree.

Xin Nian Hao was approved on 12 Dec 2026 and withdrawn the same day (too sleepy; its melody is
Oh My Darling, Clementine). Its settings file and source MIDI were deleted on 13 Dec 2026.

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

- On the MIDI port, for a file without set-up blocks, every channel message goes through
  untouched (programs, controllers, pitch bend, notes), so any General MIDI device plays the
  file as written. The tape tunes carry blocks; see "Four output devices".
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

## SNES music to modules: `spc2mod`

`tools/xm/spc2mod.c` turns an SNES music dump (`.spc`) into a `.mod` the tape deck's module
player (`src/modplay.c`) plays.

    zig cc -O2 tools/xm/spc2mod.c -o build/spc2mod.exe
    build/spc2mod song.spc song.mod [--secs N] [--period N] [--row MS] [-v]
    python tools/xm/spc2mod_test.py

**The input is `.spc`, not `.smc`.** An `.smc` (or `.sfc`) file is a whole cartridge. A song is
not a file inside it: it is whatever the game's sound driver is playing at that moment. An `.spc`
is a snapshot of the SNES sound unit taken while one song starts (64 KB of memory and the chip's
registers). Emulators save them, and sets exist for most games (`.rsn` is a RAR archive of
`.spc` files). Given an `.smc` the tool says so and stops.

**How it works.** Every game's song data is in its own format, so the tool does not read it. It
runs the snapshot: a SPC700 processor core executes the game's driver with its three timers, and
every write to the sound chip is followed (key on, key off, pitch, volume, envelope, sample).
What the chip was told to play is written out as tracker rows:

| In the SNES | In the module |
| --- | --- |
| BRR samples | decoded, resampled per sample so its notes sit near period 300 (`--period`), 8 bit; a short wave loop keeps at least 8 samples |
| key on | a note with a raw period (the deck's player and OpenMPT take any period) |
| ADSR and GAIN envelopes, voice volume | simulated at the chip's rates, sampled once a row, written as volume commands |
| glides and bends over a third of a semitone | tone-portamento rows |
| tempo | the largest grid all key-ons sit on is found, then cut into rows of 35 ms or less; no grid: 20 ms rows (`--row`) |
| stereo | each voice goes to a left or a right channel, whichever it leans to |
| noise voices | a looped noise sample at the chip's noise rate |
| up to 8 voices | 4, 6 or 8 channels (`M.K.`, `6CHN`, `8CHN`); repeated patterns are stored once |

Not carried over: echo, pitch modulation, vibrato under a third of a semitone, more than 31
samples, anything past 8192 rows.

**What is checked.** `spc2mod_test.py` builds a dump by hand (a BRR sine and about 150 bytes of
driver code playing a five-note tune and a decaying voice every 300 ms) and reads the module
back: 30 of 30 notes, 300 ms apart to the row, worst pitch error 3.4 cents, the decay written
as ten falling volume steps, key-off silencing the held voice. Played through `modplay.c` the
five pitches measure within 3.4 cents of the driver's.

**Real dumps (2026-12-14).** Twenty-five `.spc` files the owner supplied, from seven games and
at least four different sound drivers (Super Mario World, Super Mario Kart, Super Metroid,
Street Fighter II, Ganbare Goemon, Sim City, Air Management), all ran to the end with no
unhandled instruction and all play in `modplay.c`. Measured, not heard: for nearly every sample
the notes sit on a semitone grid (0.90-1.00 on a scale where random pitches score about 0), and
eleven of the songs have key-ons on a regular grid, which garbage would not. Packed the way the
floppy packs them they run from 1.2 KB (Invincible, 9 s) to 43 KB (Norfair, 133 s); nine are
under 10 KB. They come out 5-15 dB quieter than downloaded modules; the loudness column of
`gift/tunes.txt` makes that up.

The owner listened to previews of all twenty-five the same day and said they sound right.

**What is not.** The test uses about forty of the processor's 256 instructions; the real dumps
are what exercise the rest, and other games' drivers may still turn something up. The instruction set is written from the processor's
documentation and its cycle counts are approximate (timing comes from the timers, so tempo does
not depend on them). An instruction it does not know stops the run with its number and address.
A real `.spc` is the real test. Drivers that wait on the main processor for every note will play
nothing from a snapshot.

**Rights.** The music in an `.spc` is the game publisher's. Converted modules are for the
owner's own floppy (`gift/`), like the other modules, and stay out of the web pages.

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
