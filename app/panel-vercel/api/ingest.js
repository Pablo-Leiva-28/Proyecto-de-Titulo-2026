import { loadLocalEnv } from "../lib/env.mjs";
import { handleIngest, readRaw } from "../lib/readings.mjs";

loadLocalEnv();

export const config = { api: { bodyParser: false } };

function send(res, out) {
  res.setHeader("Access-Control-Allow-Origin", "*");
  res.setHeader("Access-Control-Allow-Headers", "Content-Type, X-PT-Ingest");
  res.setHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  res.setHeader("Cache-Control", "no-store");
  if (out.status === 204) {
    res.status(204).end();
    return;
  }
  res.status(out.status).json(out.body);
}

export default async function handler(req, res) {
  const raw = req.method === "POST" ? await readRaw(req) : { overflow: false, text: "" };
  const out = await handleIngest({
    method: req.method,
    headers: req.headers,
    raw: raw.text,
    overflow: raw.overflow,
  });
  send(res, out);
}
