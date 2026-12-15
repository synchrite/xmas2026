"""Find tracker modules that are the same tune.

    python tools/xm/moddup.py FILE.MOD ...      (default: every module in gift/ and gift/dl3)

Two files can be the same song in different arrangements, keys and tempos, so bytes are no
guide.  Each channel's notes are read as a run of pitch steps (so the key does not matter),
with repeats of a note and rows without one skipped; every run of six steps is a figure.  Two
modules that share a large part of their figures are the same tune.  Prints each pair whose
smaller file has at least a quarter of its figures in the other, strongest first."""
import glob
import math
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def figures(path, n=6):
    d = open(path, "rb").read()
    if len(d) < 1084:
        return set()
    t = bytes([d[1080] & 0x7F]) + d[1081:1084]
    nch = 4 if t in (b"M.K.", b"M!K!", b"FLT4", b"4CHN") else int(t[:1]) if t[1:] == b"CHN" and t[:1].isdigit() else \
        int(t[:2]) if t[2:] == b"CH" and t[:2].isdigit() else 0
    if not nch:
        return set()
    songlen = d[950]
    out = set()
    for c in range(nch):
        seq = []
        for o in d[952:952 + songlen]:
            base = 1084 + o * 64 * nch * 4
            for r in range(64):
                p = d[base + (r * nch + c) * 4: base + (r * nch + c) * 4 + 4]
                if len(p) < 4:
                    break
                per = ((p[0] & 15) << 8) | p[1]
                if per and (p[2] & 15) != 3:
                    k = round(12 * math.log2(3546894.6 / per))
                    if not seq or seq[-1] != k:
                        seq.append(k)
        st = [seq[i + 1] - seq[i] for i in range(len(seq) - 1)]
        for i in range(len(st) - n + 1):
            f = tuple(st[i:i + n])
            if len(set(f)) > 2 and max(abs(x) for x in f) <= 12:      # not a trill, not an octave-jumping bass
                out.add(f)
    return out


def main(argv):
    files = argv or sorted(glob.glob(os.path.join(ROOT, "gift", "*.MOD")) + glob.glob(os.path.join(ROOT, "gift", "dl3", "*.mod")))
    fig = {f: figures(f) for f in files}
    pairs = []
    for i, a in enumerate(files):
        for b in files[i + 1:]:
            A, B = fig[a], fig[b]
            if len(A) < 12 or len(B) < 12:
                continue
            s = len(A & B) / min(len(A), len(B))
            if s >= 0.25:
                pairs.append((s, len(A & B), os.path.basename(a), os.path.basename(b)))
    for s, n, a, b in sorted(pairs, reverse=True):
        print("%.2f  %4d figures shared   %-34s %s" % (s, n, a, b))
    print("%d modules, %d pairs that look like the same tune" % (len(files), len(pairs)))


if __name__ == "__main__":
    main(sys.argv[1:])
