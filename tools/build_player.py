#!/usr/bin/env python3
"""Build the standalone song player: docs/player.html.

The tape music engine (src/music.c) is compiled to WebAssembly with `zig cc` and
embedded, with the song book, in one self-contained HTML page.  It plays every
song on every tape exactly as the DOS program synthesises it (22050 Hz), and has
keep/drop ticks that produce a pick list.

  python tools/build_songs.py && python tools/build_player.py
"""
import base64, json, os, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WASM = os.path.join(ROOT, 'build', 'player.wasm')
SONGS = os.path.join(ROOT, 'assets', 'build', 'SONGS.BIN')
OUT = os.path.join(ROOT, 'docs', 'player.html')
# Indexed by the tape number src/music.c uses, so the player can ask the engine for a tape
# by the same number.  None is a tape the player leaves out: 8 is XMAS TALK, which is speech
# and has no synth songs to judge.
TAPES = ["CHRISTMAS 2026", "XMAS 8-BIT", "CHRISTMAS 16-BIT", "CHRISTMAS 80s", "CHINESE NEW YEAR",
         "RESTAURANT", "XMAS JAZZ", "XMAS ROCK", None, "BONUS STAGE", "TEA AND TINSEL"]


def leb(data, pos):
    n = shift = 0
    while True:
        b = data[pos]; pos += 1
        n |= (b & 0x7F) << shift; shift += 7
        if not b & 0x80:
            return n, pos


def strip_custom(wasm):
    """drop custom (name/debug) sections"""
    out, pos = bytearray(wasm[:8]), 8
    while pos < len(wasm):
        sid = wasm[pos]
        size, body = leb(wasm, pos + 1)
        if sid != 0:
            out += wasm[pos:body + size]
        pos = body + size
    return bytes(out)


def build_wasm():
    os.makedirs(os.path.dirname(WASM), exist_ok=True)
    cmd = ['zig', 'cc', '-target', 'wasm32-wasi', '-O2', '-w', '-mexec-model=reactor',
           '-I', os.path.join(ROOT, 'src'), os.path.join(ROOT, 'tools', 'player', 'glue.c'),
           os.path.join(ROOT, 'src', 'music.c'), os.path.join(ROOT, 'src', 'modplay.c'), '-o', WASM]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode or not os.path.exists(WASM):
        sys.exit('zig cc failed:\n' + r.stderr[-2000:])
    return strip_custom(open(WASM, 'rb').read())


PAGE = r'''<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>XMAS 2026 song player</title>
<style>
:root { --bg:#1b1410; --panel:#2a1f18; --ink:#f3e6d0; --dim:#b39c80; --amber:#ffb028; --line:#4a382b; --go:#7ec86a; }
* { box-sizing: border-box; }
body { margin:0; font:15px/1.45 system-ui, "Segoe UI", sans-serif; background:var(--bg); color:var(--ink); }
main { max-width: 860px; margin: 0 auto; padding: 20px 16px 120px; }
h1 { font-size: 22px; margin: 0 0 4px; } p.lead { color: var(--dim); margin: 0 0 16px; }
.tabs { display:flex; flex-wrap:wrap; gap:6px; margin-bottom:14px; }
.tabs button { background:var(--panel); color:var(--ink); border:1px solid var(--line); border-radius:6px; padding:7px 11px; cursor:pointer; font:inherit; }
.tabs button[aria-selected="true"] { background:var(--amber); color:#201508; border-color:var(--amber); font-weight:600; }
.side { background:var(--panel); border:1px solid var(--line); border-radius:8px; margin-bottom:12px; overflow:hidden; }
.side h2 { font-size:13px; letter-spacing:.08em; margin:0; padding:8px 12px; color:var(--dim); border-bottom:1px solid var(--line); }
.song { display:grid; grid-template-columns: 40px 1fr auto auto; gap:10px; align-items:center; padding:8px 12px; border-bottom:1px solid var(--line); }
.song:last-child { border-bottom:0; }
.song.playing { background:#3a2a1c; }
.song button.play { width:34px; height:34px; border-radius:50%; border:1px solid var(--line); background:#1b1410; color:var(--amber); cursor:pointer; font-size:14px; }
.song.playing button.play { background:var(--amber); color:#201508; }
.song .t { font-weight:600; } .song .len { color:var(--dim); font-variant-numeric: tabular-nums; }
.song label { color:var(--dim); display:flex; gap:5px; align-items:center; cursor:pointer; white-space:nowrap; }
.song input:checked + span { color: var(--go); }
#bar { position:fixed; left:0; right:0; bottom:0; background:#120d0a; border-top:1px solid var(--line); padding:10px 16px; }
#bar .in { max-width:860px; margin:0 auto; display:grid; grid-template-columns:auto 1fr auto; gap:12px; align-items:center; }
#bar button { background:var(--amber); color:#201508; border:0; border-radius:6px; padding:8px 14px; font:inherit; font-weight:600; cursor:pointer; }
#now { white-space:nowrap; overflow:hidden; text-overflow:ellipsis; } #clock { color:var(--dim); font-variant-numeric: tabular-nums; }
#prog { grid-column: 1 / -1; width:100%; accent-color: var(--amber); }
#picks { margin-top:18px; } #picks textarea { width:100%; height:150px; background:var(--panel); color:var(--ink); border:1px solid var(--line); border-radius:8px; padding:10px; font:13px/1.4 ui-monospace, Consolas, monospace; }
#picks button { margin-top:6px; background:var(--panel); color:var(--ink); border:1px solid var(--line); border-radius:6px; padding:7px 11px; cursor:pointer; font:inherit; }
small { color: var(--dim); }
#libbar { margin: 0 0 12px; } #libbar select { background:var(--panel); color:var(--ink); border:1px solid var(--line); border-radius:6px; padding:6px 8px; font:inherit; }
.rate { display:flex; gap:4px; } .rate button { background:#1b1410; color:var(--dim); border:1px solid var(--line); border-radius:6px; padding:4px 10px; cursor:pointer; font:inherit; }
.rate button.on.good { background:var(--go); color:#102008; border-color:var(--go); font-weight:600; } .rate button.on.bad { background:#b8503c; color:#fff; border-color:#b8503c; font-weight:600; }
</style></head><body><main>
<h1>XMAS 2026 song player</h1>
<p class="lead">Played by the same synth as the DOS program. <b>All songs</b> lets you try every song in any tape's style and mark the good ones; <b>Tapes</b> shows the tapes as they are now. Copy the pick list at the bottom and send it back.</p>
<div class="tabs" id="views"></div>
<div id="libbar" hidden><label>Play in the style of <select id="style"></select></label> <small>Mark each one <b>good</b> or <b>no</b>; a song can be good in one style and not another.</small></div>
<div class="tabs" id="tabs" role="tablist"></div>
<div id="sides"></div>
<div id="picks"><h2 style="font-size:16px">Pick list</h2><textarea id="picktext" readonly></textarea><br><button id="copy">Copy pick list</button> <small id="copied"></small></div>
</main>
<div id="bar"><div class="in"><button id="toggle">Play</button><div id="now">Nothing playing</div><div id="clock">0:00</div>
<input id="prog" type="range" min="0" max="1000" value="0" aria-label="Position in the song"></div></div>
<script>
const TAPES = __TAPES__;
const b64 = s => Uint8Array.from(atob(s), c => c.charCodeAt(0));
const WASM = b64("__WASM__"), SONGS = b64("__SONGS__");
let X, mem, ctx, node, playing = false, cur = null, tape = 0, loaded = [-1, -1];
const info = [];                       // [tape][side] -> [{title,start,len}]
let view = 'lib', style = 3, lib = [];  // song library: [{tune,title}]
let rate = {};
try { rate = JSON.parse(localStorage.getItem('xmas26rate') || '{}'); } catch (e) {}
const saveRate = () => { try { localStorage.setItem('xmas26rate', JSON.stringify(rate)); } catch (e) {} };
let keep = {};
try { keep = JSON.parse(localStorage.getItem('xmas26keep') || '{}'); } catch (e) {}   // storage may be unavailable
const save = () => { try { localStorage.setItem('xmas26keep', JSON.stringify(keep)); } catch (e) {} };
const fmt = s => Math.floor(s / 60) + ':' + String(Math.floor(s % 60)).padStart(2, '0');
function cstr(p) { const u = new Uint8Array(mem.buffer); let e = p; while (u[e]) e++; return new TextDecoder().decode(u.subarray(p, e)); }
function load(t, s) { if (loaded[0] !== t || loaded[1] !== s) { X.p_load(t, s); loaded = [t, s]; } }

async function boot() {
  const stub = new Proxy({}, { get: () => () => 0 });
  const { instance } = await WebAssembly.instantiate(WASM, { wasi_snapshot_preview1: stub, env: stub });
  X = instance.exports; mem = X.memory;
  if (X._initialize) X._initialize();
  const p = X.p_alloc(SONGS.length + 1);
  new Uint8Array(mem.buffer).set(SONGS, p);
  X.p_init(p, SONGS.length);
  for (let t = 0; t < TAPES.length; t++) {
    info[t] = [[], []];
    if (!TAPES[t]) continue;
    for (let s = 0; s < 2; s++) {
      X.p_load(t, s);
      const total = X.p_len(), list = [];
      for (let i = 0; i < 5; i++) list.push({ start: X.p_start(i) });
      list.forEach((e, i) => {
        e.len = (i < 4 ? list[i + 1].start : total) - e.start - 3;
        X.p_seek(e.start + 0.05); e.title = cstr(X.p_title());
      });
      info[t][s] = list;
    }
  }
  const nt = X.p_ntunes();
  for (let i = 0; i < nt; i++) lib.push({ tune: i, title: cstr(X.p_tune_name(i)) });
  for (let n = 1; n <= 16; n++) lib.push({ tune: 100 + n, title: 'ORIGINAL PENTATONIC TUNE #' + n });
  loaded = [-1, -1];
  X.p_play(0);
  const sel = document.getElementById('style');
  TAPES.forEach((n, t) => { if (!n) return; const o = document.createElement('option'); o.value = t; o.textContent = n; sel.appendChild(o); });
  sel.value = style; sel.onchange = () => { style = +sel.value; drawAll(); };
  drawAll();
}

function drawAll() {
  const v = document.getElementById('views'); v.innerHTML = '';
  [['lib', 'All songs'], ['tapes', 'Tapes as they are']].forEach(([k, n]) => {
    const b = document.createElement('button'); b.textContent = n; b.setAttribute('aria-selected', view === k);
    b.onclick = () => { view = k; drawAll(); }; v.appendChild(b);
  });
  document.getElementById('libbar').hidden = view !== 'lib';
  document.getElementById('tabs').hidden = view !== 'tapes';
  if (view === 'tapes') { drawTabs(); drawTape(); } else drawLib();
  drawPicks();
}
function drawLib() {
  const el = document.getElementById('sides'); el.innerHTML = '';
  const box = document.createElement('div'); box.className = 'side';
  box.innerHTML = '<h2>ALL SONGS, IN THE STYLE OF ' + TAPES[style] + '</h2>';
  lib.forEach(e => {
    const id = 'L' + e.tune + '|' + style, row = document.createElement('div');
    row.className = 'song' + (cur && cur.id === id ? ' playing' : '');
    const pb = document.createElement('button'); pb.className = 'play'; pb.textContent = cur && cur.id === id && playing ? '❚❚' : '▶';
    pb.setAttribute('aria-label', 'Play ' + e.title); pb.onclick = () => startLib(e);
    const tt = document.createElement('div'); tt.className = 't'; tt.textContent = e.title;
    const ln = document.createElement('div'); ln.className = 'len'; ln.textContent = cur && cur.id === id ? fmt(cur.e.len) : '';
    const rt = document.createElement('div'); rt.className = 'rate';
    [['good', 'good'], ['bad', 'no']].forEach(([k, n]) => {
      const b = document.createElement('button'); b.textContent = n; b.className = k + (rate[id] === k ? ' on' : '');
      b.onclick = () => { rate[id] = rate[id] === k ? undefined : k; saveRate(); drawAll(); };
      rt.appendChild(b);
    });
    row.append(pb, tt, ln, rt); box.appendChild(row);
  });
  el.appendChild(box);
}
function startLib(e) {
  audio(); ctx.resume();
  const id = 'L' + e.tune + '|' + style;
  if (cur && cur.id === id) { playing = !playing; X.p_play(playing ? 1 : 0); refresh(); return; }
  X.p_load_one(style, e.tune); loaded = [-1, -1];
  cur = { id, lib: true, t: style, e: { start: 0, len: Math.max(1, X.p_len() - 3), title: e.title } };
  playing = true; refresh();
}
function drawTabs() {
  const el = document.getElementById('tabs'); el.innerHTML = '';
  TAPES.forEach((n, t) => {
    if (!n) return;
    const b = document.createElement('button'); b.textContent = n; b.setAttribute('role', 'tab');
    b.setAttribute('aria-selected', t === tape); b.onclick = () => { tape = t; drawTabs(); drawTape(); };
    el.appendChild(b);
  });
}
function drawTape() {
  const el = document.getElementById('sides'); el.innerHTML = '';
  for (let s = 0; s < 2; s++) {
    const box = document.createElement('div'); box.className = 'side';
    box.innerHTML = '<h2>SIDE ' + 'AB'[s] + '</h2>';
    info[tape][s].forEach((e, i) => {
      const id = tape + '-' + s + '-' + i, row = document.createElement('div');
      row.className = 'song' + (cur && cur.id === id ? ' playing' : ''); row.dataset.id = id;
      const pb = document.createElement('button'); pb.className = 'play'; pb.textContent = cur && cur.id === id && playing ? '❚❚' : '▶';
      pb.setAttribute('aria-label', 'Play ' + e.title); pb.onclick = () => start(tape, s, i);
      const tt = document.createElement('div'); tt.className = 't'; tt.textContent = e.title;
      const ln = document.createElement('div'); ln.className = 'len'; ln.textContent = fmt(e.len);
      const lb = document.createElement('label'), cb = document.createElement('input'), sp = document.createElement('span');
      cb.type = 'checkbox'; cb.checked = keep[id] !== false; sp.textContent = 'keep';
      cb.onchange = () => { keep[id] = cb.checked; save(); drawPicks(); };
      lb.append(cb, sp); row.append(pb, tt, ln, lb); box.appendChild(row);
    });
    el.appendChild(box);
  }
}
function drawPicks() {
  const lines = [];
  if (view === 'lib') {
    const good = {}, bad = {};
    Object.keys(rate).forEach(k => {
      if (!rate[k]) return;
      const [a, st] = k.slice(1).split('|'), e = lib.find(x => x.tune === +a);
      if (!e) return;
      ((rate[k] === 'good' ? good : bad)[st] = (rate[k] === 'good' ? good : bad)[st] || []).push(e.title);
    });
    lines.push('RESTAURANT tape: keep as it is');
    TAPES.forEach((n, t) => { if (n && good[t]) lines.push('GOOD as ' + n + ': ' + good[t].join(', ')); });
    TAPES.forEach((n, t) => { if (n && bad[t]) lines.push('NO as ' + n + ': ' + bad[t].join(', ')); });
    document.getElementById('picktext').value = lines.join('\n');
    return;
  }
  TAPES.forEach((n, t) => { if (!n) return; for (let s = 0; s < 2; s++) {
    const k = [], d = [];
    info[t][s].forEach((e, i) => (keep[t + '-' + s + '-' + i] !== false ? k : d).push(e.title));
    lines.push(n + ' side ' + 'AB'[s] + '\n  keep: ' + (k.join(', ') || '-') + (d.length ? '\n  drop: ' + d.join(', ') : ''));
  } });
  document.getElementById('picktext').value = lines.join('\n');
}

function audio() {
  if (ctx) return;
  try { ctx = new AudioContext({ sampleRate: 22050 }); } catch (e) { ctx = new AudioContext(); }
  node = ctx.createScriptProcessor(2048, 0, 2);
  node.onaudioprocess = ev => {
    const L = ev.outputBuffer.getChannelData(0), R = ev.outputBuffer.getChannelData(1);
    if (!playing || !cur) { L.fill(0); R.fill(0); return; }
    let done = 0;
    while (done < L.length) {
      const n = Math.min(2048, L.length - done), p = X.p_render(n, ctx.sampleRate);
      const f = new Float32Array(mem.buffer, p, n * 2);
      for (let i = 0; i < n; i++) { L[done + i] = f[i * 2] * 1.6; R[done + i] = f[i * 2 + 1] * 1.6; }
      done += n;
    }
  };
  node.connect(ctx.destination);
}
function start(t, s, i) {
  audio(); ctx.resume();
  const id = t + '-' + s + '-' + i;
  if (cur && cur.id === id) { playing = !playing; X.p_play(playing ? 1 : 0); refresh(); return; }
  loaded = [-1, -1];
  load(t, s);
  const e = info[t][s][i];
  X.p_seek(e.start); cur = { id, t, s, i, e }; playing = true; refresh();
}
function refresh() {
  document.getElementById('toggle').textContent = playing ? 'Pause' : 'Play';
  document.getElementById('now').textContent = cur ? TAPES[cur.t] + (cur.lib ? ' style · ' : ' · side ' + 'AB'[cur.s] + ' · ') + cur.e.title : 'Nothing playing';
  if (view === 'tapes') drawTape(); else drawLib();
}
document.getElementById('toggle').onclick = () => { if (cur && cur.lib) { playing = !playing; X.p_play(playing ? 1 : 0); refresh(); } else if (cur) start(cur.t, cur.s, cur.i); else if (view === 'lib') startLib(lib[0]); else start(tape, 0, 0); };
document.getElementById('prog').oninput = ev => { if (cur) X.p_seek(cur.e.start + cur.e.len * ev.target.value / 1000); };
document.getElementById('copy').onclick = async () => {
  const ta = document.getElementById('picktext');
  try { await navigator.clipboard.writeText(ta.value); } catch (e) { ta.select(); document.execCommand('copy'); }
  document.getElementById('copied').textContent = 'Copied.';
};
setInterval(() => {
  if (!cur || !playing) return;
  const pos = X.p_pos() - cur.e.start;
  if (pos >= cur.e.len + 2.5 || X.p_ended()) {            // on to the next song
    const n = cur.lib ? 9 : cur.i + 1;
    if (n < 5) { cur = { id: cur.t + '-' + cur.s + '-' + n, t: cur.t, s: cur.s, i: n, e: info[cur.t][cur.s][n] }; refresh(); }
    else { playing = false; X.p_play(0); refresh(); }
    return;
  }
  document.getElementById('clock').textContent = fmt(Math.max(0, pos)) + ' / ' + fmt(cur.e.len);
  if (document.activeElement !== document.getElementById('prog')) document.getElementById('prog').value = Math.max(0, Math.min(1000, pos / cur.e.len * 1000));
}, 250);
boot();
</script></body></html>
'''


def main():
    if not os.path.exists(SONGS):
        sys.exit('run tools/build_songs.py first')
    wasm = build_wasm()
    page = (PAGE.replace('__TAPES__', json.dumps(TAPES))
            .replace('__WASM__', base64.b64encode(wasm).decode())
            .replace('__SONGS__', base64.b64encode(open(SONGS, 'rb').read()).decode()))
    open(OUT, 'w', encoding='utf8', newline='\n').write(page)
    print(f'player: {OUT} ({len(page) // 1024} KB; engine {len(wasm) // 1024} KB)')


if __name__ == '__main__':
    main()
