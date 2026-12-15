"""What each output device is, for the tune pipeline: names, limits, and which instrument
plays each role of each tape style on each device.

Four targets (the number is the driver's device number, used in the tune file's set-up blocks):
  1 opl2  AdLib and other OPL2 cards: 9 two-operator FM voices, mono
  2 opl3  Sound Blaster 16 and other OPL3 cards: 18 voices, a second voice per instrument, stereo
  3 sc55  Roland SC-55 or any General MIDI synth on the MPU-401 port: 24 voices, 16 parts,
          sampled instruments, reverb and chorus sends, variation tones, several drum kits
  4 mt32  Roland MT-32 on the MPU-401 port: 8 parts on channels 2-9 plus rhythm on 10,
          32 partials, its own 128 presets, one reverb for the whole unit

Programs are 0-based here and 1-based in settings files and reports.
There is no SC-55 or MT-32 (or emulator of either) on the build machine: every choice for those
two is made from their documentation and has not been heard.
"""

TARGETS = ("opl2", "opl3", "sc55", "mt32")
DEVICE = {"opl2": 1, "opl3": 2, "sc55": 3, "mt32": 4}
LABEL = {"opl2": "AdLib (OPL2)", "opl3": "SB16 (OPL3)", "sc55": "Roland SC-55", "mt32": "Roland MT-32"}

GM = """Piano 1|Piano 2|Piano 3|Honky-tonk|E.Piano 1|E.Piano 2|Harpsichord|Clavi|Celesta|Glockenspiel|Music Box|Vibraphone|
Marimba|Xylophone|Tubular Bells|Santur|Organ 1|Organ 2|Organ 3|Church Organ|Reed Organ|Accordion|Harmonica|Bandoneon|
Nylon Guitar|Steel Guitar|Jazz Guitar|Clean Guitar|Muted Guitar|Overdrive Guitar|Distortion Guitar|Guitar Harmonics|
Acoustic Bass|Fingered Bass|Picked Bass|Fretless Bass|Slap Bass 1|Slap Bass 2|Synth Bass 1|Synth Bass 2|Violin|Viola|Cello|
Contrabass|Tremolo Strings|Pizzicato|Harp|Timpani|Strings|Slow Strings|Synth Strings 1|Synth Strings 2|Choir Aahs|Voice Oohs|
Synth Vox|Orchestra Hit|Trumpet|Trombone|Tuba|Muted Trumpet|French Horn|Brass|Synth Brass 1|Synth Brass 2|Soprano Sax|Alto Sax|
Tenor Sax|Baritone Sax|Oboe|English Horn|Bassoon|Clarinet|Piccolo|Flute|Recorder|Pan Flute|Bottle Blow|Shakuhachi|Whistle|
Ocarina|Square Wave|Saw Wave|Synth Calliope|Chiffer Lead|Charang|Solo Vox|5th Saw|Bass & Lead|Fantasia|Warm Pad|Polysynth|
Space Voice|Bowed Glass|Metal Pad|Halo Pad|Sweep Pad|Ice Rain|Soundtrack|Crystal|Atmosphere|Brightness|Goblin|Echo Drops|
Star Theme|Sitar|Banjo|Shamisen|Koto|Kalimba|Bagpipe|Fiddle|Shanai|Tinkle Bell|Agogo|Steel Drums|Woodblock|Taiko|Melodic Tom|
Synth Drum|Reverse Cymbal|Fret Noise|Breath Noise|Seashore|Bird|Telephone|Helicopter|Applause|Gunshot""".replace("\n", "").split("|")

MT32 = """AcouPiano 1|AcouPiano 2|AcouPiano 3|ElecPiano 1|ElecPiano 2|ElecPiano 3|ElecPiano 4|Honkytonk|Elec Org 1|Elec Org 2|
Elec Org 3|Elec Org 4|Pipe Org 1|Pipe Org 2|Pipe Org 3|Accordion|Harpsi 1|Harpsi 2|Harpsi 3|Clavi 1|Clavi 2|Clavi 3|Celesta 1|
Celesta 2|Syn Brass 1|Syn Brass 2|Syn Brass 3|Syn Brass 4|Syn Bass 1|Syn Bass 2|Syn Bass 3|Syn Bass 4|Fantasy|Harmo Pan|Chorale|
Glasses|Soundtrack|Atmosphere|Warm Bell|Funny Vox|Echo Bell|Ice Rain|Oboe 2001|Echo Pan|DoctorSolo|Schooldaze|Bellsinger|
SquareWave|Str Sect 1|Str Sect 2|Str Sect 3|Pizzicato|Violin 1|Violin 2|Cello 1|Cello 2|Contrabass|Harp 1|Harp 2|Guitar 1|
Guitar 2|Elec Gtr 1|Elec Gtr 2|Sitar|Acou Bass 1|Acou Bass 2|Elec Bass 1|Elec Bass 2|Slap Bass 1|Slap Bass 2|Fretless 1|
Fretless 2|Flute 1|Flute 2|Piccolo 1|Piccolo 2|Recorder|Pan Pipes|Sax 1|Sax 2|Sax 3|Sax 4|Clarinet 1|Clarinet 2|Oboe|Engl Horn|
Bassoon|Harmonica|Trumpet 1|Trumpet 2|Trombone 1|Trombone 2|Fr Horn 1|Fr Horn 2|Tuba|Brs Sect 1|Brs Sect 2|Vibe 1|Vibe 2|
Syn Mallet|Windbell|Glock|Tube Bell|Xylophone|Marimba|Koto|Sho|Shakuhachi|Whistle 1|Whistle 2|Bottleblow|Breathpipe|Timpani|
Melodic Tom|Deep Snare|Elec Perc 1|Elec Perc 2|Taiko|Taiko Rim|Cymbal|Castanets|Triangle|Orche Hit|Telephone|Bird Tweet|
One Note Jam|Water Bells|Jungle Tune""".replace("\n", "").split("|")
assert len(GM) == 128 and len(MT32) == 128

SC55_VARIATION = {(14, 8): "Church Bell", (14, 9): "Carillon", (48, 8): "Orchestra", (50, 8): "Syn.Strings 3",
                  (80, 1): "Square", (80, 8): "Sine Wave", (81, 1): "Saw", (81, 8): "Doctor Solo", (38, 1): "Synth Bass 101"}
SC55_KITS = {0: "Standard", 8: "Room", 16: "Power", 24: "Electronic", 25: "TR-808", 32: "Jazz", 40: "Brush", 48: "Orchestra"}
SC55_VOICES = 24
SC55_TWO_VOICE = {48, 49, 50, 51, 52, 88, 89, 94, 97}     # tones assumed to use two voices a note (estimate, not from a unit)

MT32_PARTIALS = 32
MT32_COST = {32: 4, 36: 4, 34: 4, 37: 4, 48: 2, 49: 2, 50: 3, 106: 3, 24: 2, 44: 2}   # assumed partials per note; others 2
# what the MT-32's rhythm part has (notes); anything else is remapped or dropped
MT32_RHYTHM = {35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 54, 56, 60, 61, 62, 63, 64, 65, 66, 67, 68,
               69, 70, 71, 72, 73, 75}
# General MIDI drum -> MT-32 rhythm note.  No sleigh bell there: the tambourine's jingles are the nearest thing.
MT32_DRUMS = {83: 54, 52: 49, 55: 49, 57: 49, 53: 51, 59: 51, 76: 75, 77: 37, 81: 54, 80: 54, 44: 42, 82: 70, 58: 73, 74: 73}
SC55_DRUMS = {}                                           # the SC-55 kits have every General MIDI drum and the jingle bell (83)

# General MIDI program -> closest MT-32 preset, for supplied arrangements (the driver has the same table for files without blocks)
GM_TO_MT32 = [0, 1, 2, 7, 3, 4, 16, 19, 22, 101, 100, 97, 104, 103, 102, 105,
              8, 9, 10, 12, 14, 15, 87, 15, 59, 60, 61, 62, 62, 62, 62, 62,
              64, 66, 66, 70, 68, 69, 28, 29, 52, 53, 54, 56, 48, 51, 57, 112,
              48, 49, 50, 50, 34, 34, 34, 122, 88, 90, 94, 89, 92, 95, 24, 25,
              78, 79, 80, 81, 84, 85, 86, 82, 74, 72, 76, 77, 110, 107, 108, 76,
              47, 44, 46, 32, 33, 35, 44, 30, 32, 37, 34, 36, 32, 37, 38, 36,
              41, 36, 39, 37, 40, 38, 33, 32, 63, 105, 105, 105, 85, 88, 53, 85,
              100, 121, 103, 104, 117, 113, 116, 119, 124, 111, 124, 124, 123, 124, 124, 124]

# effect sends on an SC-55 by role: (reverb, chorus), and where each role sits (pan 0 left .. 127 right)
SC55_SENDS = dict(lead=(70, 0), bass=(20, 0), comp=(60, 20), pad=(90, 50), double=(90, 0), glock=(90, 0), bell=(110, 0),
                  drums=(50, 0), source=(60, 10))
PAN = dict(lead=64, bass=64, comp=44, pad=64, double=84, glock=84, bell=74, drums=64)

# Per style and role: the SC-55 tone (program, variation) and the MT-32 preset, each with the reason.
# The FM chips use the style's own programs (xmasify.STYLES).  kit: SC-55 drum kit; reverb: MT-32 mode, time, level.
STYLE = {
    "classic": dict(kit=0, dry=1.0, reverb=(1, 5, 4), why="SC-55: sampled flute, harp, celesta and tubular bells over the Orchestra strings, long hall reverb. "
                    "MT-32: its Flute, Harp, Celesta and Tube Bell presets over Str Sect 1, hall reverb.",
                    sc55=dict(lead=(73, 0), bass=(32, 0), comp=(46, 0), pad=(48, 8), double=(8, 0), bell=(14, 0)),
                    mt32=dict(lead=72, bass=64, comp=57, pad=48, double=22, bell=102)),
    "chip": dict(kit=24, dry=0.3, reverb=(0, 2, 1), why="Kept dry and square on every device: SC-55 Square variation and Synth Bass 101 with the Electronic kit, "
                 "MT-32 SquareWave and Syn Bass 1, almost no reverb.",
                 sc55=dict(lead=(80, 1), bass=(38, 1), comp=(80, 0), double=(80, 1), bell=(14, 0), glock=(9, 0)),
                 mt32=dict(lead=47, bass=28, comp=47, double=47, bell=102, glock=101)),
    "16bit": dict(kit=16, dry=0.8, reverb=(0, 3, 3), why="SC-55: Saw lead, electric piano with chorus, fingered bass, Power kit. "
                  "MT-32: DoctorSolo lead, ElecPiano 1, Elec Bass 1, Str Sect 2.",
                  sc55=dict(lead=(81, 1), bass=(33, 0), comp=(4, 0), pad=(50, 0), double=(9, 0), bell=(14, 0)),
                  mt32=dict(lead=44, bass=66, comp=3, pad=49, double=101, bell=102)),
    "80s": dict(kit=24, dry=1.0, reverb=(2, 5, 5), why="The MT-32 is the sound of this decade: Syn Brass 1 over Fantasy and Soundtrack with plate reverb. "
                "SC-55: synth brass, FM-style E.Piano 2, Warm Pad, Electronic kit.",
                sc55=dict(lead=(62, 0), bass=(38, 0), comp=(5, 0), pad=(89, 0), double=(9, 0), bell=(14, 0)),
                mt32=dict(lead=24, bass=28, comp=32, pad=36, double=101, bell=102)),
    "cny": dict(kit=0, dry=1.0, reverb=(1, 4, 3), why="SC-55 has sampled fiddle and koto, wood blocks and a Chinese cymbal. MT-32 has Koto and Sho presets; "
                "its rhythm part has no wood block (claves and rim shot stand in). FM: violin and koto patches.",
                sc55=dict(lead=(110, 0), bass=(32, 0), comp=(107, 0), pad=(48, 0), double=(9, 0), bell=(14, 0)),
                mt32=dict(lead=52, bass=64, comp=105, pad=106, double=101, bell=102)),
    "jazz": dict(kit=40, dry=0.8, reverb=(0, 3, 3), why="SC-55: vibraphone, jazz guitar comping, acoustic bass and the Brush kit. MT-32: Vibe 1, ElecPiano 2, Acou Bass 1.",
                 sc55=dict(lead=(11, 0), bass=(32, 0), comp=(26, 0), double=(8, 0), bell=(14, 0)),
                 mt32=dict(lead=97, bass=64, comp=4, double=22, bell=102)),
    "lounge": dict(kit=40, dry=0.9, reverb=(1, 5, 4), why="A hotel lounge trio, soft and reverberant: SC-55 vibraphone and flute over a Rhodes, "
                   "upright bass, Strings and the Brush kit. MT-32: Vibe 1 and Flute 1 over ElecPiano 2 and Str Sect 1, hall reverb.",
                   sc55=dict(lead=(11, 0), bass=(32, 0), comp=(4, 0), pad=(48, 0), double=(73, 0), bell=(14, 0)),
                   mt32=dict(lead=97, bass=64, comp=4, pad=48, double=72, bell=102)),
    "cdchanger": dict(kit=24, dry=1.0, reverb=(1, 5, 5), why="The disc in the changer: SC-55 Soprano Sax and Pan Flute over E.Piano 2, SynthStrings 1 "
                      "and Synth Bass 1 with the Electronic kit, long hall reverb. MT-32: Sax 1 and Pan Pipes over ElecPiano 2, Str Sect 1 and Syn Bass 1.",
                      sc55=dict(lead=(64, 0), bass=(38, 0), comp=(5, 0), pad=(50, 0), double=(75, 0), bell=(14, 0)),
                      mt32=dict(lead=79, bass=29, comp=5, pad=48, double=78, bell=102)),
    "teahouse": dict(kit=0, dry=1.0, reverb=(1, 6, 4), why="Silk and bamboo: SC-55 Flute over Koto and Orchestral Harp with Acoustic Bass, no kit, long hall reverb. "
                     "MT-32: Flute 1 over Koto and Harp 1, hall reverb.",
                     sc55=dict(lead=(73, 0), bass=(32, 0), comp=(107, 0), pad=(48, 0), double=(46, 0), bell=(14, 0)),
                     mt32=dict(lead=73, bass=65, comp=106, pad=49, double=58, bell=102)),
    "rock": dict(kit=16, dry=0.7, reverb=(2, 3, 3), why="SC-55: overdrive lead over distortion power chords, picked bass, Power kit. "
                 "MT-32 guitars are thin: Elec Gtr 2 lead, Elec Gtr 1 chords, Elec Bass 2.",
                 sc55=dict(lead=(29, 0), bass=(34, 0), comp=(30, 0), double=(9, 0), bell=(14, 0)),
                 mt32=dict(lead=62, bass=67, comp=61, double=101, bell=102)),
}


def name(target, prog, bank=0):
    """Readable instrument name on a target (prog 0-based)."""
    if target == "mt32":
        return "%s (%d)" % (MT32[prog], prog + 1)
    if target == "sc55":
        v = SC55_VARIATION.get((prog, bank))
        return "%s (%d%s)" % (v or GM[prog], prog + 1, " var %d" % bank if bank else "")
    return "%s (%d)" % (GM[prog], prog + 1)
