import { timingSafeEqual } from "node:crypto";
import { readEnvelope, writeEnvelope } from "./store.mjs";

const MAX_BODY = 4096;

export function header(headers, name) {
  if (!headers) return "";
  if (typeof headers.get === "function") return headers.get(name) || headers.get(name.toLowerCase()) || "";
  const want = name.toLowerCase();
  for (const [key, value] of Object.entries(headers)) {
    if (key.toLowerCase() === want) return Array.isArray(value) ? String(value[0] ?? "") : String(value ?? "");
  }
  return "";
}

function keyOk(got, expect) {
  if (!expect || !got) return false;
  const a = Buffer.from(String(got));
  const b = Buffer.from(String(expect));
  if (a.length !== b.length) return false;
  return timingSafeEqual(a, b);
}

export async function readRaw(req, max = MAX_BODY) {
  if (req.body != null && req.body !== "") {
    const text = typeof req.body === "string" ? req.body : JSON.stringify(req.body);
    if (Buffer.byteLength(text) > max) return { overflow: true, text: "" };
    return { overflow: false, text };
  }
  const chunks = [];
  let total = 0;
  for await (const chunk of req) {
    const buf = Buffer.isBuffer(chunk) ? chunk : Buffer.from(chunk);
    total += buf.length;
    if (total > max) {
      if (typeof req.resume === "function") req.resume();
      return { overflow: true, text: "" };
    }
    chunks.push(buf);
  }
  return { overflow: false, text: Buffer.concat(chunks).toString("utf8") };
}

export async function handleIngest({ method, headers, raw, overflow }) {
  if (method === "OPTIONS") return { status: 204, body: {} };
  if (method !== "POST") return { status: 405, body: { ok: false } };
  if (overflow || raw == null) return { status: 413, body: { ok: false } };
  if (!keyOk(header(headers, "x-pt-ingest"), process.env.INGEST_KEY || "")) {
    return { status: 401, body: { ok: false } };
  }
  const text = String(raw).trim();
  if (text.length < 2 || Buffer.byteLength(text) > MAX_BODY) return { status: 413, body: { ok: false } };
  let parsed;
  try {
    parsed = JSON.parse(text);
  } catch {
    return { status: 400, body: { ok: false } };
  }
  if (!parsed || typeof parsed !== "object" || Array.isArray(parsed) || parsed.node !== "acuatico") {
    return { status: 400, body: { ok: false } };
  }
  try {
    await writeEnvelope({ receivedAt: new Date().toISOString(), body: text });
  } catch (err) {
    console.error(err);
    return { status: 503, body: { ok: false, reply: "no se pudo guardar la lectura" } };
  }
  return { status: 200, body: { ok: true } };
}

export async function handleState({ method }) {
  if (method === "OPTIONS") return { status: 204, body: {} };
  if (method !== "GET") return { status: 405, body: { ok: false } };
  const envelope = await readEnvelope();
  if (!envelope || typeof envelope.body !== "string") {
    return { status: 200, body: { ok: true, state: null, received_at: null, age_s: null } };
  }
  let state = null;
  try {
    state = JSON.parse(envelope.body);
  } catch {
    state = null;
  }
  const receivedMs = Date.parse(envelope.receivedAt);
  const ageS = Number.isFinite(receivedMs) ? Math.max(0, Math.round((Date.now() - receivedMs) / 1000)) : null;
  return {
    status: 200,
    body: { ok: true, state, received_at: envelope.receivedAt || null, age_s: ageS },
  };
}
