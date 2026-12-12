"""Validate an XM built by build_xm.py, render it, and compare it with the stems.

    python tools/xm/check_xm.py tools/xm/songs/winter_harvest.json

1. Parses the module strictly (xmfile.read).
2. Renders it with ffmpeg (needs an ffmpeg built with libopenmpt) and writes an
   MP3 preview to the song file's "preview" path.
3. Mixes the original stems and compares: length, tempo, beat alignment,
   loudness shape and pitch content (chroma) section by section.
4. Rebuilds single parts (lead, bass, ...) and compares each with its own stem.

The report is printed and saved next to the preview.  These are measurements,
not a listening test.
"""
import os
import subprocess
import sys

import numpy as np
from scipy.signal import stft

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_xm        # noqa: E402
import samples as smp  # noqa: E402
import xmfile          # noqa: E402

SR = 22050
ROOT = build_xm.ROOT


def have_openmpt():
    out = subprocess.run(["ffmpeg", "-hide_banner", "-demuxers"], stdout=subprocess.PIPE,
                         stderr=subprocess.DEVNULL).stdout.decode("latin1")
    return "libopenmpt" in out


def render(xm, sr=SR):
    # 44100 Hz mixing: libopenmpt, like FT2, uses a whole number of samples per tick,
    # and 44100 * 2.5 / BPM is whole for the usual tempos, so the render does not drift.
    raw = subprocess.run(["ffmpeg", "-v", "error", "-f", "libopenmpt", "-sample_rate", "44100", "-i", xm,
                          "-ac", "1", "-ar", str(sr),
                          "-f", "s16le", "-"], stdout=subprocess.PIPE, check=True).stdout
    return np.frombuffer(raw, dtype="<i2").astype(np.float64) / 32768.0


def onset_env(x, hop=220):
    """Spectral-flux onset strength, one value per `hop` samples (10 ms)."""
    f, t, Z = stft(x, fs=SR, nperseg=1024, noverlap=1024 - hop, boundary=None)
    mag = np.log1p(50 * np.abs(Z))
    flux = np.maximum(0, np.diff(mag, axis=1)).sum(axis=0)
    return flux / (np.max(flux) + 1e-12)


def tempo_of(env, hop_s=0.01, lo=70, hi=180):
    env = env - env.mean()
    ac = np.correlate(env, env, mode="full")[len(env) - 1:]
    lags = np.arange(len(ac)) * hop_s
    best, bb = -1, 0
    for bpm in np.arange(lo, hi, 0.25):
        # score a tempo by its beat period and the next three multiples
        s = sum(np.interp(k * 60.0 / bpm, lags, ac) for k in (1, 2, 3, 4))
        if s > best:
            best, bb = s, bpm
    return bb


def best_lag(a, b, max_lag=40):
    """Lag (in frames) of b relative to a that maximises correlation, and that correlation."""
    n = min(len(a), len(b))
    a, b = a[:n] - a[:n].mean(), b[:n] - b[:n].mean()
    best, bl = -2, 0
    for lag in range(-max_lag, max_lag + 1):
        if lag >= 0:
            u, v = a[:n - lag], b[lag:]
        else:
            u, v = a[-lag:], b[:n + lag]
        c = np.dot(u, v) / (np.sqrt(np.dot(u, u) * np.dot(v, v)) + 1e-12)
        if c > best:
            best, bl = c, lag
    return bl, best


def chroma_frames(x, fmin=55.0, fmax=2000.0, nfft=8192, hop=1024):
    f, t, Z = stft(x, fs=SR, nperseg=nfft, noverlap=nfft - hop, boundary=None)
    P = np.abs(Z) ** 2
    sel = (f >= fmin) & (f <= fmax)
    pc = np.round(12 * np.log2(f[sel] / 440.0) + 69).astype(int) % 12
    C = np.zeros((12, P.shape[1]))
    for k in range(12):
        C[k] = P[sel][pc == k].sum(axis=0)
    return C, t + nfft / 2.0 / SR


def beat_chroma(x, edges, **kw):
    C, t = chroma_frames(x, **kw)
    out = np.zeros((12, len(edges) - 1))
    for i in range(len(edges) - 1):
        m = (t >= edges[i]) & (t < edges[i + 1])
        if m.any():
            out[:, i] = C[:, m].mean(axis=1)
    return out


def cos(a, b):
    return float(np.dot(a, b) / (np.linalg.norm(a) * np.linalg.norm(b) + 1e-12))


def chroma_match(ref, test, floor_db=-45):
    """Mean cosine similarity of beat chroma where the reference is audible, and the
    same after shifting the test up a semitone and a fourth (the wrong-notes baseline)."""
    e = ref.sum(axis=0)
    live = e > e.max() * 10 ** (floor_db / 10.0)
    live &= test.sum(axis=0) > 0
    if not live.any():
        return 0.0, 0.0, 0
    good = np.mean([cos(ref[:, i], test[:, i]) for i in np.where(live)[0]])
    wrong = np.mean([np.mean([cos(ref[:, i], np.roll(test[:, i], s)) for s in (1, 5, 6)]) for i in np.where(live)[0]])
    return float(good), float(wrong), int(live.sum())


def db(x):
    return 20 * np.log10(x + 1e-9)


def main(cfg_path):
    L = []

    def say(s=""):
        L.append(s)
        print(s)

    song, xm = build_xm.build(cfg_path)
    c = song.cfg
    say("== build")
    for line in song.report:
        say(line)

    say("")
    say("== structure")
    info = xmfile.read(xm)                     # raises XMError if invalid
    say(xmfile.summary(info))
    say("  structure: OK (every header, pattern and sample parsed; no stray bytes)")

    if not have_openmpt():
        say("ffmpeg has no libopenmpt demuxer: cannot render. Install an ffmpeg build with libopenmpt.")
        return 2
    prev = os.path.join(ROOT, c["preview"])
    os.makedirs(os.path.dirname(prev), exist_ok=True)
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "libopenmpt", "-sample_rate", "44100", "-i", xm,
                    "-ac", "2", "-ar", "44100",
                    "-af", "loudnorm=I=-16:TP=-1.5", "-b:a", "160k", prev], check=True)
    say("")
    say("== render")
    say("  ffmpeg/libopenmpt decoded the module; preview written to %s (%d bytes)" % (c["preview"], os.path.getsize(prev)))

    y = render(xm)
    say("  render peak %.1f dBFS (below 0 = the 12-channel mix does not clip at libopenmpt's default gain)" % db(np.max(np.abs(y))))
    r2 = subprocess.run(["ffmpeg", "-v", "error", "-f", "libmodplug", "-i", xm, "-f", "null", "-"],
                        stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    say("  second player library (libmodplug): %s" % ("also decodes it" if r2.returncode == 0 else
                                                       "not available or failed: " + r2.stderr.decode("latin1")[:80].strip()))
    stems = {p: smp.load(song.path(p, "mp3"), SR) for p in c["stems"]}
    n = max(len(v) for v in stems.values())
    ref = np.zeros(n)
    for v in stems.values():
        ref[:len(v)] += v

    def last_sound(x):
        e = np.abs(x)
        idx = np.where(e > 10 ** (-50 / 20.0) * e.max())[0]
        return idx[-1] / SR if len(idx) else 0.0

    say("")
    say("== whole song against the stems mix")
    say("  length: stems %.1f s (last sound %.1f s); module %.1f s (last sound %.1f s)" % (
        len(ref) / SR, last_sound(ref), len(y) / SR, last_sound(y)))
    er, ey = onset_env(ref), onset_env(y)
    say("  tempo from onsets: stems %.2f BPM, module %.2f BPM" % (tempo_of(er), tempo_of(ey)))
    lag, corr = best_lag(er, ey)
    say("  beat alignment over the whole song: module %+d ms against stems, onset correlation %.2f" % (lag * 10, corr))

    bar_rows = song.rpb * song.bpb
    sect_rows = bar_rows * c.get("bars_per_pattern", 4)
    total = song.total_rows
    beats = [song.row_time(r) for r in range(0, total + 1, song.rpb)]
    # module time of each row (follows the planned tempo) is within tolerance of row_time, so share edges
    cr, cy = beat_chroma(ref, beats), beat_chroma(y, beats)
    good, wrong, nb = chroma_match(cr, cy)
    say("  pitch content per beat (chroma cosine, 1.0 = same notes): %.2f over %d beats; "
        "%.2f if the module is deliberately transposed (wrong-key baseline)" % (good, nb, wrong))

    say("")
    say("== section by section (%d-bar sections)" % c.get("bars_per_pattern", 4))
    say("  bars      time      level stems/module (dB re. loudest)   onset lag  onset corr   chroma  wrong-key")
    starts = [0] + list(range(song.pickup, total, sect_rows))
    lv_r, lv_y = [], []
    rows_out = []
    for i, a in enumerate(starts):
        b = starts[i + 1] if i + 1 < len(starts) else total
        if b <= a:
            continue
        ta, tb = song.row_time(a), song.row_time(b)
        sr_, sy_ = ref[int(ta * SR):int(tb * SR)], y[int(ta * SR):int(tb * SR)]
        if len(sy_) < SR * 2 or len(sr_) < SR * 2:
            continue
        fa, fb = int(ta * 100), int(tb * 100)
        lg, cc = best_lag(er[fa:fb], ey[fa:fb], 25)
        ba, bb = a // song.rpb, b // song.rpb
        g, w, _ = chroma_match(cr[:, ba:bb], cy[:, ba:bb])
        lv_r.append(smp.rms(sr_))
        lv_y.append(smp.rms(sy_))
        rows_out.append((a, b, ta, tb, lg, cc, g, w))
    mr, my = max(lv_r), max(lv_y)
    for (a, b, ta, tb, lg, cc, g, w), r_, y_ in zip(rows_out, lv_r, lv_y):
        bar_a = (a - song.pickup) / bar_rows
        bar_b = (b - song.pickup) / bar_rows
        say("  %5.1f-%-5.1f %5.1f-%5.1f s   %6.1f / %6.1f                    %+4d ms     %.2f       %.2f    %.2f" % (
            bar_a, bar_b, ta, tb, db(r_ / mr), db(y_ / my), lg * 10, cc, g, w))
    diff = np.abs(db(np.array(lv_r) / mr) - db(np.array(lv_y) / my))
    say("  largest section level difference: %.1f dB" % diff.max())

    checks = c.get("part_checks", [])
    if checks:
        say("")
        say("== single parts against their own stems (beat chroma cosine; wrong-key baseline in brackets)")
        tmp = os.path.join(ROOT, "build", "xm")
        os.makedirs(tmp, exist_ok=True)
        for chk in checks:
            _, part_xm = build_xm.build(cfg_path, only=chk["channels"], out=os.path.join(tmp, "part.xm"))
            py = render(part_xm)
            pr = np.zeros(n)
            for p in chk["stems"]:
                pr[:len(stems[p])] += stems[p]
            kw = dict(fmin=chk.get("fmin", 55.0), fmax=chk.get("fmax", 2000.0))
            eo, ep = onset_env(pr), onset_env(py)
            lg, cc = best_lag(eo, ep)
            if chk.get("onsets_only"):
                say("  %-18s vs %-22s (unpitched) onsets %+d ms, correlation %.2f" % (
                    "+".join(chk["channels"]), "+".join(chk["stems"]), lg * 10, cc))
                continue
            g, w, nb = chroma_match(beat_chroma(pr, beats, **kw), beat_chroma(py, beats, **kw), chk.get("floor_db", -30))
            say("  %-18s vs %-22s chroma %.2f (%.2f) over %3d beats; onsets %+d ms, correlation %.2f" % (
                "+".join(chk["channels"]), "+".join(chk["stems"]), g, w, nb, lg * 10, cc))

    rep = os.path.splitext(prev)[0] + "_report.txt"
    open(rep, "w").write("\n".join(L) + "\n")
    print("report saved to", os.path.relpath(rep, ROOT))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
