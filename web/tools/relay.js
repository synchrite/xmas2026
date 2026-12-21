// Serves the published site (default https://synchrite.github.io/xmas2026-web) on localhost with the
// isolation headers added, for checking the deployed files in a browser that cannot run sw.js.
const http = require("http"), base = (process.argv[3] || "https://synchrite.github.io/xmas2026-web").replace(/\/$/, ""), port = +process.argv[2] || 8027;
http.createServer(async (req, res) => {
  try {
    const h = {}; if (req.headers.range) h.range = req.headers.range;
    const r = await fetch(base + req.url, { headers: h });
    const out = { "Content-Type": r.headers.get("content-type") || "application/octet-stream", "Cross-Origin-Opener-Policy": "same-origin",
                  "Cross-Origin-Embedder-Policy": "require-corp", "Cache-Control": "no-cache" };
    if (r.headers.get("content-range")) out["Content-Range"] = r.headers.get("content-range");
    const b = Buffer.from(await r.arrayBuffer());
    out["Content-Length"] = b.length;
    res.writeHead(r.status, out); res.end(b);
  } catch (e) { res.writeHead(502); res.end(String(e)); }
}).listen(port, () => console.log("relay of " + base + " on http://localhost:" + port + "/"));
