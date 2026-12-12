"""Minimal Standard MIDI File reader (format 0/1), no dependencies.

read(path) -> Midi with:
  .division   ticks per quarter note
  .tempos     [(tick, microseconds_per_quarter)]
  .timesigs   [(tick, numerator, denominator)]
  .notes      [Note(start, end, pitch, vel, chan, track)]  (ticks)
  .names      {track index: name}
  .programs   {(track, chan): program}
  .controls   {(chan, controller): last value}
"""
import struct
from collections import namedtuple

Note = namedtuple("Note", "start end pitch vel chan track")


class Midi:
    def __init__(self):
        self.division = 480
        self.tempos = []
        self.timesigs = []
        self.notes = []
        self.names = {}
        self.programs = {}
        self.controls = {}

    def seconds(self, tick):
        """Tick -> seconds, following the tempo map."""
        t, last, us = 0.0, 0, 500000
        for tk, u in self.tempos:
            if tk >= tick:
                break
            t += (tk - last) * us / 1e6 / self.division
            last, us = tk, u
        return t + (tick - last) * us / 1e6 / self.division

    def bpm(self):
        return 60e6 / (self.tempos[0][1] if self.tempos else 500000)


def _varlen(d, p):
    v = 0
    while True:
        b = d[p]
        p += 1
        v = (v << 7) | (b & 0x7F)
        if not b & 0x80:
            return v, p


def read(path):
    d = open(path, "rb").read()
    if d[:4] != b"MThd":
        raise ValueError("not a MIDI file: %s" % path)
    hlen, fmt, ntrk, div = struct.unpack(">IHHH", d[4:14])
    if div & 0x8000:
        raise ValueError("SMPTE time division not supported")
    m = Midi()
    m.division = div
    p = 8 + hlen
    for trk in range(ntrk):
        if d[p:p + 4] != b"MTrk":
            raise ValueError("bad track chunk")
        tlen = struct.unpack(">I", d[p + 4:p + 8])[0]
        p += 8
        end = p + tlen
        tick, status = 0, 0
        on = {}
        while p < end:
            dt, p = _varlen(d, p)
            tick += dt
            b = d[p]
            if b & 0x80:
                status = b
                p += 1
            if status == 0xFF:
                typ = d[p]
                ln, p = _varlen(d, p + 1)
                data = d[p:p + ln]
                p += ln
                if typ == 0x51:
                    m.tempos.append((tick, int.from_bytes(data, "big")))
                elif typ == 0x58:
                    m.timesigs.append((tick, data[0], 1 << data[1]))
                elif typ == 0x03:
                    m.names[trk] = data.decode("latin1")
            elif status in (0xF0, 0xF7):
                ln, p = _varlen(d, p)
                p += ln
            else:
                hi, ch = status & 0xF0, status & 0x0F
                if hi in (0xC0, 0xD0):
                    if hi == 0xC0:
                        m.programs[(trk, ch)] = d[p]
                    p += 1
                else:
                    a, v = d[p], d[p + 1]
                    p += 2
                    if hi == 0xB0:
                        m.controls[(ch, a)] = v      # last value wins
                    if hi == 0x90 and v > 0:
                        on.setdefault((ch, a), []).append((tick, v))
                    elif hi == 0x80 or hi == 0x90:
                        st = on.get((ch, a))
                        if st:
                            s, vel = st.pop(0)
                            m.notes.append(Note(s, max(tick, s + 1), a, vel, ch, trk))
        for (ch, a), st in on.items():
            for s, vel in st:
                m.notes.append(Note(s, max(tick, s + 1), a, vel, ch, trk))
        p = end
    m.tempos.sort()
    m.notes.sort()
    return m
