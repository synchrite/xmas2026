// Shared by the tune test page (docs/tunes.html) and the Node renderer (render_node.mjs):
// the DOS driver as WebAssembly, and the plumbing from its MIDI-port bytes to a synth.

export async function loadDriver(wasmBytes) {
  const stub = new Proxy({}, { get: () => () => 0 });
  const { instance } = await WebAssembly.instantiate(wasmBytes, { wasi_snapshot_preview1: stub, env: stub });
  const X = instance.exports;
  if (X._initialize) X._initialize();
  return X;
}

// Splits the driver's byte stream into complete MIDI messages (running status, system exclusive).
export class MidiSplitter {
  constructor() { this.status = 0; this.buf = []; this.sysex = null; }
  push(bytes, onMessage) {
    for (const b of bytes) {
      if (this.sysex) {
        this.sysex.push(b);
        if (b === 0xF7) { onMessage(Uint8Array.from(this.sysex)); this.sysex = null; }
      } else if (b === 0xF0) this.sysex = [b];
      else if (b & 0x80) { this.status = b; this.buf = []; }
      else {
        this.buf.push(b);
        const need = (this.status & 0xF0) === 0xC0 || (this.status & 0xF0) === 0xD0 ? 1 : 2;
        if (this.buf.length === need) { onMessage(Uint8Array.from([this.status, ...this.buf])); this.buf = []; }
      }
    }
  }
}

// One tune on one device.  sink: null for the FM chips (the driver renders its own sound), or
// { message(bytes), render(left, right, start, count) } for a synth fed from the MIDI port.
export class TunePlayer {
  constructor(X, rate) {
    this.X = X; this.rate = rate; this.device = 0; this.sink = null; this.split = new MidiSplitter();
    this.ptr = 0; this.len = 0; this.pos = 0; this.playing = false; this.acc = 0;
  }
  open(device, sink) {
    this.device = device; this.sink = sink;
    const ok = this.X.w_open(device, this.rate);
    this.drain();
    return ok;
  }
  load(bytes) {
    this.ptr = this.X.w_alloc(bytes.length);
    new Uint8Array(this.X.memory.buffer).set(bytes, this.ptr);
    this.len = bytes.length;
    const ok = this.X.w_play(this.ptr, this.len);
    this.X.w_stop();
    this.drain();
    this.pos = 0;
    return ok;
  }
  drain() {
    const n = this.X.w_mpu_take();
    if (n && this.sink) {
      const bytes = new Uint8Array(this.X.memory.buffer, this.X.w_mpu(), n).slice();
      this.split.push(bytes, (m) => this.sink.message(m));
    }
  }
  play(fromSeconds) {
    this.X.w_seek(Math.round(fromSeconds * 1000));
    this.drain();
    this.pos = fromSeconds; this.playing = true;
  }
  stop() { this.X.w_stop(); this.drain(); this.playing = false; }
  close() { this.X.w_close(); this.drain(); this.playing = false; }
  // Fills left/right (Float32Array) with `frames` frames.  Returns false once the tune has ended.
  render(left, right, frames) {
    const X = this.X;
    let done = 0;
    while (done < frames) {
      const k = Math.min(this.sink ? 128 : 4096, frames - done);
      if (this.sink) {
        if (this.playing) {
          this.acc += k * 1e6 / this.rate;
          const us = Math.floor(this.acc);
          this.acc -= us;
          X.w_advance(us);
          this.drain();
        }
        this.sink.render(left, right, done, k);
      } else {
        const p = X.w_render(k, this.playing ? 1 : 0);
        const out = new Float32Array(X.memory.buffer, p, k * 2);
        for (let i = 0; i < k; i++) { left[done + i] = out[2 * i]; right[done + i] = out[2 * i + 1]; }
      }
      if (this.playing) this.pos += k / this.rate;
      done += k;
    }
    if (this.playing && !X.w_playing()) this.playing = false;
    return this.playing;
  }
}

// SC-55 stand-in: the SpessaSynth SoundFont synthesizer (Apache-2.0) with a General MIDI / GS SoundFont.
export function soundFontSink(core, sf2ArrayBuffer, rate) {
  const synth = new core.SpessaSynthProcessor(rate, { eventsEnabled: false });
  synth.soundBankManager.addSoundBank(core.SoundBankLoader.fromArrayBuffer(sf2ArrayBuffer), "main");
  return {
    ready: synth.ready,
    message(m) { if (m[0] === 0xF0) synth.systemExclusive(m.subarray(1)); else synth.processMessage(m); },
    render(left, right, start, count) { left.fill(0, start, start + count); right.fill(0, start, start + count); synth.process(left, right, start, count); },
  };
}
