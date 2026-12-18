#!/usr/bin/env bash
# Compila ambos nodos para ESP32 y corre las pruebas native. No necesita token.
set -e
cd "$(dirname "$0")"
for n in acuatico terrestre; do
  echo "== $n: pio run (esp32)"; (cd $n && pio run)
  echo "== $n: pio test -e native"; (cd $n && pio test -e native)
done
