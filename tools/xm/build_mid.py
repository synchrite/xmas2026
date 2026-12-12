"""Build a Standard MIDI File (format 0, General MIDI / XG) from the same song
file and arrangement that build_xm.py uses.

    python tools/xm/build_mid.py tools/xm/songs/winter_harvest.json

The file is meant to be played by the sound card: a wavetable synth (Yamaha XG,
Sound Blaster Live/AWE, any General MIDI device on the MPU-401 port) or an
OPL2/OPL3 FM driver with a General MIDI patch set.  It therefore uses only GM
programs in bank 0, the GM drum kit on channel 10, and a small, known number
of simultaneous notes.  See docs/XM_TUNES.md.
"""
import json
import os
import struct
import sys
import zlib
from collections import defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_xm        # noqa: E402
import midi            # noqa: E402

ROOT = build_xm.ROOT
GM_ON = bytes([0x7E, 0x7F, 0x09, 0x01, 0xF7])                      # after F0
XG_ON = bytes([0x43, 0x10, 0x4C, 0x00, 0x00, 0x7E, 0x00, 0xF7])    # after F0


def varlen(n):
    out = [n & 0x7F]
    n >>= 7
    while n:
        out.insert(0, 0x80 | (n & 0x7F))
        n >>= 7
    return bytes(out)


def build(cfg_path, out=None):
    song = build_xm.Song(cfg_path)
    c = song.cfg
    mc = c["midi"]
    ppq = mc.get("ppq", 480)
    tpr = ppq // song.rpb                       # ticks per row
    ev, total = build_xm.arrange_all(song)
    tempo = song.plan_tempo(total)

    # (tick, order, bytes): order keeps note-offs ahead of note-ons on the same tick
    msgs = []
    msgs.append((0, 0, b"\xFF\x03" + varlen(len(c["title"])) + c["title"].encode("ascii")))
    msgs.append((0, 0, b"\xF0" + varlen(len(GM_ON)) + GM_ON))
    if mc.get("xg", True):
        msgs.append((tpr // 2, 0, b"\xF0" + varlen(len(XG_ON)) + XG_ON))
    for row, bpm in tempo:
        msgs.append((row * tpr, 1, b"\xFF\x51\x03" + int(round(60e6 / bpm)).to_bytes(3, "big")))
    setup = tpr                                 # leave the synth time to reset first
    seen = set()
    for name, p in mc["parts"].items():
        ch = p["ch"] - 1
        if ch in seen:
            continue
        seen.add(ch)
        if ch != 9:
            msgs.append((setup, 2, bytes([0xB0 | ch, 0, 0, 0xB0 | ch, 32, 0, 0xC0 | ch, p["program"]])))
        for cc, key, dflt in ((7, "volume", 100), (10, "pan", 64), (91, "reverb", 40), (93, "chorus", 0)):
            msgs.append((setup, 3, bytes([0xB0 | ch, cc, p.get(key, dflt)])))

    notes = []                                  # (row_on, row_off, midi channel, pitch, velocity, is_drum)
    by_ch = defaultdict(list)
    for (chname, row), e in ev.items():
        by_ch[chname].append((row, e))
    dropped = []
    for chname, lst in by_ch.items():
        p = mc["parts"].get(chname)
        if p is None:
            dropped.append(chname)
            continue
        lst.sort()
        ch = p["ch"] - 1
        gate = p.get("gate_rows")
        for i, (row, (pitch, inst, vol)) in enumerate(lst):
            if pitch == "off":
                continue
            nxt = lst[i + 1][0] if i + 1 < len(lst) else total
            if ch == 9:
                pitch = mc["drums"][inst]
                off = row + 1
            else:
                pitch += p.get("transpose", 0)
                off = min(nxt, row + gate) if gate else nxt
            vel = max(1, min(127, int(round(vol * 127 / 64.0 * p.get("vel", 1.0)))))
            notes.append((row, max(row + 1, off), ch, pitch, vel, ch == 9))
    for (a, b, ch, pitch, vel, is_drum) in notes:
        msgs.append((a * tpr, 5, bytes([0x90 | ch, pitch, vel])))
        # melodic notes end a little early so a repeated pitch is struck again
        msgs.append((b * tpr - (0 if is_drum else tpr // 8), 4, bytes([0x80 | ch, pitch, 0])))
    end_tick = total * tpr
    msgs.sort(key=lambda m: (m[0], m[1]))

    trk = bytearray()
    last, status = 0, None
    for tick, _, data in msgs:
        trk += varlen(tick - last)
        last = tick
        if data[0] in (0xFF, 0xF0):
            trk += data
            status = None
            continue
        i = 0
        while i < len(data):                    # channel messages, with running status
            st = data[i]
            n = 2 if st & 0xF0 in (0xC0, 0xD0) else 3
            if i:
                trk += b"\x00"
            if st != status:
                trk.append(st)
                status = st
            trk += data[i + 1:i + n]
            i += n
    trk += varlen(end_tick - last) + b"\xFF\x2F\x00"
    blob = b"MThd" + struct.pack(">IHHH", 6, 0, 1, ppq) + b"MTrk" + struct.pack(">I", len(trk)) + bytes(trk)

    out = out or os.path.join(ROOT, mc["output"])
    os.makedirs(os.path.dirname(out), exist_ok=True)
    open(out, "wb").write(blob)

    # ---- read it back and measure
    R = song.report
    m = midi.read(out)
    assert len(m.notes) == len(notes), "note count changed on re-read: %d written, %d read" % (len(notes), len(m.notes))
    secs = m.seconds(end_tick)

    def poly(sel):
        evs = []
        for n in m.notes:
            if sel(n):
                evs += [(n.start, 1), (n.end, -1)]
        evs.sort()
        cur = mx = 0
        for _, d in evs:
            cur += d
            mx = max(mx, cur)
        return mx

    R.append("midi: wrote %s: %d bytes (%d after zlib), format 0, %d PPQ, %d notes, %.1f s, %d tempo events" % (
        os.path.relpath(out, ROOT), len(blob), len(zlib.compress(blob, 9)), ppq, len(m.notes), secs, len(m.tempos)))
    R.append("midi: re-read OK; most notes at once: %d melodic, %d drums, %d in all" % (
        poly(lambda n: n.chan != 9), poly(lambda n: n.chan == 9), poly(lambda n: True)))
    for limit, what in ((6, "OPL2 with its rhythm section (6 melodic voices)"), (9, "OPL2 melodic mode (9 voices, drums included)")):
        over = 0
        for r in range(total):
            t = r * tpr + 1
            live = sum(1 for n in m.notes if n.start <= t < n.end and (limit == 9 or n.chan != 9))
            over += live > limit
        R.append("midi: rows needing more than %s: %.1f%%" % (what, 100.0 * over / total))
    per = defaultdict(int)
    for n in m.notes:
        per[n.chan + 1] += 1
    progs = {ch + 1: pr for (_, ch), pr in m.programs.items()}
    R.append("midi: channels: " + ", ".join("%d (%s) %d notes" % (
        ch, "drum kit" if ch == 10 else "program %d" % (progs.get(ch, 0) + 1), per[ch]) for ch in sorted(per)))
    if dropped:
        R.append("midi: arrangement channels not sent to MIDI: " + ", ".join(sorted(dropped)))
    return song, out


if __name__ == "__main__":
    song, out = build(sys.argv[1])
    print("\n".join(song.report))
