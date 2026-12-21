// Lists every line the program's voice can be asked to say, by running the web build itself in
// Node with /talklist (web/web_talker.c): writes web/tools/out/TALKLIST.TXT, one line each, no repeats.
// Then web/tools/talkdump (DOS, under DOSBox-X) has SBTALKER speak each one.
const fs = require("fs"), path = require("path"), vm = require("vm");
const site = path.join(__dirname, "..", "site"), out = path.join(__dirname, "out");
fs.mkdirSync(out, { recursive: true });
globalThis.onmessage = null;
globalThis.self = globalThis;
globalThis.postMessage = (m) => {
  if (m.type === "file" && m.name === "TALKLIST.TXT") {
    const lines = [...new Set(Buffer.from(m.data).toString("latin1").split("\n").filter(Boolean))];
    fs.writeFileSync(path.join(out, "TALKLIST.TXT"), lines.join("\r\n") + "\r\n", "latin1");
    console.log(lines.length + " lines, " + lines.reduce((n, l) => n + l.length, 0) + " characters");
  } else if (m.type === "log") console.log("  " + m.line);
  else if (m.type === "exit" || m.type === "crash") console.log(m.type, m.code !== undefined ? m.code : m.message);
};
vm.runInThisContext(fs.readFileSync(path.join(site, "worker.js"), "utf8"));
const files = {};
for (const n of ["XMAS.DAT", "PC.DAT", "GIFT.DAT", "FONTS.BIN", "XMAS.CFG", "SBTALKER.EXE", "XMASCAP.DRV"]) files[n] = new Uint8Array(fs.readFileSync(path.join(site, "data", n))).buffer;
const memory = new WebAssembly.Memory({ initial: 1024, maximum: 4096, shared: true });
WebAssembly.compile(fs.readFileSync(path.join(site, "xmas.wasm"))).then((module) =>
  globalThis.onmessage({ data: { type: "start", module, memory, files, args: ["/talklist"] } }));
