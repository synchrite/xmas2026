// Renders a tune on one device with the same engine the test page uses, to 16-bit stereo PCM.
//   node tools/xm/web/render_node.mjs tune.mid opl2|opl3|sc55 out.raw [rate]
// sc55 needs build/third_party/spessasynth (spessasynth_core) and build/third_party/generaluser-gs.
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { loadDriver, TunePlayer, soundFontSink } from "./engine.js";

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../../..");
const [mid, dev, outPath, rateArg] = process.argv.slice(2);
const rate = Number(rateArg || 44100);
const X = await loadDriver(fs.readFileSync(path.join(root, "build/web/tune.wasm")));
const player = new TunePlayer(X, rate);
let sink = null;
const log = [];
if (dev === "sc55") {
  const core = await import(pathToFileURL(path.join(root, "build/third_party/spessasynth/package/dist/index.js")).href);
  const sf = fs.readFileSync(path.join(root, "build/third_party/generaluser-gs/GeneralUser-GS.sf2"));
  sink = soundFontSink(core, sf.buffer.slice(sf.byteOffset, sf.byteOffset + sf.byteLength), rate);
  await sink.ready;
}
if (!player.open({ opl2: 1, opl3: 2, sc55: 3, mt32: 4 }[dev], sink)) throw new Error("device did not open");
if (!player.load(fs.readFileSync(mid))) throw new Error("not a format 0 MIDI file");
player.play(0);
const chunks = [];
const L = new Float32Array(4096), R = new Float32Array(4096);
let tail = 0, peak = 0, frames = 0;
while (tail < rate * 3 && frames < rate * 600) {
  if (!player.render(L, R, 4096)) tail += 4096;
  const pcm = new Int16Array(8192);
  for (let i = 0; i < 4096; i++) {
    peak = Math.max(peak, Math.abs(L[i]), Math.abs(R[i]));
    pcm[2 * i] = Math.max(-32768, Math.min(32767, Math.round(L[i] * 32767)));
    pcm[2 * i + 1] = Math.max(-32768, Math.min(32767, Math.round(R[i] * 32767)));
  }
  chunks.push(Buffer.from(pcm.buffer));
  frames += 4096;
}
fs.writeFileSync(outPath, Buffer.concat(chunks));
console.log(JSON.stringify({ device: dev, seconds: frames / rate, peak }));
