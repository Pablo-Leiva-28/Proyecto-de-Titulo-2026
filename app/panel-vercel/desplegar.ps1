# Publica el panel. No imprime claves.
$ErrorActionPreference = "Continue"
Set-Location -LiteralPath $PSScriptRoot

$who = cmd /c "vercel whoami --format json 2>&1"
if ($LASTEXITCODE -ne 0 -or (($who | Out-String) -match "login_required")) {
  Write-Output "Pablo debe ejecutar: vercel login"
  Write-Output "Despues, en esta carpeta: powershell -ExecutionPolicy Bypass -File .\desplegar.ps1"
  exit 1
}

$project = "pt-banco-acuatico"
cmd /c "vercel project add $project" | Out-Null
cmd /c "vercel link --yes --project $project"
if ($LASTEXITCODE -ne 0) { throw "vercel link fallo" }

# El enlace de produccion queda abierto para cualquier dispositivo.
cmd /c "vercel project protection disable $project --sso" | Out-Null
cmd /c "vercel project protection disable $project --password" | Out-Null

$sync = Join-Path $env:TEMP ("pt-ingest-sync-" + [guid]::NewGuid().ToString("n") + ".mjs")
@'
import { spawnSync } from "node:child_process";
import fs from "node:fs";
const text = fs.readFileSync(".env.local", "utf8");
const line = text.split(/\r?\n/).find((item) => item.startsWith("INGEST_KEY="));
let key = line ? line.slice("INGEST_KEY=".length).trim() : "";
if (key.startsWith('"') && key.endsWith('"')) key = key.slice(1, -1);
if (key.length < 16) process.exit(2);
const vc = "C:/Users/pablo/AppData/Roaming/npm/node_modules/vercel/dist/vc.js";
for (const target of ["production", "preview", "development"]) {
  const result = spawnSync(process.execPath, [vc, "env", "add", "INGEST_KEY", target, "--sensitive", "--yes", "--force", "--value", key], { encoding: "utf8" });
  if (result.status !== 0) process.exit(result.status || 1);
}
'@ | Set-Content -LiteralPath $sync -Encoding utf8
node $sync
$code = $LASTEXITCODE
Remove-Item -LiteralPath $sync -Force -ErrorAction SilentlyContinue
if ($code -ne 0) { throw "vercel env add fallo" }

$raw = cmd /c "vercel deploy --prod --yes --project $project --format json 2>&1"
if ($LASTEXITCODE -ne 0) { throw "vercel deploy fallo" }
$text = $raw | Out-String
$alias = [regex]::Match($text, "https://pt-banco-acuatico\.vercel\.app")
if (-not $alias.Success) { throw "deploy sin URL" }
$url = $alias.Value

Write-Output ("Panel: " + $url)
Write-Output "La ultima lectura queda en el cache de la funcion. El sketch no se modifica."
