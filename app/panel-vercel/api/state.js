import { loadLocalEnv } from "../lib/env.mjs";
import { handleState } from "../lib/readings.mjs";

loadLocalEnv();

function send(res, out) {
  res.setHeader("Access-Control-Allow-Origin", "*");
  res.setHeader("Access-Control-Allow-Methods", "GET, OPTIONS");
  res.setHeader("Cache-Control", "no-store");
  if (out.status === 204) {
    res.status(204).end();
    return;
  }
  res.status(out.status).json(out.body);
}

export default async function handler(req, res) {
  const out = await handleState({ method: req.method });
  send(res, out);
}
