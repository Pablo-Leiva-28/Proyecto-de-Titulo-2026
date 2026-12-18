import fs from "node:fs/promises";
import os from "node:os";
import path from "node:path";
import { spawn } from "node:child_process";
import { fileURLToPath } from "node:url";
import { loadLocalEnv } from "./lib/env.mjs";
import { handleIngest, handleState } from "./lib/readings.mjs";

const root = path.dirname(fileURLToPath(import.meta.url));
loadLocalEnv();
const dataFile = path.join(os.tmpdir(), "pt-panel-test.json");
process.env.DATA_FILE = dataFile;
process.env.BLOB_READ_WRITE_TOKEN = "";
delete process.env.VERCEL;
await fs.rm(dataFile, { force: true });

const key = process.env.INGEST_KEY || "";
if (key.length < 16) throw new Error("falta INGEST_KEY");

const sample = {
  node: "acuatico",
  temp_c: 24.5,
  temp: "OK",
  level_mm: 180,
  level: "OK",
  turb_counts: 2100,
  amb: {
    node: "ambiental",
    temp_c: 22.1,
    hum_pct: 61.2,
    air: "OK",
    co2_ppm: 740,
    co2: "OK",
    link: "ok",
    age_ms: 400,
  },
};

const denied = await handleIngest({
  method: "POST",
  headers: { "x-pt-ingest": "no" },
  raw: JSON.stringify(sample),
  overflow: false,
});
if (denied.status !== 401) throw new Error("la clave mala debio rechazarse");

const accepted = await handleIngest({
  method: "POST",
  headers: { "x-pt-ingest": key },
  raw: JSON.stringify(sample),
  overflow: false,
});
if (accepted.status !== 200) throw new Error("ingest " + accepted.status);

const state = await handleState({ method: "GET" });
if (state.body.state.temp_c !== 24.5) throw new Error("temp");
if (state.body.state.level_mm !== 180) throw new Error("dist");
if (state.body.state.turb_counts !== 2100) throw new Error("turb");
if (state.body.state.amb.hum_pct !== 61.2) throw new Error("aire");
if (state.body.state.amb.co2_ppm !== 740) throw new Error("co2");

const junk = await handleIngest({
  method: "POST",
  headers: { "x-pt-ingest": key },
  raw: "{\"node\":\"otro\"}",
  overflow: false,
});
if (junk.status !== 400) throw new Error("json ajeno");

const html = await fs.readFile(path.join(root, "public", "index.html"), "utf8");
const js = await fs.readFile(path.join(root, "public", "panel.js"), "utf8");
const page = html + "\n" + js;
for (const word of ["Temperatura", "Distancia", "Turbidez", "Aire"]) {
  if (!html.includes(word)) throw new Error("falta " + word);
}
if (/<button/i.test(page) || /<form/i.test(page) || /<input/i.test(page)) throw new Error("hay control");
if (page.includes("/api/cmd") || page.includes("innerHTML") || page.includes("PUMP")) throw new Error("control publico");
if (!page.includes("más adelante") || !page.includes("red de casa")) throw new Error("falta la consigna");

const port = 4173;
const child = spawn(process.execPath, ["server.mjs"], {
  cwd: root,
  env: { ...process.env, PORT: String(port), DATA_FILE: dataFile, BLOB_READ_WRITE_TOKEN: "" },
  stdio: ["ignore", "pipe", "pipe"],
});
let log = "";
child.stdout.on("data", (buf) => { log += buf.toString(); });
child.stderr.on("data", (buf) => { log += buf.toString(); });
const ready = await new Promise((resolve, reject) => {
  const timer = setTimeout(() => reject(new Error("server " + log)), 8000);
  child.stdout.on("data", () => {
    if (log.includes("escuchando")) {
      clearTimeout(timer);
      resolve();
    }
  });
  child.on("exit", () => {
    clearTimeout(timer);
    reject(new Error("server termino " + log));
  });
});
void ready;

const res = await fetch(`http://127.0.0.1:${port}/`);
const body = await res.text();
if (res.status !== 200 || !body.includes("Turbidez") || /<button/i.test(body)) throw new Error("pagina");
const api = await fetch(`http://127.0.0.1:${port}/api/state`);
const json = await api.json();
if (json.state.temp_c !== 24.5 || json.state.amb.temp_c !== 22.1) throw new Error("api state");
child.kill();
await fs.rm(dataFile, { force: true });
console.log("panel ok");
