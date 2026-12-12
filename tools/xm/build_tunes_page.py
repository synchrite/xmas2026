"""Build the tune test page for GitHub Pages: docs/tunes.html and docs/tunes/.

    python tools/xm/build_tunes_page.py

The page plays every tape tune on each of the four devices, using the DOS driver itself
(tools/xm/dos/midiplay.c) compiled to WebAssembly:
  AdLib / Sound Blaster 16   the driver's FM output into the Nuked-OPL3 chip emulator
  Roland SC-55               the driver's MIDI output into a SoundFont synth (SpessaSynth) with
                             the GeneralUser GS SoundFont: a stand-in, not a real SC-55
  Roland MT-32               the driver's MIDI output into the Munt emulator; it needs the
                             MT-32's ROM files, which are Roland's and are NOT in this project:
                             the visitor loads their own copies, which stay in their browser

Needs in build/third_party (not in git; see docs/XM_TUNES.md, "Tune test page"):
  nuked-opl3/         opl3.c, opl3.h, LICENSE                    Nuked-OPL3, LGPL 2.1
  spessasynth/package spessasynth_core 4.x from npm              Apache-2.0
  generaluser-gs/     GeneralUser-GS.sf2, LICENSE.txt            GeneralUser GS licence v2.0
  munt/munt-master    the Munt source tree (mt32emu)             LGPL 2.1 or later
"""
import base64
import glob
import json
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, "tools"))
import build_player    # noqa: E402  (strip_custom)
import fm_table        # noqa: E402
import smf             # noqa: E402

TP = os.path.join(ROOT, "build", "third_party")
WEB = os.path.join(HERE, "web")
OUT = os.path.join(ROOT, "docs", "tunes")
BUILD = os.path.join(ROOT, "build", "web")
MUNT = os.path.join(TP, "munt", "munt-master", "mt32emu")


def zig(args, out):
    for attempt in (1, 2):                       # zig's cache sometimes trips over itself: once more
        r = subprocess.run(["zig"] + args + ["-o", out], capture_output=True, text=True)
        if r.returncode == 0 and os.path.exists(out):
            break
    else:
        sys.exit("zig failed:\n" + r.stderr[-3000:])
    data = build_player.strip_custom(open(out, "rb").read())
    return data


def build_wasm():
    os.makedirs(BUILD, exist_ok=True)
    dos = os.path.join(HERE, "dos")
    nuked = os.path.join(TP, "nuked-opl3")
    tune = zig(["cc", "-target", "wasm32-wasi", "-O2", "-w", "-mexec-model=reactor", "-DMID_FULL_GM",
                "-I", os.path.join(dos, "mock"), "-I", dos, "-I", nuked,
                os.path.join(WEB, "tune_glue.c"), os.path.join(dos, "midiplay.c"), os.path.join(nuked, "opl3.c")],
               os.path.join(BUILD, "tune.wasm"))
    cfg = os.path.join(BUILD, "mt32cfg")
    os.makedirs(cfg, exist_ok=True)
    open(os.path.join(cfg, "config.h"), "w").write(
        "/* config.h for the browser build of libmt32emu (written by tools/xm/build_tunes_page.py). */\n"
        "#ifndef MT32EMU_CONFIG_H\n#define MT32EMU_CONFIG_H\n#define MT32EMU_VERSION \"2.8.6\"\n"
        "#define MT32EMU_VERSION_MAJOR 2\n#define MT32EMU_VERSION_MINOR 8\n#define MT32EMU_VERSION_PATCH 6\n"
        "#define MT32EMU_EXPORTS_TYPE 0\n#define MT32EMU_WITH_VERSION_TAGGING 0\n#endif\n")
    src = os.path.join(MUNT, "src")
    srcs = [f for f in glob.glob(os.path.join(src, "*.cpp")) if not f.endswith("FileStream.cpp")]
    srcs += glob.glob(os.path.join(src, "sha1", "*.cpp")) + [os.path.join(src, "srchelper", "InternalResampler.cpp")]
    srcs += glob.glob(os.path.join(src, "srchelper", "srctools", "src", "*.cpp"))
    mt32 = zig(["c++", "-target", "wasm32-wasi", "-O2", "-w", "-mexec-model=reactor", "-fno-exceptions",
                "-DMT32EMU_WITH_INTERNAL_RESAMPLER", "-I", cfg, "-I", src,
                "-I", os.path.join(src, "srchelper", "srctools", "include"), os.path.join(WEB, "mt32_glue.cpp")] + srcs,
               os.path.join(BUILD, "mt32.wasm"))
    return tune, mt32


def tunes():
    rows = {r["name"]: r for r in fm_table.table(True)}
    out = []
    for path in sorted(glob.glob(os.path.join(fm_table.TUNES, "*.json"))):
        name = os.path.splitext(os.path.basename(path))[0]
        mid = os.path.join(fm_table.MIDI, name + ".mid")
        if not os.path.exists(mid):
            continue
        c = json.load(open(path, encoding="utf-8"))
        m = smf.read(mid)
        tj = os.path.join(ROOT, "build", "preview", "fm", name + "_targets.json")
        inst = {}
        if os.path.exists(tj):
            T = json.load(open(tj))["targets"]
            for t in T:
                inst[t] = "; ".join("%s: %s" % (r["part"], r["what"]) for r in T[t]["rows"])
        r = rows.get(name)
        place = "%s, side %s, no. %d" % (fm_table.TAPES[r["tape"]].title(), "AB"[r["side"]], r["slot"] + 1) if r else "preview only"
        if r and not r["approved"]:
            place += " (not approved)"
        out.append(dict(name=name, title=c["title"].title() if c["title"].isupper() else c["title"], style=c.get("style", ""),
                        place=place, seconds=round(m.seconds(m.end_tick), 1), inst=inst,
                        mid=base64.b64encode(open(mid, "rb").read()).decode("ascii")))
    out.sort(key=lambda t: (t["place"] == "preview only", t["place"]))
    return out


PAGE = r'''<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>XMAS 2026 tape tunes on four sound devices</title>
<script type="importmap">{"imports": {"stb-vorbis": "./tunes/stubs.js", "fflate": "./tunes/stubs.js"}}</script>
<style>
:root { --bg:#1b1410; --panel:#2a1f18; --ink:#f3e6d0; --dim:#b39c80; --amber:#ffb028; --line:#4a382b; }
* { box-sizing: border-box; }
body { margin:0; font:15px/1.45 system-ui, "Segoe UI", sans-serif; background:var(--bg); color:var(--ink); }
main { max-width: 880px; margin: 0 auto; padding: 20px 16px 130px; }
h1 { font-size: 22px; margin: 0 0 4px; } p { color: var(--dim); margin: 0 0 12px; } a { color: var(--amber); }
fieldset { border:1px solid var(--line); border-radius:8px; background:var(--panel); margin:0 0 14px; padding:10px 12px; }
legend { color:var(--dim); font-size:13px; letter-spacing:.06em; padding:0 6px; }
.dev { display:flex; flex-wrap:wrap; gap:6px 18px; } .dev label { cursor:pointer; white-space:nowrap; }
#devnote { margin:8px 0 0; font-size:13px; min-height:1.4em; }
#roms { display:none; margin-top:8px; font-size:13px; } #roms input { color:var(--dim); max-width:100%; }
.tune { display:grid; grid-template-columns:40px 1fr auto; gap:4px 10px; align-items:center; padding:9px 12px; border-bottom:1px solid var(--line); }
.tune:last-child { border-bottom:0; } .tune.playing { background:#3a2a1c; }
.tune button { width:34px; height:34px; border-radius:50%; border:1px solid var(--line); background:#1b1410; color:var(--amber); cursor:pointer; font-size:14px; }
.tune.playing button { background:var(--amber); color:#201508; }
.tune .t { font-weight:600; } .tune .w { color:var(--dim); font-size:13px; } .tune .len { color:var(--dim); font-variant-numeric:tabular-nums; }
.tune .inst { grid-column:2 / -1; color:var(--dim); font-size:12.5px; }
#list { border:1px solid var(--line); border-radius:8px; background:var(--panel); overflow:hidden; }
#bar { position:fixed; left:0; right:0; bottom:0; background:#120d0a; border-top:1px solid var(--line); padding:10px 16px; }
#bar .in { max-width:880px; margin:0 auto; display:grid; grid-template-columns:auto 1fr auto; gap:10px; align-items:center; }
#bar button { background:var(--amber); color:#201508; border:0; border-radius:6px; padding:8px 14px; font:inherit; font-weight:600; cursor:pointer; }
#now { white-space:nowrap; overflow:hidden; text-overflow:ellipsis; } #clock { color:var(--dim); font-variant-numeric:tabular-nums; }
#prog { grid-column:1 / -1; width:100%; accent-color:var(--amber); }
small { color:var(--dim); }
</style></head><body><main>
<h1>XMAS 2026 tape tunes on four sound devices</h1>
<p>Every tune the cassette deck plays, on each device the DOS program supports. The sound comes from the
program's own MIDI driver, compiled for the browser, so what you hear here is what the program sends to the card.
<a href="index.html">The program itself</a> &middot; <a href="player.html">Synth song player</a></p>
<fieldset><legend>SOUND DEVICE</legend>
<div class="dev">
<label><input type="radio" name="dev" value="2" checked> Sound Blaster 16 (OPL3 FM, 18 voices, stereo)</label>
<label><input type="radio" name="dev" value="1"> AdLib (OPL2 FM, 9 voices)</label>
<label><input type="radio" name="dev" value="3"> Roland SC-55 (General MIDI SoundFont)</label>
<label><input type="radio" name="dev" value="4"> Roland MT-32</label>
</div>
<p id="devnote"></p>
<div id="roms">The MT-32 emulator needs the two ROM files of a real MT-32. They belong to Roland and are not on this site.
If you have your own copies, choose them here; they stay in your browser and are not uploaded.<br>
Control ROM (64 KB, e.g. MT32_CONTROL.ROM): <input type="file" id="rom0"><br>
PCM ROM (512 KB, e.g. MT32_PCM.ROM): <input type="file" id="rom1"></div>
</fieldset>
<div id="list"></div>
<p style="margin-top:14px"><small>FM chip emulation: Nuked-OPL3 (LGPL 2.1). FM instruments: Freedoom (BSD 3-clause) and this project.
SoundFont synth: SpessaSynth (Apache-2.0). SoundFont: GeneralUser GS by S. Christian Collins. MT-32 emulation: Munt (LGPL 2.1 or later).
Licences and sources: <a href="tunes/NOTICE.txt">tunes/NOTICE.txt</a>. Not affiliated with or endorsed by Roland, Creative or AdLib.</small></p>
</main>
<div id="bar"><div class="in"><button id="pp">Play</button><div id="now">Pick a tune</div><div id="clock">0:00 / 0:00</div>
<input id="prog" type="range" min="0" max="1000" value="0"></div></div>
<script type="module">
import { loadDriver, TunePlayer, soundFontSink } from "./tunes/engine.js";
const TUNES = __TUNES__;
const KEY = { 1: "opl2", 2: "opl3", 3: "sc55", 4: "mt32" };
const NOTE = {
  1: "The nine-voice FM chip of the AdLib and early Sound Blasters. Pads and other extras play only when a voice is free.",
  2: "The FM chip of the Sound Blaster 16. Instruments use two voices, spread left and right.",
  3: "The General MIDI version, played through the GeneralUser GS SoundFont (about 31 MB, loaded once). A stand-in: a real SC-55 has its own samples.",
  4: "The MT-32 version, played by the Munt emulator once you have chosen your ROM files below.",
};
const $ = (id) => document.getElementById(id);
const fmt = (s) => Math.floor(s / 60) + ":" + String(Math.floor(s % 60)).padStart(2, "0");
const b64 = (s) => Uint8Array.from(atob(s), (c) => c.charCodeAt(0));
let ctx, node, player, device = 2, cur = -1, sf2, core, mt, roms = [null, null], busy = false;

function note(text) { $("devnote").textContent = text; }

async function fetchBytes(url, label) {
  const r = await fetch(url);
  if (!r.ok) throw new Error("could not load " + url);
  const total = Number(r.headers.get("content-length")) || 0, reader = r.body.getReader(), parts = [];
  let got = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    parts.push(value); got += value.length;
    if (label) note(label + " " + (total ? Math.round(got / total * 100) + " %" : Math.round(got / 1048576) + " MB"));
  }
  const out = new Uint8Array(got);
  let o = 0;
  for (const p of parts) { out.set(p, o); o += p.length; }
  return out;
}

async function sinkFor(dev) {
  if (dev === 3) {
    if (!core) core = await import("./tunes/spessasynth_core.js");
    if (!sf2) sf2 = (await fetchBytes("tunes/GeneralUser-GS.sf2", "Loading the SoundFont:")).buffer;
    const s = soundFontSink(core, sf2, ctx.sampleRate);
    await s.ready;
    return s;
  }
  if (dev === 4) {
    if (!roms[0] || !roms[1]) throw new Error("Choose both MT-32 ROM files first.");
    if (!mt) {
      mt = await loadDriver(await fetchBytes("tunes/mt32.wasm"));
      mt.msgPtr = mt.m_alloc(4096);
    }
    for (let i = 0; i < 2; i++) {
      const p = mt.m_alloc(roms[i].length);
      new Uint8Array(mt.memory.buffer).set(roms[i], p);
      if (!mt.m_rom(i, p, roms[i].length)) throw new Error("The " + (i ? "PCM" : "control") + " ROM file is not one the emulator knows.");
    }
    if (!mt.m_open(ctx.sampleRate)) throw new Error("The MT-32 emulator did not start with these ROM files.");
    return {
      message(m) { if (m.length > 4096) return; new Uint8Array(mt.memory.buffer).set(m, mt.msgPtr); mt.m_msg(mt.msgPtr, m.length); },
      render(left, right, start, count) {
        const o = new Float32Array(mt.memory.buffer, mt.m_render(count), count * 2);
        for (let i = 0; i < count; i++) { left[start + i] = o[2 * i]; right[start + i] = o[2 * i + 1]; }
      },
    };
  }
  return null;
}

async function start(i, from) {
  if (busy) return;
  busy = true;
  try {
    if (!ctx) {
      ctx = new (window.AudioContext || window.webkitAudioContext)();
      player = new TunePlayer(await loadDriver(await fetchBytes("tunes/tune.wasm")), ctx.sampleRate);
      node = ctx.createScriptProcessor(4096, 0, 2);
      node.onaudioprocess = (e) => {
        const L = e.outputBuffer.getChannelData(0), R = e.outputBuffer.getChannelData(1);
        if (player.device) player.render(L, R, L.length); else { L.fill(0); R.fill(0); }
      };
      node.connect(ctx.destination);
    }
    await ctx.resume();
    if (player.playing) player.stop();
    const sink = await sinkFor(device);
    if (!player.open(device, sink)) throw new Error("The device did not open.");
    if (!player.load(b64(TUNES[i].mid))) throw new Error("The tune could not be loaded.");
    player.play(from || 0);
    cur = i;
    note(NOTE[device]);
    window.tuneState = () => ({ device, tune: TUNES[cur].name, pos: player.pos, playing: player.playing });
  } catch (err) {
    note(err.message);
    if (player) player.playing = false;
  }
  busy = false;
  paint();
}

function paint() {
  document.querySelectorAll(".tune").forEach((el, i) => {
    el.classList.toggle("playing", i === cur && player && player.playing);
    el.querySelector("button").textContent = i === cur && player && player.playing ? "■" : "▶";
    el.querySelector(".inst").textContent = TUNES[i].inst[KEY[device]] || "";
  });
  $("pp").textContent = player && player.playing ? "Stop" : "Play";
  $("now").textContent = cur < 0 ? "Pick a tune" : TUNES[cur].title;
}

function build() {
  $("list").innerHTML = "";
  TUNES.forEach((t, i) => {
    const el = document.createElement("div");
    el.className = "tune";
    el.innerHTML = '<button aria-label="Play"></button><div><div class="t"></div><div class="w"></div></div><div class="len"></div><div class="inst"></div>';
    el.querySelector(".t").textContent = t.title;
    el.querySelector(".w").textContent = t.place + (t.style ? " · " + t.style + " style" : "");
    el.querySelector(".len").textContent = fmt(t.seconds);
    el.querySelector("button").onclick = () => { if (i === cur && player && player.playing) { player.stop(); paint(); } else start(i, 0); };
    $("list").appendChild(el);
  });
  paint();
}

document.querySelectorAll('input[name="dev"]').forEach((r) => r.onchange = () => {
  device = Number(r.value);
  $("roms").style.display = device === 4 ? "block" : "none";
  note(NOTE[device]);
  if (cur >= 0 && player && player.playing) start(cur, player.pos); else paint();
});
for (const i of [0, 1]) $("rom" + i).onchange = async (e) => {
  const f = e.target.files[0];
  roms[i] = f ? new Uint8Array(await f.arrayBuffer()) : null;
  if (device === 4 && roms[0] && roms[1] && cur >= 0) start(cur, player ? player.pos : 0);
};
$("pp").onclick = () => { if (player && player.playing) { player.stop(); paint(); } else start(cur < 0 ? 0 : cur, cur < 0 ? 0 : Math.min(player.pos, TUNES[cur].seconds - 1)); };
let dragging = false;
$("prog").oninput = () => { dragging = true; };
$("prog").onchange = () => { dragging = false; if (cur >= 0) start(cur, $("prog").value / 1000 * TUNES[cur].seconds); };
setInterval(() => {
  if (cur < 0 || !player) return;
  const len = TUNES[cur].seconds, pos = Math.min(player.pos, len);
  $("clock").textContent = fmt(pos) + " / " + fmt(len);
  if (!dragging) $("prog").value = Math.round(pos / len * 1000);
  if (!player.playing && $("pp").textContent === "Stop") paint();
}, 250);
note(NOTE[device]);
build();
</script></body></html>
'''

NOTICE = """XMAS 2026 tune test page: third-party parts in this folder

tune.wasm
  This project's DOS MIDI driver (tools/xm/dos/midiplay.c) with the Nuked-OPL3 chip emulator.
  Nuked-OPL3, Copyright (C) 2013-2020 Nuke.YKT, GNU Lesser General Public License 2.1
  (LICENSE-nuked-opl3.txt).  Source: https://github.com/nukeykt/Nuked-OPL3 ; the glue and build
  script are in this repository (tools/xm/web/tune_glue.c, tools/xm/build_tunes_page.py), so the
  module can be rebuilt with a changed emulator.
  FM instrument data from the Freedoom project, Copyright (c) 2001-2024 Contributors to the
  Freedoom project, BSD 3-clause (text in docs/XM_TUNES.md).

mt32.wasm
  libmt32emu from the Munt project 2.8.6, Copyright (C) 2003-2026 Dean Beeler, Jerome Fisher,
  Sergey V. Mikayev, GNU Lesser General Public License 2.1 or later (LICENSE-munt.txt).
  Source: https://github.com/munt/munt ; glue: tools/xm/web/mt32_glue.cpp.  It contains no ROM
  data.  The MT-32 ROM files are the property of Roland Corporation and are not distributed here.

spessasynth_core.js, rolldown-runtime-*.js
  spessasynth_core %(spessa)s by Spessasus, Apache License 2.0 (LICENSE-spessasynth.txt), unmodified.
  Source: https://github.com/spessasus/spessasynth_core

GeneralUser-GS.sf2
  GeneralUser GS by S. Christian Collins, unmodified, under its own licence
  (LICENSE-GeneralUser-GS.txt).  Source: https://github.com/mrbumpy409/GeneralUser-GS

This project is not affiliated with or endorsed by Roland Corporation, Creative Technology or AdLib.
"""


def main():
    for need in ("nuked-opl3/opl3.c", "spessasynth/package/dist/index.js", "generaluser-gs/GeneralUser-GS.sf2",
                 "munt/munt-master/mt32emu/src/Synth.cpp"):
        if not os.path.exists(os.path.join(TP, need)):
            sys.exit("missing build/third_party/%s: see docs/XM_TUNES.md, 'Tune test page'" % need)
    tune, mt32 = build_wasm()
    os.makedirs(OUT, exist_ok=True)
    open(os.path.join(OUT, "tune.wasm"), "wb").write(tune)
    open(os.path.join(OUT, "mt32.wasm"), "wb").write(mt32)
    sp = os.path.join(TP, "spessasynth", "package")
    version = json.load(open(os.path.join(sp, "package.json")))["version"]
    core = open(os.path.join(sp, "dist", "index.js"), encoding="utf-8").read()
    core = core.replace("//# sourceMappingURL=index.js.map", "")
    open(os.path.join(OUT, "spessasynth_core.js"), "w", encoding="utf-8", newline="\n").write(core)
    for f in glob.glob(os.path.join(sp, "dist", "rolldown-runtime-*.js")):
        shutil.copy(f, OUT)
    for f in ("engine.js", "stubs.js"):
        shutil.copy(os.path.join(WEB, f), OUT)
    shutil.copy(os.path.join(TP, "generaluser-gs", "GeneralUser-GS.sf2"), OUT)
    shutil.copy(os.path.join(TP, "generaluser-gs", "LICENSE.txt"), os.path.join(OUT, "LICENSE-GeneralUser-GS.txt"))
    shutil.copy(os.path.join(sp, "LICENSE"), os.path.join(OUT, "LICENSE-spessasynth.txt"))
    shutil.copy(os.path.join(MUNT, "COPYING.LESSER.txt"), os.path.join(OUT, "LICENSE-munt.txt"))
    lic = os.path.join(TP, "nuked-opl3", "LICENSE")
    if os.path.exists(lic):
        shutil.copy(lic, os.path.join(OUT, "LICENSE-nuked-opl3.txt"))
    open(os.path.join(OUT, "NOTICE.txt"), "w", newline="\n").write(NOTICE % dict(spessa=version))
    t = tunes()
    page = PAGE.replace("__TUNES__", json.dumps(t, separators=(",", ":")))
    open(os.path.join(ROOT, "docs", "tunes.html"), "w", encoding="utf-8", newline="\n").write(page)
    total = sum(os.path.getsize(os.path.join(OUT, f)) for f in os.listdir(OUT))
    print("tune page: docs/tunes.html (%d KB, %d tunes); docs/tunes/ %d files, %.1f MB (tune.wasm %d KB, mt32.wasm %d KB)" % (
        os.path.getsize(os.path.join(ROOT, "docs", "tunes.html")) // 1024, len(t), len(os.listdir(OUT)), total / 1048576.0,
        len(tune) // 1024, len(mt32) // 1024))


if __name__ == "__main__":
    main()
