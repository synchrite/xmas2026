"""Standard MIDI File reading and writing for the FM tune pipeline (no dependencies).

read(path) -> Smf: every track merged into one time-ordered event list, plus the notes
with the program that was selected when each one started.  Formats 0 and 1.

write(path, ppq, msgs): a format 0 file with running status.  msgs are
(tick, order, bytes); order sorts events on the same tick (note-offs before note-ons).
"""
import struct
from collections import namedtuple

Note = namedtuple("Note", "start end pitch vel chan prog track")


class Smf:
    def __init__(self):
        self.format = 0
        self.ppq = 480
        self.ntracks = 0
        self.tempos = []        # (tick, microseconds per quarter)
        self.timesigs = []      # (tick, numerator, denominator)
        self.keysigs = []       # (tick, sharps, minor)
        self.names = {}         # track -> name
        self.texts = []         # every text / copyright / lyric string found
        self.notes = []
        self.controls = []      # (tick, chan, controller, value)
        self.programs = []      # (tick, chan, program)
        self.bends = []         # (tick, chan, value 0..16383)
        self.sysex = 0
        self.end_tick = 0

    def seconds(self, tick):
        t, last, us = 0.0, 0, 500000
        for tk, u in self.tempos:
            if tk >= tick:
                break
            t += (tk - last) * us / 1e6 / self.ppq
            last, us = tk, u
        return t + (tick - last) * us / 1e6 / self.ppq

    def tick_at(self, sec):
        t, last, us = 0.0, 0, 500000
        for tk, u in self.tempos:
            nt = t + (tk - last) * us / 1e6 / self.ppq
            if nt >= sec:
                break
            t, last, us = nt, tk, u
        return last + (sec - t) * 1e6 / us * self.ppq


def _varlen(d, p):
    v = 0
    while True:
        b = d[p]
        p += 1
        v = (v << 7) | (b & 0x7F)
        if not b & 0x80:
            return v, p


def read(path, pedal=True):
    """pedal: fold the sustain pedal (controller 64) into the note lengths."""
    d = open(path, "rb").read()
    if d[:4] == b"RIFF" and d[8:12] == b"RMID":            # RIFF wrapper around a MIDI file
        d = d[d.index(b"MThd"):]
    if d[:4] != b"MThd":
        raise ValueError("not a MIDI file: %s" % path)
    hlen, fmt, ntrk, div = struct.unpack(">IHHH", d[4:14])
    if div & 0x8000:
        raise ValueError("SMPTE time division is not supported: %s" % path)
    if fmt == 2:
        raise ValueError("format 2 (independent patterns) is not supported: %s" % path)
    m = Smf()
    m.format, m.ppq, m.ntracks = fmt, div, ntrk
    p = 8 + hlen
    raw = []                                               # (tick, track, seq, status, a, b)
    seq = 0
    for trk in range(ntrk):
        while d[p:p + 4] != b"MTrk":                       # skip chunks we do not know
            if p + 8 > len(d):
                raise ValueError("track chunk missing: %s" % path)
            p += 8 + struct.unpack(">I", d[p + 4:p + 8])[0]
        tlen = struct.unpack(">I", d[p + 4:p + 8])[0]
        p += 8
        end = min(p + tlen, len(d))
        tick, status = 0, 0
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
                if typ == 0x51 and ln == 3:
                    m.tempos.append((tick, int.from_bytes(data, "big")))
                elif typ == 0x58 and ln >= 2:
                    m.timesigs.append((tick, data[0], 1 << data[1]))
                elif typ == 0x59 and ln >= 2:
                    m.keysigs.append((tick, struct.unpack("b", data[:1])[0], data[1]))
                elif 1 <= typ <= 7:
                    s = data.decode("latin1").strip()
                    if s:
                        m.texts.append(s)
                    if typ == 3:
                        m.names.setdefault(trk, s)
            elif status in (0xF0, 0xF7):
                ln, p = _varlen(d, p)
                p += ln
                m.sysex += 1
            elif status >= 0x80:
                hi = status & 0xF0
                if hi in (0xC0, 0xD0):
                    raw.append((tick, trk, seq, status, d[p], 0))
                    p += 1
                else:
                    raw.append((tick, trk, seq, status, d[p], d[p + 1]))
                    p += 2
                seq += 1
            else:
                raise ValueError("corrupt track data in %s" % path)
            m.end_tick = max(m.end_tick, tick)
        p = end
    m.tempos.sort()
    # drop tempo events that repeat the tempo already in force
    t2 = []
    for tk, us in m.tempos:
        if t2 and t2[-1][0] == tk:
            t2[-1] = (tk, us)
        elif not t2 or t2[-1][1] != us:
            t2.append((tk, us))
    m.tempos = t2
    raw.sort(key=lambda e: (e[0], e[2]))
    prog = [0] * 16
    pedal_down = [False] * 16
    on = {}                                                # (chan, pitch) -> [(tick, vel, prog, track)]
    held = {}                                              # chan -> [(start, pitch, vel, prog, track)] waiting for pedal up
    for tick, trk, _, status, a, b in raw:
        hi, ch = status & 0xF0, status & 0x0F
        if hi == 0xC0:
            prog[ch] = a
            m.programs.append((tick, ch, a))
        elif hi == 0xB0:
            m.controls.append((tick, ch, a, b))
            if a == 64 and pedal:
                pedal_down[ch] = b >= 64
                if not pedal_down[ch]:
                    for (s, pitch, vel, pr, tk) in held.pop(ch, []):
                        m.notes.append(Note(s, max(tick, s + 1), pitch, vel, ch, pr, tk))
        elif hi == 0xE0:
            m.bends.append((tick, ch, (b << 7) | a))
        elif hi == 0x90 and b > 0:
            on.setdefault((ch, a), []).append((tick, b, prog[ch], trk))
        elif hi in (0x80, 0x90):
            st = on.get((ch, a))
            if st:
                s, vel, pr, tk = st.pop(0)
                if pedal_down[ch] and ch != 9:
                    held.setdefault(ch, []).append((s, a, vel, pr, tk))
                else:
                    m.notes.append(Note(s, max(tick, s + 1), a, vel, ch, pr, tk))
    for (ch, a), st in on.items():                         # notes never switched off end with the file
        for s, vel, pr, tk in st:
            m.notes.append(Note(s, max(m.end_tick, s + 1), a, vel, ch, pr, tk))
    for ch, lst in held.items():
        for (s, pitch, vel, pr, tk) in lst:
            m.notes.append(Note(s, max(m.end_tick, s + 1), pitch, vel, ch, pr, tk))
    m.notes.sort()
    return m


def varlen(n):
    out = [n & 0x7F]
    n >>= 7
    while n:
        out.insert(0, 0x80 | (n & 0x7F))
        n >>= 7
    return bytes(out)


def meta(typ, data):
    return bytes([0xFF, typ]) + varlen(len(data)) + bytes(data)


def tempo(us):
    return meta(0x51, int(us).to_bytes(3, "big"))


def blob(ppq, msgs, end_tick=None):
    """msgs: (tick, order, bytes) -> the bytes of a format 0 file.  A message is one meta
    event, or one or more complete channel messages."""
    msgs = sorted(msgs, key=lambda m: (m[0], m[1]))
    trk = bytearray()
    last, status = 0, None
    for tick, _, data in msgs:
        tick = int(tick)
        if data[0] in (0xFF, 0xF0):
            trk += varlen(tick - last) + data
            status = None
            last = tick
            continue
        i = 0
        while i < len(data):
            st = data[i]
            n = 2 if st & 0xF0 in (0xC0, 0xD0) else 3
            trk += varlen(tick - last)
            last = tick
            if st != status:
                trk.append(st)
                status = st
            trk += data[i + 1:i + n]
            i += n
    end_tick = max(int(end_tick or 0), last)
    trk += varlen(end_tick - last) + b"\xFF\x2F\x00"
    return b"MThd" + struct.pack(">IHHH", 6, 0, 1, ppq) + b"MTrk" + struct.pack(">I", len(trk)) + bytes(trk)


def write(path, ppq, msgs, end_tick=None):
    data = blob(ppq, msgs, end_tick)
    open(path, "wb").write(data)
    return data
