import fs from "node:fs/promises";
import path from "node:path";
import { getCache } from "@vercel/functions";

const CACHE_KEY = "latest";
const CACHE_TTL_S = 60 * 60 * 24 * 30;

function localFile() {
  return process.env.DATA_FILE || path.join(process.cwd(), ".data", "latest.json");
}

function remoteCache() {
  return getCache({ namespace: "pt-banco-acuatico" });
}

function asEnvelope(value) {
  if (!value || typeof value !== "object") return null;
  if (typeof value.body !== "string" || typeof value.receivedAt !== "string") return null;
  return { receivedAt: value.receivedAt, body: value.body };
}

export async function writeEnvelope(envelope) {
  if (process.env.VERCEL) {
    await remoteCache().set(CACHE_KEY, envelope, {
      ttl: CACHE_TTL_S,
      name: "lectura",
    });
    return;
  }
  const file = localFile();
  await fs.mkdir(path.dirname(file), { recursive: true });
  await fs.writeFile(file, JSON.stringify(envelope), "utf8");
}

export async function readEnvelope() {
  if (process.env.VERCEL) {
    return asEnvelope(await remoteCache().get(CACHE_KEY));
  }
  try {
    const text = await fs.readFile(localFile(), "utf8");
    return asEnvelope(JSON.parse(text));
  } catch (err) {
    if (err && err.code === "ENOENT") return null;
    throw err;
  }
}
