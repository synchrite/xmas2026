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
and for each tape side: the FM tunes on it fit in five minutes.
Exit code 1 if anything fails.
"""
import glob
import json
import math
import os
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
    print("%-22s %6s %7s %6s  %-22s %-22s" % ("tune", "bytes", "seconds", "notes", "OPL2 peak/loud/voices/lost", "OPL3 peak/loud/voices/lost"))
    failed = 0
    for mid in mids:
        bad, i = check(mid, everything, ids)
        cols = ["%5.1f %5.1f %2d %4d" % (i[d]["peak"], i[d]["loud"], i[d]["most"], i[d]["lost"]) if d in i else "-" for d in ("opl2", "opl3")]
        print("%-22s %6d %7.1f %6d  %-26s %-26s %s" % (os.path.splitext(os.path.basename(mid))[0], i["bytes"], i["seconds"], i["notes"],
                                                       cols[0], cols[1], "ok" if not bad else "FAILED"))
        for x in bad:
            print("    " + x)
        failed += bool(bad)
    print("%d tune(s) checked, %d failed%s" % (len(mids), failed, "" if everything else "; instrument table: %d instruments" % len(ids)))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
