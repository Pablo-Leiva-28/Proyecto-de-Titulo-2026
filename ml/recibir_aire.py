"""Recibe filas t_ms,T_C del ESP32 ambiental por UDP en la LAN.

Las agrega a D:\\PT\\practica\\ml\\datos\\aire_real.csv.
t_ms es el epoch Unix en milisegundos y T_C la temperatura del SHT30.
Esas son las columnas que lee entrenar_aire_real.py.
No trunca un CSV que ya exista. No abre un ingreso público.
"""

from __future__ import annotations

import math
import os
import socket
from pathlib import Path

PUERTO = 42121
CSV = Path(r"D:\PT\practica\ml\datos\aire_real.csv")
HOLA = "PT_AIRE_HOLA"
AQUI = b"PT_AIRE_AQUI"
ACK = b"PT_AIRE_ACK"
EPOCH_MS = 1_000_000_000_000


def asegurar() -> None:
    CSV.parent.mkdir(parents=True, exist_ok=True)
    if CSV.exists():
        if not CSV.is_file():
            print(f"No es un archivo: {CSV}")
            raise SystemExit(1)
        return
    try:
        with CSV.open("x", encoding="utf-8", newline="\n") as handle:
            handle.write("t_ms,T_C\n")
    except FileExistsError:
        return


def fila_valida(texto: str) -> tuple[int, float] | None:
    partes = [parte.strip() for parte in texto.strip().split(",")]
    if len(partes) != 2 or not partes[0] or not partes[1]:
        return None
    if not partes[0].isdigit() or len(partes[0]) > 16:
        return None
    try:
        t_ms = int(partes[0])
        t_c = float(partes[1])
    except ValueError:
        return None
    if t_ms < EPOCH_MS or not math.isfinite(t_c):
        return None
    if t_c < -40.0 or t_c > 125.0:
        return None
    return t_ms, t_c


def agregar(t_ms: int, t_c: float) -> None:
    salto = False
    if CSV.stat().st_size > 0:
        with CSV.open("rb") as handle:
            handle.seek(-1, os.SEEK_END)
            salto = handle.read(1) not in (b"\n", b"\r")
    with CSV.open("a", encoding="utf-8", newline="\n") as handle:
        if salto:
            handle.write("\n")
        handle.write(f"{t_ms},{t_c:.2f}\n")
        handle.flush()


def main() -> None:
    asegurar()
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
    try:
        sock.bind(("0.0.0.0", PUERTO))
    except OSError as exc:
        print(f"No pude abrir el puerto UDP {PUERTO}: {exc}")
        raise SystemExit(1)
    print("Dejá esta ventana abierta mientras medís. Para salir: Ctrl+C.")
    print(
        "Windows puede pedir una sola vez que permitas el puerto UDP "
        f"{PUERTO}. Aceptá la red privada."
    )
    print(f"Agrega filas en {CSV}")
    print("Encendé el ESP cuando esta ventana ya esté esperando.")
    try:
        while True:
            data, addr = sock.recvfrom(128)
            texto = data.decode("ascii", errors="replace").strip()
            if texto == HOLA:
                sock.sendto(AQUI, addr)
                print(f"El nodo {addr[0]} encontró esta PC.")
                continue
            parsed = fila_valida(texto)
            if parsed is None:
                continue
            t_ms, t_c = parsed
            agregar(t_ms, t_c)
            sock.sendto(ACK, addr)
            print(f"{t_ms},{t_c:.2f}")
    except KeyboardInterrupt:
        print("\nCorte. El CSV queda como está.")
    finally:
        sock.close()


if __name__ == "__main__":
    main()
