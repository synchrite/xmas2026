"""The FM instrument set for the DOS MIDI driver: the Freedoom General MIDI set
(tools/xm/freedoom_bank.json, BSD 3-clause, notice inside) plus the project's own
instruments, written here in readable form.

Every instrument has a two-operator voice (v1) that is all an OPL2 plays, and may
have a second voice (v2) that an OPL3 adds when it has a voice to spare.

id: General MIDI program 0..127, or 128 + drum note.  The driver sounds one octave
above the standard mapping (the Freedoom convention), so off1/off2 are normally -12.
"""
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))


def op(mult, tl, ar, dr, sl, rr, wave=0, sustain=0, ksr=0, ksl=0, am=0, vib=0):
    """One operator.  tl: 0 loudest .. 63; ar/dr/rr: 0 slowest .. 15; sl: 0 (no drop) .. 15;
    sustain=1 holds at sl while the key is down, 0 keeps decaying at rr (struck sounds)."""
    return dict(r20=(am << 7) | (vib << 6) | (sustain << 5) | (ksr << 4) | mult,
                r40=(ksl << 6) | tl, r60=(ar << 4) | dr, r80=(sl << 4) | rr, wave=wave)


def voice(mod, car, fb=0, additive=0):
    return [mod["r20"], car["r20"], mod["r40"], car["r40"], mod["r60"], car["r60"],
            mod["r80"], car["r80"], mod["wave"], car["wave"], (fb << 1) | additive]


def ins(ident, v1, v2=None, off1=-12, off2=-12, tune=0, note=0, name=""):
    return dict(id=ident, note=note, off1=off1, off2=off2, tune=tune, v1=v1, v2=v2, name=name, own=True)


# ---------------------------------------------------------------- the project's own instruments
# Designed by measurement (tools/xm/bank_check.py): level, attack, ring time, brightness, pitch.
# Nobody has heard them on a real card; the owner's ears decide.  Glockenspiel, celesta, tubular
# bells, strings, choir, brass, organ and basses stay Freedoom's: they were tuned by ear, measure
# sensibly (see docs/XM_TUNES.md) and first attempts of our own measured worse (too short a ring).

XMAS = [
    # Sleigh bells (GS / GM2 drum 83, "jingle bell"; the Freedoom kit stops at 81): a burst of high,
    # inharmonic partials.  Measured: centred near 8 kHz, 20 dB down after 155 ms.  The second
    # voice (OPL3) is another cluster a minor third lower, so the jingle is denser.
    ins(128 + 83, voice(op(7, 6, 15, 6, 15, 6), op(3, 0, 15, 6, 15, 6), fb=6),
        voice(op(11, 8, 15, 6, 15, 6), op(4, 4, 15, 6, 15, 6), fb=5),
        off1=-12, off2=-15, tune=0, note=96, name="sleigh bells"),
    # Square lead (GM 81).  Freedoom's is 10-14 dB quieter than every other instrument in the set
    # (measured), which buried the melody of Winter Harvest.  This one is a soft pulse wave with
    # the chip's vibrato: odd harmonics only (third -10 dB, fifth -7 dB, seventh -20 dB), as loud
    # as the others.  Second voice: the same, slightly detuned and quieter.
    ins(80, voice(op(2, 31, 15, 0, 0, 5, sustain=1), op(1, 0, 15, 1, 1, 7, sustain=1, vib=1), fb=0),
        voice(op(2, 35, 15, 0, 0, 5, sustain=1), op(1, 6, 15, 1, 1, 7, sustain=1, vib=1), fb=0),
        off1=-12, off2=-12, tune=6, name="square lead"),
]


def freedoom():
    d = json.load(open(os.path.join(HERE, "freedoom_bank.json"), encoding="utf-8"))
    return {r["id"]: dict(r, own=False, name="") for r in d["instruments"]}


def bank(own=True):
    """id -> instrument: Freedoom's set with the project's own on top."""
    b = freedoom()
    if own:
        for x in XMAS:
            b[x["id"]] = x
    return b
