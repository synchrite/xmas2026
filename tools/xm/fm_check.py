"""Host tests for the FM tunes: every tune is played from start to end by the real DOS
driver (dos/midiplay.c) into the chip emulator, on both chips.

    python tools/xm/fm_check.py           the tunes that are packed (approved, or all with XMAS_FM_ALL=1),
                                          with the instrument table the program ships
    python tools/xm/fm_check.py --all     every tune built from tools/xm/tunes, with the full instrument set

Checked for each tune:
  file     format 0, one track, under 64 KB, re-reads with the same notes
  bank     every program and drum note it uses has an FM instrument (in the shipped table)
  play     the driver reaches the end at the right time on OPL2 and OPL3, starts every note,
           leaves no voice keyed on, never uses more voices than the chip has, never clips
  OPL3     no note is refused or cut off for lack of voices
  seek     starting from the middle (what F.FWD and REW do) also ends cleanly, with sound
  silence  the last quarter second after the ring-out is silent
  MIDI     the same file through the driver's MPU-401 output as a General MIDI / SC-55 device and
           as an MT-32 (bytes checked, nothing heard: there is no such synth or emulator here):
           the device reset comes first and last; only the planned programs, kits and channels
           are used (MT-32: channels 2-9 and 10, rhythm notes it has); every note is switched
           off; after a stop every channel gets all-notes-off and nothing sounds until the
           jump; notes at once stay within 24 voices / 32 partials (estimated per instrument)
and for each tape side: the FM tunes on it fit in five minutes.
Exit code 1 if anything fails.
"""
import glob
import json
import math
import os
import struct
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fm_patches      # noqa: E402
import fm_table        # noqa: E402
import fmtools         # noqa: E402
import make_opl_bank   # noqa: E402
import smf             # noqa: E402


def check(mid, full, ids):
    bad, info = [], {}
    data = open(mid, "rb").read()
    m = smf.read(mid)
    if m.format != 0 or m.ntracks != 1:
        bad.append("not a format 0 file")
    if len(data) > 65535:
        bad.append("larger than 64 KB")
    if not data.endswith(b"\xFF\x2F\x00"):
        bad.append("no end-of-track")
    need = set(128 + n.pitch if n.chan == 9 else n.prog for n in m.notes)
    missing = sorted(need - set(ids))
    if missing:
        bad.append("no FM instrument for: " + ", ".join(("drum %d" % (i - 128)) if i >= 128 else ("program %d" % (i + 1)) for i in missing))
    secs = m.seconds(m.end_tick)
    info.update(bytes=len(data), seconds=secs, notes=len(m.notes))
    for dev, nv in (("opl2", 9), ("opl3", 18)):
        s, y = fmtools.render(mid, dev, full=full)
        if not s["reached_end"]:
            bad.append("%s: did not reach the end" % dev)
        if abs(s["ms"] / 1000.0 - secs) > 0.05:
            bad.append("%s: played %.2f s, the file is %.2f s" % (dev, s["ms"] / 1000.0, secs))
        if s["notes"] != len(m.notes):
            bad.append("%s: %d notes started, the file has %d" % (dev, s["notes"], len(m.notes)))
        if s["stuck"]:
            bad.append("%s: %d voice(s) still keyed on at the end" % (dev, s["stuck"]))
        if s["most_voices"] > nv:
            bad.append("%s: %d voices used" % (dev, s["most_voices"]))
        if s["clipped"]:
            bad.append("%s: %d clipped samples" % (dev, s["clipped"]))
        if dev == "opl3" and (s["not_played"] or s["stolen"]):
            bad.append("opl3: %d notes not played, %d cut off" % (s["not_played"], s["stolen"]))
        tail = y[-int(0.25 * fmtools.RATE):]
        if 20 * math.log10(np.sqrt(np.mean(tail ** 2)) + 1e-9) > -66:
            bad.append("%s: still sounding two seconds after the end" % dev)
        info[dev] = dict(peak=20 * math.log10(np.abs(y).max() + 1e-9), loud=fmtools.loudness(y), most=s["most_voices"],
                         lost=s["not_played"] + s["stolen"])
        s2, y2 = fmtools.render(mid, dev, full=full, seek=secs * 500)
        if not s2["reached_end"] or s2["stuck"]:
            bad.append("%s: after a jump to the middle the tune did not end cleanly" % dev)
        if np.abs(y2[:int(5 * fmtools.RATE)]).max() < 0.002:
            bad.append("%s: silent after a jump to the middle" % dev)
    for target in ("sc55", "mt32"):
        b2, i2 = check_mpu(mid, target, secs)
        bad += b2
        info[target] = i2
    return bad, info


def mpu_exe():
    out = os.path.join(fmtools.OUT, "mpucap.exe")
    dos = os.path.join(HERE, "dos")
    srcs = [os.path.join(HERE, "mpucap.c"), os.path.join(dos, "midiplay.c")]
    deps = srcs + [os.path.join(dos, "oplbank.h"), os.path.join(dos, "midiplay.h")]
    os.makedirs(fmtools.OUT, exist_ok=True)
    if not os.path.exists(out) or os.path.getmtime(out) < max(os.path.getmtime(d) for d in deps):
        cmd = ["zig", "cc", "-O1", "-I", os.path.join(dos, "mock"), "-I", dos] + srcs + ["-o", out]
        if subprocess.run(cmd).returncode:
            subprocess.run(cmd, check=True)
    return out


def mpu_stream(mid, device, stop=None, seek=0):
    """-> [(usec, kind, message)]: kind 'msg' (status, a, b), 'sysex' (bytes), or a marker 'stop' / 'seek' / 'close'."""
    log = os.path.join(fmtools.OUT, "_mpu.log")
    cmd = [mpu_exe(), mid, device, log] + ([str(int(stop)), str(int(seek))] if stop is not None else [])
    subprocess.run(cmd, check=True)
    raw = open(log, "rb").read()
    out, status, buf, sx = [], 0, [], None
    for i in range(0, len(raw), 6):
        us, kind, val = struct.unpack_from("<IBB", raw, i)
        if kind:
            out.append((us, {1: "stop", 2: "seek", 3: "close"}[kind], None))
            continue
        if sx is not None:
            sx.append(val)
            if val == 0xF7:
                out.append((us, "sysex", bytes(sx)))
                sx = None
            continue
        if val == 0xF0:
            sx = [val]
            continue
        if val & 0x80:
            status, buf = val, []
            continue
        buf.append(val)
        if len(buf) == (1 if status & 0xF0 in (0xC0, 0xD0) else 2):
            out.append((us, "msg", (status, buf[0], buf[1] if len(buf) > 1 else 0)))
            buf = []
    return out


GS_RESET = bytes([0xF0, 0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0xF7])
GM_ON = bytes([0xF0, 0x7E, 0x7F, 0x09, 0x01, 0xF7])
MT32_RESET = bytes([0xF0, 0x41, 0x10, 0x16, 0x12, 0x7F, 0x00, 0x00, 0x00, 0x01, 0xF7])


def check_mpu(mid, target, secs):
    import devices
    bad = []
    dev = "mt32" if target == "mt32" else "gm"
    plan = None
    tj = os.path.join(fmtools.ROOT, "build", "preview", "fm", os.path.splitext(os.path.basename(mid))[0] + "_targets.json")
    if os.path.exists(tj):
        plan = json.load(open(tj))["targets"][target]
    for run, (stop, seek) in (("straight", (None, 0)), ("stop and jump", (secs * 400, secs * 700))):
        ev = mpu_stream(mid, dev, stop, seek)
        sys_first = [m for _, k, m in ev[:3] if k == "sysex"]
        want = [MT32_RESET] if target == "mt32" else [GM_ON, GS_RESET]
        if sys_first[:len(want)] != want:
            bad.append("%s, %s: the device reset is not the first thing sent" % (target, run))
        after_close = [m for i, (_, k, m) in enumerate(ev) if k == "sysex" and any(x[1] == "close" for x in ev[:i])]
        if after_close[-len(want):] != want:
            bad.append("%s, %s: no device reset at exit" % (target, run))
        for _, k, m in ev:
            if k == "sysex" and m[1] == 0x41:
                if (sum(m[5:-2]) + m[-2]) % 128:
                    bad.append("%s: a Roland message has a wrong checksum" % target)
        on, prog, chans, cur, peak, nons, noffs = {}, {}, set(), 0, 0, 0, 0
        stopped = False
        cost_on = {}
        for us, k, m in ev:
            if k == "stop":
                stopped, quiet = True, set()
                continue
            if k == "seek":
                missing = sorted(c + 1 for c in chans if c not in quiet)
                if missing:
                    bad.append("%s: no all-notes-off on channel(s) %s after a stop" % (target, missing))
                stopped = False
                on.clear(); cur = 0; cost_on.clear()
                continue
            if k != "msg":
                continue
            st, a, b = m
            hi, ch = st & 0xF0, st & 15
            if hi == 0xC0:
                prog[ch] = a
            elif hi == 0xB0 and a == 123 and stopped:
                quiet.add(ch)
            elif hi == 0x90 and b:
                if stopped:
                    bad.append("%s: a note started between the stop and the jump" % target)
                chans.add(ch)
                nons += 1
                c = 1 if ch == 9 else (devices.MT32_COST.get(prog.get(ch, 0), 2) if target == "mt32" else
                                       (2 if prog.get(ch, 0) in devices.SC55_TWO_VOICE else 1))
                on.setdefault((ch, a), []).append(c)
                cur += c
                peak = max(peak, cur)
                if target == "mt32" and ch == 9 and a not in devices.MT32_RHYTHM:
                    bad.append("mt32: rhythm note %d does not exist on an MT-32" % a)
            elif hi in (0x80, 0x90):
                noffs += 1
                lst = on.get((ch, a))
                if lst:
                    cur -= lst.pop()
        left = sum(len(v) for v in on.values())
        if left:
            bad.append("%s, %s: %d note(s) never switched off" % (target, run, left))
        if target == "mt32" and any(c == 0 or c > 9 for c in chans):
            bad.append("mt32: notes on channels an MT-32 does not listen to: %s" % sorted(c + 1 for c in chans))
        limit = devices.MT32_PARTIALS if target == "mt32" else devices.SC55_VOICES
        if peak > limit:
            bad.append("%s: about %d %s at once, the device has %d" % (target, peak, "partials" if target == "mt32" else "voices", limit))
        if plan and run == "straight":
            for r in plan["rows"]:
                if r["mute"] or r["part"] in ("drums", "sleigh"):
                    continue
                want_prog = int(r["what"].rsplit("(", 1)[1].split()[0].rstrip(")")) - 1
                if prog.get(r["out"] - 1) != want_prog:
                    bad.append("%s: %s should be program %d on channel %d, the stream has %s" % (
                        target, r["part"], want_prog + 1, r["out"], prog.get(r["out"] - 1)))
        if run == "straight":
            info = dict(notes=nons, peak=peak, chans=len(chans))
    return bad, info


def main(argv):
    everything = "--all" in argv
    b = fm_patches.bank()
    if everything:
        mids, ids = [], sorted(b)
        for path in sorted(glob.glob(os.path.join(fm_table.TUNES, "*.json"))):
            mid = os.path.join(fm_table.MIDI, os.path.splitext(os.path.basename(path))[0] + ".mid")
            if os.path.exists(mid):
                mids.append(mid)
        fm_table.table(True)                     # places and side lengths of everything that has a place
    else:
        rows = fm_table.table()                  # exits with a message if a side is too long or a place is taken twice
        mids = [r["mid"] for r in rows]
        ids = make_opl_bank.main([], quiet=True)
    print("%-22s %6s %7s %6s  %-26s %-26s %-18s %-18s" % ("tune", "bytes", "seconds", "notes", "OPL2 peak/loud/voices/lost",
                                                         "OPL3 peak/loud/voices/lost", "SC-55 notes/voices", "MT-32 notes/partials"))
    failed = 0
    for mid in mids:
        bad, i = check(mid, everything, ids)
        cols = ["%5.1f %5.1f %2d %4d" % (i[d]["peak"], i[d]["loud"], i[d]["most"], i[d]["lost"]) if d in i else "-" for d in ("opl2", "opl3")]
        cols += ["%5d %3d" % (i[d]["notes"], i[d]["peak"]) if d in i else "-" for d in ("sc55", "mt32")]
        print("%-22s %6d %7.1f %6d  %-26s %-26s %-18s %-18s %s" % (os.path.splitext(os.path.basename(mid))[0], i["bytes"], i["seconds"], i["notes"],
                                                                   cols[0], cols[1], cols[2], cols[3], "ok" if not bad else "FAILED"))
        for x in bad:
            print("    " + x)
        failed += bool(bad)
    print("%d tune(s) checked, %d failed%s" % (len(mids), failed, "" if everything else "; instrument table: %d instruments" % len(ids)))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
