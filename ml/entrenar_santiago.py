"""Ajusta una recta chica con la temperatura horaria real de Santiago.

Descarga el JSON de Open-Meteo y lo guarda tal cual. Si la descarga falla,
termina sin escribir pesos. No fabrica horas ni temperaturas.
La serie es el aire libre de Santiago, no la cápsula del banco.
"""
import json
import math
import sys
import urllib.request
from datetime import datetime, timedelta, timezone
from pathlib import Path

LAT = -33.45
LON = -70.67
AQUI = Path(__file__).resolve().parent
DATOS = AQUI / "datos"
RAW = DATOS / "santiago_horario.json"
PESOS = DATOS / "santiago_pesos.json"
HEADER = (
    Path(r"D:\PT\Firmware_Arduino\PT_Ambiental_banco\PT_Ambiental")
    / "forecast_weights.h"
)
URL = (
    "https://archive-api.open-meteo.com/v1/archive"
    "?latitude={lat}&longitude={lon}"
    "&start_date={ini}&end_date={fin}"
    "&hourly=temperature_2m&timezone=America%2FSantiago"
)


def fechas():
    fin = datetime.now(timezone.utc).date() - timedelta(days=1)
    ini = fin - timedelta(days=370)
    return ini.isoformat(), fin.isoformat()


def descargar(url):
    req = urllib.request.Request(url, headers={"User-Agent": "pt-banco-santiago"})
    try:
        with urllib.request.urlopen(req, timeout=60) as resp:
            cuerpo = resp.read()
            tipo = resp.headers.get("Content-Type", "")
    except Exception as exc:
        print("descarga fallida: " + type(exc).__name__, file=sys.stderr)
        return None
    if not cuerpo or b"temperature_2m" not in cuerpo:
        print("descarga sin temperature_2m", file=sys.stderr)
        return None
    if "json" not in tipo and not cuerpo.lstrip().startswith(b"{"):
        print("descarga no es JSON", file=sys.stderr)
        return None
    return cuerpo


def horas_validas(doc):
    hourly = doc.get("hourly") or {}
    tiempos = hourly.get("time") or []
    temps = hourly.get("temperature_2m") or []
    if len(tiempos) != len(temps) or len(tiempos) < 24 * 14:
        return None
    out = []
    for marca, temp in zip(tiempos, temps):
        if temp is None or isinstance(temp, bool):
            out.append(None)
            continue
        if not isinstance(temp, (int, float)) or not math.isfinite(temp):
            return None
        try:
            datetime.fromisoformat(marca)
        except ValueError:
            return None
        out.append((marca, float(temp)))
    buenos = [fila for fila in out if fila is not None]
    if len(buenos) < 24 * 14:
        return None
    return out


def pares(filas):
    """T(t+1) desde T(t) y T(t-1), solo si las tres horas son seguidas y reales."""
    xs = []
    ys = []
    for i in range(1, len(filas) - 1):
        a, b, c = filas[i - 1], filas[i], filas[i + 1]
        if a is None or b is None or c is None:
            continue
        ta = datetime.fromisoformat(a[0])
        tb = datetime.fromisoformat(b[0])
        tc = datetime.fromisoformat(c[0])
        if tb - ta != timedelta(hours=1) or tc - tb != timedelta(hours=1):
            continue
        xs.append((1.0, b[1], a[1]))
        ys.append(c[1])
    return xs, ys


def resolver(ata, atb):
    m = [ata[r][:] + [atb[r]] for r in range(3)]
    for col in range(3):
        piv = max(range(col, 3), key=lambda r: abs(m[r][col]))
        if abs(m[piv][col]) < 1e-8:
            return None
        m[col], m[piv] = m[piv], m[col]
        div = m[col][col]
        for j in range(col, 4):
            m[col][j] /= div
        for r in range(3):
            if r == col:
                continue
            fac = m[r][col]
            for j in range(col, 4):
                m[r][j] -= fac * m[col][j]
    return [m[0][3], m[1][3], m[2][3]]


def ajustar(xs, ys):
    ata = [[0.0, 0.0, 0.0] for _ in range(3)]
    atb = [0.0, 0.0, 0.0]
    for x, y in zip(xs, ys):
        for r in range(3):
            atb[r] += x[r] * y
            for c in range(3):
                ata[r][c] += x[r] * x[c]
    return resolver(ata, atb)


def metricas(xs, ys, w):
    se = sa = pe = pa = 0.0
    for x, y in zip(xs, ys):
        hat = w[0] + w[1] * x[1] + w[2] * x[2]
        err = hat - y
        per = x[1] - y
        se += err * err
        sa += abs(err)
        pe += per * per
        pa += abs(per)
    n = len(ys)
    return {
        "n": n,
        "rmse_c": math.sqrt(se / n),
        "mae_c": sa / n,
        "rmse_persistencia_c": math.sqrt(pe / n),
        "mae_persistencia_c": pa / n,
    }


def header(w, meta):
    return (
        "#pragma once\n"
        "/* Pesos de una recta ajustada solo con temperature_2m horaria de Santiago\n"
        "   (Open-Meteo archive, archivo santiago_horario.json). No es la cápsula.\n"
        "   t_ext_hat = w0 + w1 * t_ext_ahora + w2 * t_ext_hace_una_hora.\n"
        "   El cruce con la cápsula es t_hat = t_capsula + (t_ext_hat - t_ext_ahora).\n"
        "   Sirve solo como pronóstico de acción temprana. No escribe el GPIO solo. */\n"
        "namespace env {\n"
        "constexpr float kForecastW0 = %.8ff;\n"
        "constexpr float kForecastWRecent = %.8ff;\n"
        "constexpr float kForecastWPrev = %.8ff;\n"
        "inline float forecast_c(float t_recent, float t_previous) {\n"
        "    return kForecastW0 + kForecastWRecent * t_recent + kForecastWPrev * t_previous;\n"
        "}\n"
        "}  // namespace env\n"
    ) % (w[0], w[1], w[2])


def main():
    DATOS.mkdir(parents=True, exist_ok=True)
    ini, fin = fechas()
    url = URL.format(lat=LAT, lon=LON, ini=ini, fin=fin)
    cuerpo = descargar(url)
    if cuerpo is None:
        return 1
    RAW.write_bytes(cuerpo)
    try:
        doc = json.loads(cuerpo.decode("utf-8"))
    except (UnicodeError, json.JSONDecodeError):
        print("el JSON descargado no se pudo leer", file=sys.stderr)
        return 1
    filas = horas_validas(doc)
    if filas is None:
        print("la serie de Santiago no trae suficientes horas reales", file=sys.stderr)
        return 1
    xs, ys = pares(filas)
    if len(ys) < 24 * 14:
        print("no hay suficientes horas seguidas para ajustar", file=sys.stderr)
        return 1
    corte = int(len(ys) * 0.8)
    if corte < 24 or corte >= len(ys):
        print("el corte de entrenamiento no sirve", file=sys.stderr)
        return 1
    w = ajustar(xs[:corte], ys[:corte])
    if w is None:
        print("la recta no se pudo ajustar", file=sys.stderr)
        return 1
    prueba = metricas(xs[corte:], ys[corte:], w)
    info = {
        "fuente": "open-meteo-archive",
        "lat": LAT,
        "lon": LON,
        "inicio": ini,
        "fin": fin,
        "archivo": RAW.name,
        "n_horas_validas": sum(1 for fila in filas if fila is not None),
        "n_pares": len(ys),
        "n_train": corte,
        "modelo": "t_siguiente = w0 + w1*t_reciente + w2*t_anterior",
        "w0": w[0],
        "w1_reciente": w[1],
        "w2_anterior": w[2],
        "test": prueba,
    }
    PESOS.write_text(json.dumps(info, indent=2), encoding="utf-8")
    HEADER.write_text(header(w, info), encoding="utf-8")
    print(
        "pares=%d train=%d test=%d rmse=%.3f mae=%.3f persistencia_rmse=%.3f"
        % (len(ys), corte, prueba["n"], prueba["rmse_c"], prueba["mae_c"], prueba["rmse_persistencia_c"])
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
