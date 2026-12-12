"""Instrument samples for the XM pipeline: cut from audio stems, or synthesised.

Everything works on mono float numpy arrays.  The public entry points return
(wave, rate, f0, loop) where f0 is the pitch in Hz the wave sounds at (None for
drums) and loop is (start, length) in samples or None.
"""
import subprocess
import numpy as np
from scipy.signal import resample_poly, butter, sosfiltfilt

WORK_SR = 44100
_cache = {}


def load(path, sr=WORK_SR):
    """Decode any audio file to mono float via ffmpeg."""
    key = (path, sr)
    if key not in _cache:
        raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-vn", "-ac", "1", "-ar", str(sr),
                              "-f", "s16le", "-"], stdout=subprocess.PIPE, check=True).stdout
        _cache[key] = np.frombuffer(raw, dtype="<i2").astype(np.float64) / 32768.0
    return _cache[key]


def rms(x):
    return float(np.sqrt(np.mean(x * x) + 1e-20)) if len(x) else 0.0


def midi_hz(m):
    return 440.0 * 2 ** ((m - 69) / 12.0)


def hz_midi(f):
    return 69 + 12 * np.log2(f / 440.0)


# ---------------------------------------------------------------- analysis

def periodicity(x, sr, f_expect):
    """Normalised autocorrelation near the expected period.
    Returns (strength 0..1, refined f0)."""
    x = x - np.mean(x)
    p0 = sr / f_expect
    lo, hi = int(p0 / 1.06), int(p0 * 1.06) + 2
    n = len(x) - hi
    if n < p0 * 3:
        return 0.0, f_expect
    a = x[:n]
    ea = np.dot(a, a) + 1e-12
    best, bl, vals = -1.0, lo, {}
    for lag in range(max(2, lo), hi + 1):
        b = x[lag:lag + n]
        v = np.dot(a, b) / np.sqrt(ea * (np.dot(b, b) + 1e-12))
        vals[lag] = v
        if v > best:
            best, bl = v, lag
    lagf = float(bl)
    if bl - 1 in vals and bl + 1 in vals:
        y0, y1, y2 = vals[bl - 1], vals[bl], vals[bl + 1]
        den = y0 - 2 * y1 + y2
        if abs(den) > 1e-12:
            lagf = bl + 0.5 * (y0 - y2) / den
    # guard against the real pitch being an octave up (half period equally good)
    half = int(round(bl / 2))
    if half > 2:
        b = x[half:half + n]
        if np.dot(a, b) / np.sqrt(ea * (np.dot(b, b) + 1e-12)) > 0.9 * best:
            best *= 0.5
    return float(max(best, 0.0)), sr / lagf


def find_onset(x, sr, t, search=0.06):
    """Sample index where the sound near time t really starts."""
    a = max(0, int((t - search) * sr))
    b = min(len(x), int((t + search) * sr))
    seg = np.abs(x[a:b])
    if not len(seg):
        return a
    win = max(1, int(0.003 * sr))
    env = np.convolve(seg, np.ones(win) / win, mode="same")
    d = np.diff(env, prepend=env[0])
    k = int(np.argmax(d))                       # steepest rise
    thr = 0.15 * env[min(len(env) - 1, k + win * 3)]
    while k > 0 and env[k] > thr:
        k -= 1
    return a + max(0, k - int(0.002 * sr))


# ---------------------------------------------------------------- picking notes from stems

def pick_note(audio, sr, cands, others, min_len=0.25, want_len=0.5, report=None, label=""):
    """Choose the cleanest single note.

    cands:  [(t_start, t_end, midi_pitch)] notes of the wanted part
    others: [(t_start, t_end, midi_pitch)] every note transcribed from the same stem
    Returns (t_start, t_end, pitch, f0, score) or None.
    """
    peak = np.percentile(np.abs(audio), 99.9) + 1e-9
    best = None
    for (s, e, p) in cands:
        if e - s < min_len:
            continue
        w_end = min(e, s + want_len)
        clash = 0.0
        for (os_, oe, op) in others:
            if op == p and abs(os_ - s) < 0.08:
                continue                        # the same note seen by a twin track
            ov = min(oe, w_end) - max(os_, s - 0.05)
            if ov > 0.03:
                clash += ov
        if clash > 0.15 * (w_end - s):
            continue
        a, b = int((s + 0.07) * sr), int(min(w_end, s + 0.07 + 0.2) * sr)
        seg = audio[a:b]
        if len(seg) < 0.08 * sr:
            continue
        strength, f0 = periodicity(seg, sr, midi_hz(p))
        loud = rms(seg) / peak
        score = strength * min(1.0, loud * 8) ** 0.5 * min(1.0, (e - s) / want_len) ** 0.5 / (1 + 4 * clash)
        if best is None or score > best[4]:
            best = (s, e, p, f0, score, strength, loud)
    if report is not None:
        if best:
            report.append("  %-10s note MIDI %d at %.2f s, %.2f s long, periodicity %.2f, level %.3f, f0 %.1f Hz" % (
                label, best[2], best[0], best[1] - best[0], best[5], best[6], best[3]))
        else:
            report.append("  %-10s no clean note found" % label)
    return best[:5] if best else None


def pick_hit(audio, sr, hits, all_hits, want_len, report=None, label=""):
    """Choose the most isolated drum hit.  hits/all_hits are onset times (s)."""
    all_hits = np.array(sorted(all_hits))
    peak = np.percentile(np.abs(audio), 99.9) + 1e-9
    best = None
    for t in hits:
        after = all_hits[all_hits > t + 0.03]
        before = all_hits[all_hits < t - 0.03]
        same = np.sum(np.abs(all_hits - t) <= 0.03) - 1
        gap_a = (after[0] - t) if len(after) else want_len * 2
        gap_b = (t - before[-1]) if len(before) else 1.0
        a = int(t * sr)
        seg = audio[max(0, a - int(0.01 * sr)):a + int(0.05 * sr)]
        if not len(seg):
            continue
        loud = np.max(np.abs(seg)) / peak
        score = min(1.0, gap_a / want_len) * min(1.0, gap_b / 0.2) ** 0.5 * min(1.0, loud * 1.5) / (1 + same)
        if best is None or score > best[1]:
            best = (t, score, gap_a, same, loud)
    if report is not None:
        if best:
            report.append("  %-10s hit at %.2f s, %.0f ms clear after it, %d simultaneous, level %.2f" % (
                label, best[0], best[2] * 1000, best[3], best[4]))
        else:
            report.append("  %-10s no hit found" % label)
    return best


# ---------------------------------------------------------------- shaping

def to_rate(x, sr, rate):
    from math import gcd
    g = gcd(int(rate), int(sr))
    return resample_poly(x, int(rate) // g, int(sr) // g)


def fade(x, n_in=0, n_out=0):
    x = x.copy()
    if n_in:
        n_in = min(n_in, len(x))
        x[:n_in] *= np.linspace(0, 1, n_in)
    if n_out:
        n_out = min(n_out, len(x))
        x[-n_out:] *= np.linspace(1, 0, n_out) ** 2
    return x


def normalise(x, peak=0.97):
    m = np.max(np.abs(x)) + 1e-12
    return x * (peak / m)


def make_loop(x, sr, f0, start_t=0.12, loop_t=0.08, xfade_t=0.02):
    """Find a loop of a whole number of periods after the attack and crossfade it.
    Returns (wave cut at the loop end, (loop_start, loop_len))."""
    period = sr / f0
    k = max(1, int(round(loop_t * f0)))
    L = int(round(k * period))
    xf = min(int(xfade_t * sr), L // 2)
    s0 = max(int(start_t * sr), xf + 1)
    if s0 + 2 * L + 1 > len(x):
        s0 = max(xf + 1, len(x) - 2 * L - 1)
    if s0 + L + 1 > len(x) or s0 <= xf:
        raise ValueError("note too short to loop")
    best, bs = None, s0
    w = min(L, int(3 * period))
    for s in range(s0, min(s0 + int(2 * period) + 1, len(x) - L - w)):
        err = np.sum((x[s:s + w] - x[s + L:s + L + w]) ** 2)
        # also prefer equal loudness at both ends
        err += 0.5 * (rms(x[s:s + w]) - rms(x[s + L:s + L + w])) ** 2 * w
        if best is None or err < best:
            best, bs = err, s
    s = bs
    y = x[:s + L].copy()
    # crossfade the loop tail into the material just before the loop start
    ramp = np.linspace(0, 1, xf)
    y[s + L - xf:s + L] = y[s + L - xf:s + L] * (1 - ramp) + x[s - xf:s] * ramp
    return y, (s, L)


def cut_note(audio, sr, pick, rate, sustain=True, max_len=0.6, loop_t=0.08, attack_t=0.12):
    """Cut the picked note, resample to `rate`, loop it if sustained."""
    s, e, p, f0, _ = pick
    a = find_onset(audio, sr, s)
    b = min(len(audio), int(min(e + 0.05, s + max_len) * sr))
    x = to_rate(audio[a:b], sr, rate)
    x = fade(x, n_in=int(0.002 * rate))
    if sustain:
        x, loop = make_loop(x, rate, f0, start_t=attack_t, loop_t=loop_t)
        return normalise(x), rate, f0, loop
    x = fade(x, n_out=int(len(x) * 0.35))
    return normalise(x), rate, f0, None


def cut_hit(audio, sr, t, rate, length, highpass=None):
    a = find_onset(audio, sr, t, search=0.03)
    x = audio[a:a + int(length * sr)]
    if highpass:
        x = sosfiltfilt(butter(4, highpass, "hp", fs=sr, output="sos"), x)
    x = to_rate(x, sr, rate)
    x = fade(x, n_in=int(0.0005 * rate), n_out=int(len(x) * 0.4))
    return normalise(x), rate, None, None


# ---------------------------------------------------------------- synthesis

def _cycle(harm, n):
    """One period of n samples from {harmonic number: (amplitude, phase)}."""
    t = np.arange(n) / n
    x = np.zeros(n)
    for h, (amp, ph) in harm.items():
        if h < n / 2.2:
            x += amp * np.sin(2 * np.pi * (h * t + ph))
    return x


def synth_lead(rate=16726):
    """Soft pulse lead, the instrumental stand-in for a voice: a short
    band-limited pulse loop (vibrato and echo are added by the module)."""
    n, k = 256, 8                               # 8 periods in a 256-sample loop: C5
    f0 = k * rate / n
    t = np.arange(n) / n
    x = np.zeros(n)
    for h in range(1, 14):
        amp = np.sin(np.pi * h * 0.31) / h      # 31% pulse spectrum
        amp *= 1.0 / (1 + (h / 6.0) ** 2)       # soften the top
        x += amp * np.sin(2 * np.pi * h * k * t)
    return normalise(x), rate, f0, (0, n)


def synth_pad(rate=16726):
    """String-ensemble pad: detuned saw sets built in the frequency domain so
    the long loop is seamless (the detune beats repeat once per loop)."""
    n, k = 8192, 128                            # 128 periods: C4
    f0 = k * rate / n
    t = np.arange(n) / n
    rng = np.random.RandomState(7)
    x = np.zeros(n)
    for h in range(1, 26):
        amp = (1.0 / h) / (1 + (h / 7.0) ** 2)
        d = max(1, int(round(h * 0.8)))
        for off, g in ((0, 1.0), (d, 0.7), (-d, 0.7), (2 * d, 0.3)):
            x += g * amp * np.sin(2 * np.pi * ((h * k + off) * t + rng.rand()))
    return normalise(x), rate, f0, (0, n)


def synth_bass(rate=11025):
    f0 = midi_hz(36)
    n = 2048
    k = int(round(n * f0 / rate))
    f0 = k * rate / n
    t = np.arange(n) / n
    x = np.zeros(n)
    for h in range(1, 20):
        amp = (1.0 / h) / (1 + (h / 5.0) ** 2)
        x += amp * np.sin(2 * np.pi * h * k * t)
    return normalise(x), rate, f0, (0, n)


def synth_pluck(rate=16726, midi=72, length=0.45):
    """Karplus-Strong string."""
    f0 = midi_hz(midi)
    p = int(round(rate / f0))
    f0 = rate / p
    rng = np.random.RandomState(3)
    buf = rng.uniform(-1, 1, p)
    buf = np.convolve(buf, [0.25, 0.5, 0.25], mode="same")
    n = int(length * rate)
    out = np.zeros(n)
    for i in range(n):
        out[i] = buf[i % p]
        buf[i % p] = 0.996 * 0.5 * (buf[i % p] + buf[(i + 1) % p])
    return normalise(fade(out, n_out=n // 3)), rate, f0, None


def synth_flute(rate=16726):
    f0 = midi_hz(72)
    n = 2048
    k = int(round(n * f0 / rate))
    f0 = k * rate / n
    t = np.arange(n) / n
    x = np.sin(2 * np.pi * k * t) + 0.25 * np.sin(2 * np.pi * 2 * k * t) + 0.08 * np.sin(2 * np.pi * 3 * k * t)
    rng = np.random.RandomState(5)
    breath = rng.normal(0, 1, n)
    spec = np.fft.rfft(breath)
    spec[:k * 2] = 0
    spec[k * 8:] = 0
    x = x + 0.25 * normalise(np.fft.irfft(spec, n))
    y = np.concatenate([x * np.minimum(1, np.arange(n) / 600.0), x])
    return normalise(y), rate, f0, (n, n)


def synth_drum(kind, rate=16726):
    rng = np.random.RandomState(11)
    if kind == "kick":
        n = int(0.22 * rate)
        t = np.arange(n) / rate
        f = 45 + 110 * np.exp(-t * 28)
        x = np.sin(2 * np.pi * np.cumsum(f) / rate) * np.exp(-t * 14)
    elif kind in ("snare", "clap"):
        n = int(0.2 * rate)
        t = np.arange(n) / rate
        noise = rng.normal(0, 1, n)
        noise = sosfiltfilt(butter(2, 900 if kind == "snare" else 1200, "hp", fs=rate, output="sos"), noise)
        x = noise * np.exp(-t * 22) + (0.6 * np.sin(2 * np.pi * 190 * t) * np.exp(-t * 30) if kind == "snare" else 0)
    elif kind in ("hat", "crash"):
        n = int((0.06 if kind == "hat" else 0.9) * rate)
        t = np.arange(n) / rate
        noise = rng.normal(0, 1, n)
        noise = sosfiltfilt(butter(4, min(5000, rate * 0.3), "hp", fs=rate, output="sos"), noise)
        x = noise * np.exp(-t * (60 if kind == "hat" else 4.5))
    else:
        raise ValueError(kind)
    return normalise(fade(x, n_out=len(x) // 4)), rate, None, None


SYNTH = {
    "lead": synth_lead, "pad": synth_pad, "bass": synth_bass, "pluck": synth_pluck, "flute": synth_flute,
    "kick": lambda rate=16726: synth_drum("kick", rate), "snare": lambda rate=16726: synth_drum("snare", rate),
    "clap": lambda rate=16726: synth_drum("clap", rate), "hat": lambda rate=16726: synth_drum("hat", rate),
    "crash": lambda rate=11025: synth_drum("crash", rate),
}


# ---------------------------------------------------------------- to XM

def tuning(rate, f0):
    """(relative note, finetune) so that the XM note for MIDI pitch m plays f0-pitched
    material at the frequency of m.  Drums (f0 None) play at their own rate on C-4."""
    if f0 is None:
        semis = 12 * np.log2(rate / 8363.0)
    else:
        semis = 12 * np.log2(rate / 8363.0) - (hz_midi(f0) - 60)
    rel = int(np.floor(semis + 0.5))
    fine = int(round((semis - rel) * 128))
    if fine > 127:
        rel, fine = rel + 1, fine - 256
    return rel, max(-128, min(127, fine))


def quantise(x, bits=8):
    if bits == 8:
        return np.clip(np.round(x * 127), -128, 127).astype(int).tolist()
    return np.clip(np.round(x * 32767), -32768, 32767).astype(int).tolist()
