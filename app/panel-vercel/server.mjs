import fs from "node:fs/promises";
import http from "node:http";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { loadLocalEnv } from "./lib/env.mjs";
import { handleIngest, handleState } from "./lib/readings.mjs";

loadLocalEnv();

const root = path.dirname(fileURLToPath(import.meta.url));
const pub = path.resolve(root, "public");
const types = {
  ".html": "text/html; charset=utf-8",
  ".js": "text/javascript; charset=utf-8",
  ".css": "text/css; charset=utf-8",
};

function sendJson(res, out) {
  const headers = {
    "content-type": "application/json; charset=utf-8",
    "cache-control": "no-store",
    "access-control-allow-origin": "*",
    "access-control-allow-headers": "Content-Type, X-PT-Ingest",
    "access-control-allow-methods": "GET, POST, OPTIONS",
  };
  if (out.status === 204) {
    res.writeHead(204, headers);
    res.end();
    return;
  }
  res.writeHead(out.status, headers);
  res.end(JSON.stringify(out.body));
}

async function readBody(req, max = 4096) {
  const chunks = [];
  let total = 0;
  for await (const chunk of req) {
    total += chunk.length;
    if (total > max) {
      req.resume();
      return { overflow: true, text: "" };
    }
    chunks.push(chunk);
  }
  return { overflow: false, text: Buffer.concat(chunks).toString("utf8") };
}

const server = http.createServer(async (req, res) => {
  const url = new URL(req.url || "/", "http://127.0.0.1");
  try {
    if (url.pathname === "/api/ingest") {
      const raw = req.method === "POST" ? await readBody(req) : { overflow: false, text: "" };
      const out = await handleIngest({
        method: req.method || "GET",
        headers: req.headers,
        raw: raw.text,
        overflow: raw.overflow,
      });
      sendJson(res, out);
      console.log(`${req.method} ${url.pathname} ${out.status}`);
      return;
    }
    if (url.pathname === "/api/state") {
      const out = await handleState({ method: req.method || "GET" });
      sendJson(res, out);
      console.log(`${req.method} ${url.pathname} ${out.status}`);
      return;
    }
    const rel = url.pathname === "/" ? "index.html" : url.pathname.replace(/^\/+/, "");
    const file = path.resolve(pub, rel);
    if (file !== pub && !file.startsWith(pub + path.sep)) {
      res.writeHead(403);
      res.end();
      return;
    }
    const body = await fs.readFile(file);
    const ext = path.extname(file);
    res.writeHead(200, {
      "content-type": types[ext] || "application/octet-stream",
      "cache-control": "no-cache",
    });
    res.end(body);
  } catch (err) {
    if (err && err.code === "ENOENT") {
      res.writeHead(404, { "content-type": "text/plain; charset=utf-8" });
      res.end("no existe");
      return;
    }
    console.log(`${req.method} ${url.pathname} 500`);
    res.writeHead(500, { "content-type": "text/plain; charset=utf-8" });
    res.end("error");
  }
});

const port = Number(process.env.PORT || 4173);
const isMain = process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url);
if (isMain) {
  server.listen(port, "127.0.0.1", () => {
    console.log(`escuchando ${port}`);
  });
}
