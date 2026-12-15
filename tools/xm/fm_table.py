"""The FM tunes that go on the tapes: read from the settings files in tools/xm/tunes.

A tune is packed when its settings give it a place ("tape": 0-7, "side": "A" or "B",
"slot": 1-5) and say "approved": true.  Set the environment variable XMAS_FM_ALL=1 to
pack every tune that has a place, approved or not (for testing).

    python tools/xm/fm_table.py            list what would be packed
    python tools/xm/fm_table.py --all      the same with unapproved tunes included

tools/build_assets.py packs each tune into XMAS.DAT and writes the 'fmtunes' entry
(asset|TITLE|seconds|tape|side|slot per line) that src/music.c reads.
"""
import glob
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import smf             # noqa: E402

ROOT = os.path.dirname(os.path.dirname(HERE))
TUNES = os.path.join(HERE, "tunes")
MIDI = os.path.join(ROOT, "assets", "source", "music", "midi")
TAPES = ["CHRISTMAS 2026", "XMAS 8-BIT", "CHRISTMAS 16-BIT", "CHRISTMAS 80s", "CHINESE NEW YEAR", "RESTAURANT",
         "XMAS JAZZ", "XMAS ROCK", "XMAS TALK", "BONUS STAGE", "TEA AND TINSEL"]
NO_FM = {8}            # the talking tape: speech, not tunes
SIDE_SECONDS = 300.0
GAP = 3.0              # seconds between songs (src/music.c)
TAIL = 1.5             # ring-out after each FM tune (FM_TAIL in src/music.c)


def table(everything=None):
    if everything is None:
        everything = os.environ.get("XMAS_FM_ALL") == "1"
    rows, used = [], {}
    for path in sorted(glob.glob(os.path.join(TUNES, "*.json"))):
        c = json.load(open(path, encoding="utf-8"))
        name = os.path.splitext(os.path.basename(path))[0]
        standalone = bool(c.get("standalone"))
        if (c.get("tape") is None and not standalone) or not (c.get("approved") or everything):
            continue
        if standalone:
            # No place in the rack: packed as an asset for something else to play -- the title
            # screen does this.  It takes no slot and writes no line in the table music.c reads.
            tape, side, slot = -1, 0, 0
        else:
            tape, side, slot = c["tape"], "AB".index(str(c.get("side", "A")).upper()), int(c.get("slot", 1)) - 1
        if not standalone and (not (0 <= tape < len(TAPES) and 0 <= slot < 5) or tape in NO_FM):
            sys.exit("%s: tape must be 0-%d (not %s) and slot 1-5" % (path, len(TAPES) - 1, sorted(NO_FM)))
        if not standalone and (tape, side, slot) in used:
            sys.exit("%s: %s side %s place %d is already taken by %s" % (path, TAPES[tape], "AB"[side], slot + 1, used[(tape, side, slot)]))
        if not standalone: used[(tape, side, slot)] = name
        mid = os.path.join(MIDI, name + ".mid")
        if not os.path.exists(mid):
            sys.exit("%s is missing: run  python tools/xm/xmasify.py %s" % (os.path.relpath(mid, ROOT), os.path.relpath(path, ROOT)))
        data = open(mid, "rb").read()
        m = smf.read(mid)
        if m.format != 0 or len(data) > 65535:
            sys.exit("%s: must be a format 0 file under 64 KB" % mid)
        title = c["title"]
        if "|" in title or len(title) > 34:      # the liner-notes card writes it on one line (about 34 characters)
            sys.exit("%s: title longer than 34 characters, or contains |" % path)
        asset = c.get("asset") or ("fm_" + name)[:15]
        rows.append(dict(name=name, asset=asset, title=title, seconds=m.seconds(m.end_tick), tape=tape, side=side, slot=slot,
                         data=data, mid=mid, approved=bool(c.get("approved")), standalone=standalone))
    if len(set(r["asset"] for r in rows)) != len(rows):
        sys.exit("two tunes share an asset name: give one of them an \"asset\" setting (at most 15 characters)")
    placed = [r for r in rows if not r["standalone"]]
    for (tape, side) in sorted(set((r["tape"], r["side"]) for r in placed)):
        on = [r for r in placed if (r["tape"], r["side"]) == (tape, side)]
        # the synth songs that share the side need room too: at least 30 s each, played once
        t = sum(r["seconds"] + TAIL + GAP for r in on) + (5 - len(on)) * (30 + GAP)
        if t > SIDE_SECONDS:
            sys.exit("%s side %s: its FM tunes (%s) leave no room for the other %d songs in five minutes; "
                     "move one to the other side" % (TAPES[tape], "AB"[side], ", ".join(r["name"] for r in on), 5 - len(on)))
    return rows


def text(rows):
    return "".join("%s|%s|%.1f|%d|%d|%d\n" % (r["asset"], r["title"], r["seconds"], r["tape"], r["side"], r["slot"])
                   for r in rows if not r["standalone"]) or "\n"


if __name__ == "__main__":
    rows = table(True if "--all" in sys.argv else None)
    for r in rows:
        where = "no tape (standalone)" if r["standalone"] else "%s side %s place %d" % (
            TAPES[r["tape"]], "AB"[r["side"]], r["slot"] + 1)
        print("%-22s %-16s %-24s %6d bytes %6.1f s  %s%s" % (
            r["name"], r["asset"], r["title"], len(r["data"]), r["seconds"], where,
            "" if r["approved"] else "  (not approved)"))
    print("%d tune(s), %d bytes" % (len(rows), sum(len(r["data"]) for r in rows)))
