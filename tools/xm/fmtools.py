"""Shared helpers for the FM tune tools: build and run the host renderer (the real DOS
driver, dos/midiplay.c, playing into the Nuked-OPL3 chip emulator) and write MP3s."""
import json
import os
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
NUKED = os.path.join(ROOT, "build", "third_party", "nuked-opl3")
OUT = os.path.join(ROOT, "build", "xm")
RATE = 44100


def need_emulator():
    if not os.path.exists(os.path.join(NUKED, "opl3.c")):
        sys.exit("missing build/third_party/nuked-opl3/opl3.c and opl3.h (Nuked-OPL3, LGPL 2.1, "
                 "github.com/nukeykt/Nuked-OPL3): see docs/XM_TUNES.md, 'What the tools need'")


def exe(full=False):
    """Compile fmrender if it is older than its sources.  full: the whole General MIDI bank."""
    need_emulator()
    os.makedirs(OUT, exist_ok=True)
    out = os.path.join(OUT, "fmrender_gm.exe" if full else "fmrender.exe")
    dos = os.path.join(HERE, "dos")
    srcs = [os.path.join(HERE, "fmrender.c"), os.path.join(dos, "midiplay.c"), os.path.join(NUKED, "opl3.c")]
    deps = srcs + [os.path.join(dos, "oplbank_gm.h" if full else "oplbank.h"), os.path.join(dos, "midiplay.h")]
    if not os.path.exists(out) or os.path.getmtime(out) < max(os.path.getmtime(d) for d in deps):
        cmd = ["zig", "cc", "-O2", "-DMID_STATS"] + (["-DMID_FULL_GM"] if full else []) + \
              ["-I", os.path.join(dos, "mock"), "-I", dos, "-I", NUKED] + srcs + ["-o", out]
        if subprocess.run(cmd).returncode:       # zig's cache sometimes trips over itself: once more
            subprocess.run(cmd, check=True)
    return out


def render(mid, device, full=False, seek=None, keep=None):
    """-> (stats dict, float array [n, 2] in -1..1)."""
    raw = keep or os.path.join(OUT, "_render_%d.raw" % os.getpid())
    cmd = [exe(full), mid, raw, device, str(RATE)] + ([str(int(seek))] if seek is not None else [])
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError("fmrender failed on %s: %s" % (mid, r.stderr.strip()))
    stats = json.loads(r.stdout)
    y = np.fromfile(raw, dtype="<i2").astype(np.float64).reshape(-1, 2) / 32768.0
    if not keep:
        os.remove(raw)
    return stats, y


def mp3(y, path, gain_db=0.0):
    """Write an MP3 at a fixed gain (no loudness normalising: levels stay comparable)."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    pcm = np.clip(y * 10 ** (gain_db / 20.0), -1, 1)
    data = (pcm * 32767).astype("<i2").tobytes()
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "s16le", "-ar", str(RATE), "-ac", "2", "-i", "-",
                    "-b:a", "128k", path], input=data, check=True)


def loudness(y):
    """A simple loudness figure in dB: RMS of the loudest 95 % of 400 ms blocks (quiet
    passages and silence do not pull it down), after a gentle 100 Hz high-pass.  The two
    speakers are averaged by power, so a sound in one speaker counts 3 dB less than the
    same sound in both."""
    n = int(0.4 * RATE)
    if len(y) < n:
        return -120.0
    power = 0
    for c in range(y.shape[1]):
        m = y[:, c] - np.convolve(y[:, c], np.ones(441) / 441.0, mode="same")
        power = power + np.mean(m[:len(m) // n * n].reshape(-1, n) ** 2, axis=1) / y.shape[1]
    blocks = np.sort(np.sqrt(power))[::-1]
    top = blocks[:max(1, int(len(blocks) * 0.95))]
    top = top[top > top[0] * 0.1] if top[0] > 0 else top
    return 20 * np.log10(np.sqrt(np.mean(top ** 2)) + 1e-12)
