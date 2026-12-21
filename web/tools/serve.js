// A small static server for trying the web build locally: web/site on http://localhost:8026,
// with the isolation headers GitHub Pages lacks (so the page need not go through sw.js) and
// byte ranges (the voice recordings are fetched a line at a time).
const http = require("http"), fs = require("fs"), path = require("path");
const root = path.join(__dirname, "..", "site"), port = +process.argv[2] || 8026;
const types = { ".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".wasm": "application/wasm", ".txt": "text/plain", ".png": "image/png" };
http.createServer((req, res) => {
  let p = decodeURIComponent(req.url.split("?")[0]);
  if (p.endsWith("/")) p += "index.html";
  const f = path.join(root, path.normalize(p).replace(/^(\.\.[\/\\])+/, ""));
  fs.stat(f, (err, st) => {
    if (err || !st.isFile()) { res.writeHead(404); return res.end("not found"); }
    const h = { "Content-Type": types[path.extname(f)] || "application/octet-stream", "Cross-Origin-Opener-Policy": "same-origin",
                "Cross-Origin-Embedder-Policy": "require-corp", "Cache-Control": "no-cache", "Accept-Ranges": "bytes" };
    const m = /bytes=(\d+)-(\d*)/.exec(req.headers.range || "");
    if (m) {
      const a = +m[1], b = m[2] ? +m[2] : st.size - 1;
      res.writeHead(206, Object.assign(h, { "Content-Range": `bytes ${a}-${b}/${st.size}`, "Content-Length": b - a + 1 }));
      fs.createReadStream(f, { start: a, end: b }).pipe(res);
    } else { res.writeHead(200, Object.assign(h, { "Content-Length": st.size })); fs.createReadStream(f).pipe(res); }
  });
}).listen(port, () => console.log("XMAS 2026 web on http://localhost:" + port + "/"));
