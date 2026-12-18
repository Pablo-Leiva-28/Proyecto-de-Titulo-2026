#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Comparación predicción vs realidad y reentrenamiento para el banco PT (Bará).

Lee una serie de temperaturas interior / exterior (CSV, JSON o el API de estado)
y:

  * alinea la predicción de t+1 con la temperatura real en t+1;
  * arma una tabla (Excel/CSV), métricas MAE/RMSE/MAPE y gráficos;
  * opcionalmente reentrena un AR(2) y un ARX (con T_ext) por mínimos cuadrados.

El firmware actual del nodo ambiental no usa el AR(2): usa una MLP de dos
entradas (t_ext ahora y t_ext hace ~1 h), entrenada con Open-Meteo de Santiago,
y cruza el pronóstico al aire de la cápsula:

    t_hat = t_int + (t_ext_hat - t_ext)

En modo MANUAL el firmware no calcula t_hat_c (queda null). Este script puede
recalcular esa predicción y también el AR(2) documentado.

No modifica el firmware ni publica el tablero. No guarda claves.
"""

from __future__ import annotations

import argparse
import json
import math
import os
import sys
import time
import urllib.error
import urllib.request
from datetime import datetime, timedelta, timezone
from pathlib import Path
from zoneinfo import ZoneInfo

import numpy as np
import pandas as pd

# ---------------------------------------------------------------------------
# Constantes
# ---------------------------------------------------------------------------

ZONA = ZoneInfo("America/Santiago")
# AR(2) documentado (serie horaria): T̂(t+1) = a + b1·T(t) − |b2|·T(t−1)
AR2_A = 0.5475
AR2_B1 = 1.78306
AR2_B2 = -0.81602  # el signo menos ya va en el coeficiente

# Umbral para considerar una temperatura válida (el firmware usa -999 si no hay dato)
T_MIN, T_MAX = -55.0, 125.0

DIR_SCRIPT = Path(__file__).resolve().parent
PESOS_MLP = DIR_SCRIPT / "mlp_santiago_pesos.json"

URL_PANEL = "https://pt-banco-acuatico.vercel.app/api/state"
URL_LOCAL = "http://192.168.4.1/api/state"


def _utf8_stdio() -> None:
    for stream in (sys.stdout, sys.stderr):
        try:
            stream.reconfigure(encoding="utf-8")
        except Exception:
            pass


# ---------------------------------------------------------------------------
# MLP del firmware (mismos pesos y orden que forecast_weights.h)
# ---------------------------------------------------------------------------

def cargar_pesos_mlp(ruta: Path | None = None) -> dict:
    path = Path(ruta) if ruta else PESOS_MLP
    if not path.is_file():
        raise FileNotFoundError(
            f"No está el archivo de pesos MLP: {path}. "
            "Debe acompañar al script (mlp_santiago_pesos.json)."
        )
    with path.open(encoding="utf-8") as f:
        d = json.load(f)
    for k in ("mean", "std", "W1", "B1", "W2", "B2", "W3", "B3", "W4", "B4"):
        if k not in d:
            raise ValueError(f"Pesos MLP incompletos: falta {k}")
    return d


def _capa(w, b, x, relu: bool) -> np.ndarray:
    """Producto igual al firmware: kernel Keras (entrada, neurona), fila a fila."""
    n_in = len(x)
    n_out = len(b)
    w = np.asarray(w, dtype=float).reshape(n_in, n_out)
    s = np.asarray(b, dtype=float) + x @ w
    if relu:
        s = np.maximum(s, 0.0)
    return s


def mlp_horizontes(t_ext_ahora: float, t_ext_prev: float, pesos: dict) -> np.ndarray:
    """Devuelve [+1 h, +3 h, +6 h] de temperatura exterior en °C."""
    mean, std = float(pesos["mean"]), float(pesos["std"])
    x = np.array([(t_ext_ahora - mean) / std, (t_ext_prev - mean) / std], dtype=float)
    h1 = _capa(pesos["W1"], pesos["B1"], x, True)
    h2 = _capa(pesos["W2"], pesos["B2"], h1, True)
    h3 = _capa(pesos["W3"], pesos["B3"], h2, True)
    y = _capa(pesos["W4"], pesos["B4"], h3, False)
    return y * std + mean


def mlp_ext_mas_1h(t_ext_ahora: float, t_ext_prev: float, pesos: dict) -> float:
    return float(mlp_horizontes(t_ext_ahora, t_ext_prev, pesos)[0])


def cruce_capsula(t_int: float, t_ext: float, t_ext_hat: float) -> float:
    """Mismo cruce del firmware: el cambio exterior se suma al aire de la cápsula."""
    return float(t_int + (t_ext_hat - t_ext))


# ---------------------------------------------------------------------------
# Modelos lineales
# ---------------------------------------------------------------------------

def ar2_predecir(t: float, t_prev: float, a=AR2_A, b1=AR2_B1, b2=AR2_B2) -> float:
    return float(a + b1 * t + b2 * t_prev)


def arx_predecir(t: float, t_prev: float, t_ext: float, a, b1, b2, c) -> float:
    return float(a + b1 * t + b2 * t_prev + c * t_ext)


def ajustar_ar2(t_int: np.ndarray) -> tuple[float, float, float]:
    """Mínimos cuadrados: T(t+1) = a + b1 T(t) + b2 T(t−1)."""
    y = t_int[2:]
    x = np.column_stack([np.ones(len(y)), t_int[1:-1], t_int[:-2]])
    coef, *_ = np.linalg.lstsq(x, y, rcond=None)
    return float(coef[0]), float(coef[1]), float(coef[2])


def ajustar_arx(t_int: np.ndarray, t_ext: np.ndarray) -> tuple[float, float, float, float]:
    """T_int(t+1) = a + b1 T_int(t) + b2 T_int(t−1) + c T_ext(t)."""
    y = t_int[2:]
    x = np.column_stack([np.ones(len(y)), t_int[1:-1], t_int[:-2], t_ext[1:-1]])
    coef, *_ = np.linalg.lstsq(x, y, rcond=None)
    return float(coef[0]), float(coef[1]), float(coef[2]), float(coef[3])


# ---------------------------------------------------------------------------
# Métricas y correlación
# ---------------------------------------------------------------------------

def _fin(a, b) -> tuple[np.ndarray, np.ndarray]:
    m = np.isfinite(a) & np.isfinite(b)
    return a[m], b[m]


def mae(real, pred) -> float:
    r, p = _fin(np.asarray(real, float), np.asarray(pred, float))
    return float("nan") if len(r) == 0 else float(np.mean(np.abs(p - r)))


def rmse(real, pred) -> float:
    r, p = _fin(np.asarray(real, float), np.asarray(pred, float))
    return float("nan") if len(r) == 0 else float(np.sqrt(np.mean((p - r) ** 2)))


def mape(real, pred, min_abs: float = 1.0) -> float:
    """MAPE en %; se omiten |real| < min_abs para no inflar cerca de 0 °C."""
    r, p = _fin(np.asarray(real, float), np.asarray(pred, float))
    m = np.abs(r) >= min_abs
    r, p = r[m], p[m]
    return float("nan") if len(r) == 0 else float(np.mean(np.abs((p - r) / r)) * 100.0)


def metricas(real, pred, etiqueta: str, n: int | None = None) -> dict:
    r, p = _fin(np.asarray(real, float), np.asarray(pred, float))
    return {
        "modelo": etiqueta,
        "n": int(n if n is not None else len(r)),
        "MAE_C": mae(r, p),
        "RMSE_C": rmse(r, p),
        "MAPE_pct": mape(r, p),
    }


def correlacion_cruzada(t_ext: np.ndarray, t_int: np.ndarray, paso_min: float, max_horas: float = 12.0) -> pd.DataFrame:
    """Corr(T_ext(t), T_int(t+k)) para k ≥ 0 (el exterior adelanta al interior)."""
    x = np.asarray(t_ext, float)
    y = np.asarray(t_int, float)
    m = np.isfinite(x) & np.isfinite(y)
    x, y = x[m], y[m]
    max_lag = int(round(max_horas * 60.0 / max(paso_min, 1e-6)))
    max_lag = max(0, min(max_lag, len(x) - 3))
    filas = []
    for k in range(0, max_lag + 1):
        if k == 0:
            a, b = x, y
        else:
            a, b = x[:-k], y[k:]
        if len(a) < 5 or np.std(a) < 1e-9 or np.std(b) < 1e-9:
            r = float("nan")
        else:
            r = float(np.corrcoef(a, b)[0, 1])
        filas.append({
            "lag_pasos": k,
            "lag_min": k * paso_min,
            "lag_h": k * paso_min / 60.0,
            "r": r,
            "n": int(len(a)),
        })
    return pd.DataFrame(filas)


# ---------------------------------------------------------------------------
# Lectura del JSON de /api/state (varios formatos)
# ---------------------------------------------------------------------------

def temp_valida(v) -> float | None:
    if v is None or v is False:
        return None
    if isinstance(v, str):
        s = v.strip().lower()
        if s in {"", "null", "none", "nan"}:
            return None
        try:
            v = float(s.replace(",", "."))
        except ValueError:
            return None
    try:
        x = float(v)
    except (TypeError, ValueError):
        return None
    if not math.isfinite(x) or x < T_MIN or x > T_MAX:
        return None
    return x


def _parse_ts(v, fallback: datetime | None = None) -> datetime:
    if v is None or v == "":
        ts = fallback or datetime.now(tz=ZONA)
    elif isinstance(v, datetime):
        ts = v
    else:
        try:
            ts = pd.to_datetime(v, utc=True, format="ISO8601").to_pydatetime()
        except Exception:
            ts = pd.to_datetime(v, utc=True).to_pydatetime()
    if ts.tzinfo is None:
        ts = ts.replace(tzinfo=timezone.utc)
    return ts.astimezone(ZONA)


def extraer_muestra(obj: dict, recibido: datetime | None = None) -> dict:
    """Normaliza un JSON del panel, de /api/state local o un reporte ambiental."""
    if not isinstance(obj, dict):
        raise ValueError("el JSON no es un objeto")
    recibido = _parse_ts(obj.get("received_at") or obj.get("timestamp") or obj.get("ts"), recibido)
    state = obj.get("state") if isinstance(obj.get("state"), dict) else obj
    amb = state.get("amb") if isinstance(state.get("amb"), dict) else {}
    ext = state.get("ext") if isinstance(state.get("ext"), dict) else {}

    # Si el propio objeto es el reporte del ambiental
    if state.get("node") == "ambiental" and not amb:
        amb = state

    t_int = temp_valida(amb.get("temp_c"))
    t_ext = temp_valida(amb.get("t_ext_c"))
    if t_ext is None:
        t_ext = temp_valida(ext.get("temp_c"))
    t_agua = temp_valida(state.get("temp_c")) if state.get("node") != "ambiental" else None
    t_hat = temp_valida(amb.get("t_hat_c"))
    t_ext_prev = temp_valida(amb.get("t_ext_prev_c"))
    t_ext_hat = temp_valida(amb.get("t_ext_hat_c"))
    delta = temp_valida(state.get("delta_int_ext_c"))

    def _flag(v):
        if v in (0, 1, True, False):
            return int(bool(v))
        return None

    return {
        "timestamp": recibido,
        "t_int_c": t_int,
        "t_ext_c": t_ext,
        "t_ext_prev_c": t_ext_prev,
        "t_ext_hat_c": t_ext_hat,
        "t_agua_c": t_agua,
        "t_hat_firmware_c": t_hat,
        "delta_int_ext_c": delta,
        "auto": _flag(state.get("auto") if "auto" in state else amb.get("auto")),
        # Modo por nodo (firmware 27-11-2026). "auto" se mantiene como antes.
        "modo_acu": _flag(state.get("auto_acu", state.get("auto")) if state.get("node") != "ambiental" else None),
        "modo_amb": _flag(state.get("auto_amb") if "auto_amb" in state else amb.get("auto")),
        "fan": _flag(amb.get("fan")),
        "fan2": _flag(amb.get("fan2")),
        "heater": _flag(amb.get("heater")),
        "hum_pct": temp_valida(amb.get("hum_pct")) if amb.get("hum_pct") != -1 else None,
        "co2_ppm": None if amb.get("co2_ppm") in (None, -1) else amb.get("co2_ppm"),
        "wifi": state.get("wifi"),
        "amb_link": amb.get("link") or ("ok" if t_int is not None else None),
        "fuente_json": state.get("node") or obj.get("ok") and "panel" or "desconocida",
    }


def get_json(url: str, timeout: float = 15.0) -> dict:
    req = urllib.request.Request(url, headers={"Accept": "application/json", "User-Agent": "pt-pred-vs-real/1"})
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        raw = resp.read()
    return json.loads(raw.decode("utf-8"))


# ---------------------------------------------------------------------------
# Carga / guardado CSV
# ---------------------------------------------------------------------------

COLUMNAS = [
    "timestamp", "t_int_c", "t_ext_c", "t_ext_prev_c", "t_ext_hat_c",
    "t_agua_c", "t_hat_firmware_c",
    "delta_int_ext_c", "auto", "fan", "fan2", "heater", "hum_pct", "co2_ppm",
    "wifi", "amb_link", "fuente",
    "modo_acu", "modo_amb",
]

# Sinónimos por si el CSV viene de un export manual
SINONIMOS = {
    "t_int_c": ["t_int_c", "temp_int_c", "t_capsula_c", "t_interior_c", "amb.temp_c", "temp_c_amb"],
    "t_ext_c": ["t_ext_c", "temp_ext_c", "t_exterior_c", "ext.temp_c"],
    "t_ext_prev_c": ["t_ext_prev_c"],
    "t_ext_hat_c": ["t_ext_hat_c"],
    "t_agua_c": ["t_agua_c", "temp_agua_c", "water_temp_c"],
    "t_hat_firmware_c": ["t_hat_firmware_c", "t_hat_c", "t_hat", "predicho", "prediccion"],
    "timestamp": ["timestamp", "tiempo", "fecha", "datetime", "received_at", "ts"],
}


def _col(df: pd.DataFrame, destino: str) -> pd.Series | None:
    for n in SINONIMOS.get(destino, [destino]):
        if n in df.columns:
            return df[n]
    # coincidencia sin mayúsculas
    lower = {str(c).strip().lower(): c for c in df.columns}
    for n in SINONIMOS.get(destino, [destino]):
        if n.lower() in lower:
            return df[lower[n.lower()]]
    return None


def cargar_serie(ruta: Path) -> pd.DataFrame:
    path = Path(ruta)
    if not path.is_file():
        raise FileNotFoundError(f"No existe el archivo de entrada: {path}")
    if path.suffix.lower() in {".jsonl", ".ndjson"}:
        filas = [extraer_muestra(json.loads(line)) for line in path.read_text(encoding="utf-8").splitlines() if line.strip()]
        df = pd.DataFrame(filas)
    elif path.suffix.lower() == ".json":
        obj = json.loads(path.read_text(encoding="utf-8"))
        if isinstance(obj, list):
            filas = [extraer_muestra(x) if isinstance(x, dict) and ("state" in x or "amb" in x or "temp_c" in x) else x for x in obj]
            df = pd.DataFrame(filas)
        else:
            df = pd.DataFrame([extraer_muestra(obj)])
    else:
        raw = path.read_text(encoding="utf-8", errors="replace")
        # Monitor serie del ambiental: "csv,uptime_ms,t_int_c,..." (con o sin cabecera).
        lines = [ln.strip() for ln in raw.splitlines() if ln.strip()]
        csv_rows = [ln for ln in lines if ln.lower().startswith("csv,")]
        if csv_rows and (len(csv_rows) >= max(1, len(lines) // 2)):
            header = "csv,uptime_ms,t_int_c,t_ext_c,t_ext_prev_c,t_ext_hat_c,t_hat_c,auto"
            body = [ln for ln in csv_rows if not ln.lower().startswith("csv,uptime_ms")]
            from io import StringIO
            df = pd.read_csv(StringIO("\n".join([header] + body)))
            if "timestamp" not in df.columns and "uptime_ms" in df.columns:
                # Sin reloj de pared: se alinea el uptime a "ahora" menos el último valor
                # (la última muestra queda en el momento de leer el archivo).
                ups = pd.to_numeric(df["uptime_ms"], errors="coerce")
                last = float(ups.dropna().iloc[-1]) if ups.notna().any() else 0.0
                t_end = datetime.now(tz=ZONA)
                df["timestamp"] = [t_end + pd.Timedelta(milliseconds=float(v) - last) if pd.notna(v)
                                   else pd.NaT for v in ups]
            if "t_hat_c" in df.columns and "t_hat_firmware_c" not in df.columns:
                df["t_hat_firmware_c"] = df["t_hat_c"]
            df["fuente"] = "serie_csv"
        else:
            df = pd.read_csv(path)
    # Normalizar nombres
    out = pd.DataFrame()
    ts = _col(df, "timestamp")
    if ts is None:
        raise ValueError("El archivo no tiene columna de tiempo (timestamp).")
    out["timestamp"] = [_parse_ts(v) for v in ts]
    for dest in ("t_int_c", "t_ext_c", "t_ext_prev_c", "t_ext_hat_c", "t_agua_c", "t_hat_firmware_c"):
        s = _col(df, dest)
        out[dest] = [temp_valida(v) for v in s] if s is not None else np.nan
    for extra in ("auto", "modo_acu", "modo_amb", "fan", "fan2", "heater", "hum_pct", "delta_int_ext_c", "fuente"):
        if extra in df.columns:
            out[extra] = df[extra]
        elif extra not in out.columns:
            out[extra] = np.nan
    if "fuente" not in out.columns or out["fuente"].isna().all():
        out["fuente"] = "csv"
    out = out.sort_values("timestamp").drop_duplicates(subset=["timestamp"], keep="last")
    out = out.reset_index(drop=True)
    return out


def append_csv(ruta: Path, fila: dict) -> None:
    path = Path(ruta)
    path.parent.mkdir(parents=True, exist_ok=True)
    nuevo = not path.is_file()
    columnas = COLUMNAS
    if not nuevo:
        # Un CSV ya empezado conserva sus columnas (si no, las filas nuevas quedarían
        # desalineadas). modo_acu/modo_amb aparecen al empezar un archivo nuevo.
        with open(path, "r", encoding="utf-8") as fh:
            cab = fh.readline().strip().lstrip("\ufeff")
        previas = [c for c in cab.split(",") if c]
        if previas:
            columnas = previas
            faltan = [c for c in COLUMNAS if c not in previas]
            if faltan and not getattr(append_csv, "_avisado", False):
                append_csv._avisado = True
                print(f"  aviso: {path.name} se creo antes y no tiene {', '.join(faltan)}; "
                      "se siguen escribiendo sus columnas. Usa otro --salida para tenerlas.")
    row = {k: fila.get(k) for k in columnas}
    ts = row.get("timestamp")
    if isinstance(ts, datetime):
        row["timestamp"] = ts.isoformat(timespec="seconds")
    df = pd.DataFrame([row], columns=columnas)
    df.to_csv(path, mode="a", header=nuevo, index=False, encoding="utf-8")


# ---------------------------------------------------------------------------
# Remuestreo y predicciones alineadas
# ---------------------------------------------------------------------------

def paso_mediano_min(df: pd.DataFrame) -> float:
    if len(df) < 2:
        return float("nan")
    dt = df["timestamp"].diff().dt.total_seconds().dropna() / 60.0
    dt = dt[dt > 0]
    return float(dt.median()) if len(dt) else float("nan")


def remuestrear(df: pd.DataFrame, paso_min: float) -> pd.DataFrame:
    if not np.isfinite(paso_min) or paso_min <= 0:
        return df.copy()
    work = df.copy()
    work = work.set_index(pd.DatetimeIndex(work["timestamp"]))
    # Media de las temperaturas; último valor de flags
    num = ["t_int_c", "t_ext_c", "t_ext_prev_c", "t_ext_hat_c", "t_agua_c", "t_hat_firmware_c", "hum_pct", "delta_int_ext_c"]
    num = [c for c in num if c in work.columns]
    flags = [c for c in ("auto", "fan", "fan2", "heater") if c in work.columns]
    rule = f"{int(round(paso_min))}min"
    out_num = work[num].resample(rule).mean()
    out = out_num
    if flags:
        out_f = work[flags].resample(rule).max()
        out = out.join(out_f)
    out = out.dropna(how="all")
    out = out.reset_index()
    if "timestamp" not in out.columns:
        out = out.rename(columns={out.columns[0]: "timestamp"})
    # Exigir que el intervalo no esté casi vacío: al menos t_int o t_ext
    if "t_int_c" in out.columns or "t_ext_c" in out.columns:
        tiene = out[["t_int_c", "t_ext_c"]].notna().any(axis=1) if set(["t_int_c", "t_ext_c"]).issubset(out.columns) else out.notna().any(axis=1)
        out = out.loc[tiene].reset_index(drop=True)
    return out


def agregar_predicciones(df: pd.DataFrame, pesos: dict, paso_min: float) -> pd.DataFrame:
    """Añade predicciones hechas en t para el instante t+1 (un paso).

    La fila i guarda la realidad en t_i y las predicciones emitidas en t_i
    (horizonte = un paso). Las columnas *_en_t1 alinean esa predicción con
    la realidad de t_{i+1}.
    """
    out = df.copy()
    n = len(out)
    t_int = out["t_int_c"].to_numpy(dtype=float) if "t_int_c" in out else np.full(n, np.nan)
    t_ext = out["t_ext_c"].to_numpy(dtype=float) if "t_ext_c" in out else np.full(n, np.nan)
    t_hat_fw = out["t_hat_firmware_c"].to_numpy(dtype=float) if "t_hat_firmware_c" in out else np.full(n, np.nan)

    # t_ext de hace ~1 h: se prefiere el valor publicado (t_ext_prev_c) si viene
    # en el JSON/CSV; si no, se toma de la serie con un retraso de ~60 min.
    lag_1h = max(1, int(round(60.0 / max(paso_min, 1e-6))))
    t_ext_prev = np.full(n, np.nan)
    pub_prev = out["t_ext_prev_c"].to_numpy(dtype=float) if "t_ext_prev_c" in out else np.full(n, np.nan)
    for i in range(n):
        if np.isfinite(pub_prev[i]):
            t_ext_prev[i] = pub_prev[i]
        else:
            j = i - lag_1h
            if j >= 0:
                t_ext_prev[i] = t_ext[j]

    pred_mlp_int = np.full(n, np.nan)
    pred_mlp_ext = np.full(n, np.nan)
    pred_ar2 = np.full(n, np.nan)
    for i in range(n):
        if np.isfinite(t_ext[i]) and np.isfinite(t_ext_prev[i]) and np.isfinite(t_int[i]):
            ext_hat = mlp_ext_mas_1h(t_ext[i], t_ext_prev[i], pesos)
            pred_mlp_ext[i] = ext_hat
            pred_mlp_int[i] = cruce_capsula(t_int[i], t_ext[i], ext_hat)
        if i >= 1 and np.isfinite(t_int[i]) and np.isfinite(t_int[i - 1]):
            pred_ar2[i] = ar2_predecir(t_int[i], t_int[i - 1])

    out["t_ext_hace_1h_c"] = t_ext_prev
    out["pred_mlp_ext_mas1h_c"] = pred_mlp_ext
    out["pred_mlp_int_mas1h_c"] = pred_mlp_int
    out["pred_ar2_int_mas1_c"] = pred_ar2
    out["pred_fw_int_mas1h_c"] = t_hat_fw

    # Alineación: la predicción hecha en i se compara con la realidad en i+paso_horizonte
    # MLP/firmware: horizonte 1 hora. AR(2)/ARX: un paso (si el paso es 60 min, coincide).
    h_mlp = max(1, int(round(60.0 / max(paso_min, 1e-6))))
    h_paso = 1

    def alinear(pred, horizonte, real):
        a = np.full(n, np.nan)
        r = np.full(n, np.nan)
        for i in range(n):
            j = i + horizonte
            if j < n:
                a[i] = pred[i]
                r[i] = real[j]
        return a, r

    p_mlp, r_mlp = alinear(pred_mlp_int, h_mlp, t_int)
    p_ar2, r_ar2 = alinear(pred_ar2, h_paso, t_int)
    p_fw, r_fw = alinear(t_hat_fw, h_mlp, t_int)
    p_ext, r_ext = alinear(pred_mlp_ext, h_mlp, t_ext)

    out["real_int_en_t1h_c"] = r_mlp
    out["real_int_en_t1_c"] = r_ar2
    out["real_ext_en_t1h_c"] = r_ext
    out["err_mlp_int_c"] = p_mlp - r_mlp
    out["err_abs_mlp_int_c"] = np.abs(out["err_mlp_int_c"])
    out["err_ar2_int_c"] = p_ar2 - r_ar2
    out["err_abs_ar2_int_c"] = np.abs(out["err_ar2_int_c"])
    out["err_fw_int_c"] = p_fw - r_fw
    out["err_abs_fw_int_c"] = np.abs(out["err_fw_int_c"])
    out["horizonte_mlp_pasos"] = h_mlp
    out["horizonte_ar2_pasos"] = h_paso
    return out


def agregar_arx_alineado(df: pd.DataFrame, a, b1, b2, c) -> pd.DataFrame:
    out = df.copy()
    t_int = out["t_int_c"].to_numpy(dtype=float)
    t_ext = out["t_ext_c"].to_numpy(dtype=float)
    n = len(out)
    pred = np.full(n, np.nan)
    for i in range(1, n):
        if np.isfinite(t_int[i]) and np.isfinite(t_int[i - 1]) and np.isfinite(t_ext[i]):
            pred[i] = arx_predecir(t_int[i], t_int[i - 1], t_ext[i], a, b1, b2, c)
    real = np.full(n, np.nan)
    real[:-1] = t_int[1:]
    # la predicción en i se compara con real en i+1; dejamos el error en la fila i
    out["pred_arx_int_mas1_c"] = pred
    out["err_arx_int_c"] = pred - real
    out["err_abs_arx_int_c"] = np.abs(out["err_arx_int_c"])
    return out


# ---------------------------------------------------------------------------
# Gráficos y Excel
# ---------------------------------------------------------------------------

def _backend_mpl() -> None:
    import matplotlib
    matplotlib.use("Agg")


def graficar(df: pd.DataFrame, xcorr: pd.DataFrame, carpeta: Path, es_ejemplo: bool, paso_min: float) -> list[Path]:
    _backend_mpl()
    import matplotlib.pyplot as plt

    carpeta.mkdir(parents=True, exist_ok=True)
    rutas = []
    aviso = "EJEMPLO SINTÉTICO — no son lecturas del banco" if es_ejemplo else None
    ts = pd.to_datetime(df["timestamp"])

    def _titulo(base: str) -> str:
        return f"{base}\n({aviso})" if aviso else base

    # 1) series temporal
    fig, ax = plt.subplots(figsize=(11, 5.2))
    if "t_ext_c" in df:
        ax.plot(ts, df["t_ext_c"], label="T exterior (DS18B20 NODO_EXT)", color="#1f4e79", lw=1.4)
    if "t_int_c" in df:
        ax.plot(ts, df["t_int_c"], label="T interior cápsula (SHT30 ambiental)", color="#c45911", lw=1.4)
    if "t_agua_c" in df and df["t_agua_c"].notna().any():
        ax.plot(ts, df["t_agua_c"], label="T agua (DS18B20 acuático)", color="#2e7d32", lw=1.0, alpha=0.8)
    def _adelantar(col, pasos):
        if col not in df:
            return None
        s = df[col].to_numpy(dtype=float)
        out = np.full(len(s), np.nan)
        h = max(1, int(pasos))
        if h < len(s):
            out[h:] = s[:-h]
        return out

    h_ar = int(df["horizonte_ar2_pasos"].iloc[0]) if "horizonte_ar2_pasos" in df else 1
    h_mlp = int(df["horizonte_mlp_pasos"].iloc[0]) if "horizonte_mlp_pasos" in df else 1
    # Se dibujan en el instante que predicen (t+1 / t+1 h), no en el origen.
    p_ar2 = _adelantar("pred_ar2_int_mas1_c", h_ar)
    p_mlp = _adelantar("pred_mlp_int_mas1h_c", h_mlp)
    p_arx = _adelantar("pred_arx_int_mas1_c", h_ar)
    if p_ar2 is not None and np.isfinite(p_ar2).any():
        ax.plot(ts, p_ar2, label="AR(2) en el instante predicho", color="#7b1fa2", lw=1.0, ls="--")
    if p_mlp is not None and np.isfinite(p_mlp).any():
        ax.plot(ts, p_mlp, label="MLP+cruce en el instante predicho (1 h)", color="#6a1b9a", lw=1.0, ls=":")
    if p_arx is not None and np.isfinite(p_arx).any():
        ax.plot(ts, p_arx, label="ARX en el instante predicho", color="#00796b", lw=1.0, ls="--")
    ax.set_xlabel("Hora (America/Santiago)")
    ax.set_ylabel("Temperatura (°C)")
    ax.set_title(_titulo("Temperaturas reales y predicciones"))
    ax.grid(True, alpha=0.3)
    ax.legend(loc="best", fontsize=8)
    fig.autofmt_xdate()
    fig.tight_layout()
    p1 = carpeta / "predicciones_vs_real.png"
    fig.savefig(p1, dpi=140)
    plt.close(fig)
    rutas.append(p1)

    # 2) pred vs real (AR2 y ARX si hay)
    fig, axes = plt.subplots(1, 2, figsize=(10, 4.4))
    pares = [
        ("AR(2) vigente / documentado", "real_int_en_t1_c", "pred_ar2_int_mas1_c"),
        ("MLP firmware + cruce (horizonte 1 h)", "real_int_en_t1h_c", "pred_mlp_int_mas1h_c"),
    ]
    if "pred_arx_int_mas1_c" in df:
        pares[1] = ("ARX reentrenado (con T_ext)", "real_int_en_t1_c", "pred_arx_int_mas1_c")
        # dejamos MLP en un tercer gráfico si hace falta; aquí ARX es lo pedido
    for ax, (titulo, col_r, col_p) in zip(axes, pares):
        if col_r not in df or col_p not in df:
            ax.set_visible(False)
            continue
        r = df[col_r].to_numpy(float)
        p = df[col_p].to_numpy(float)
        m = np.isfinite(r) & np.isfinite(p)
        ax.scatter(r[m], p[m], s=12, alpha=0.6, color="#1f4e79")
        if m.any():
            lo = float(min(r[m].min(), p[m].min()))
            hi = float(max(r[m].max(), p[m].max()))
            ax.plot([lo, hi], [lo, hi], color="gray", lw=1)
        ax.set_xlabel("Real T_int (°C)")
        ax.set_ylabel("Predicho (°C)")
        ax.set_title(titulo)
        ax.set_aspect("equal", adjustable="box")
        ax.grid(True, alpha=0.3)
    fig.suptitle(_titulo("Predicho frente a real"))
    fig.tight_layout()
    p2 = carpeta / "dispersion_pred_vs_real.png"
    fig.savefig(p2, dpi=140)
    plt.close(fig)
    rutas.append(p2)

    # 3) correlación cruzada
    fig, ax = plt.subplots(figsize=(9, 4.4))
    if xcorr is not None and len(xcorr):
        ax.plot(xcorr["lag_h"], xcorr["r"], color="#1f4e79", lw=1.6)
        ax.axhline(0, color="gray", lw=0.8)
        if xcorr["r"].notna().any():
            i = int(xcorr["r"].idxmax())
            ax.axvline(xcorr.loc[i, "lag_h"], color="#c45911", ls="--", lw=1,
                       label=f"máx r={xcorr.loc[i, 'r']:.3f} en {xcorr.loc[i, 'lag_h']:.2f} h")
            ax.legend(fontsize=8)
    ax.set_xlabel("Lag (h): adelanto del exterior respecto del interior")
    ax.set_ylabel("Correlación  corr(T_ext(t), T_int(t+lag))")
    ax.set_title(_titulo(f"Correlación cruzada exterior → interior (paso {paso_min:.1f} min)"))
    ax.grid(True, alpha=0.3)
    fig.tight_layout()
    p3 = carpeta / "correlacion_ext_int.png"
    fig.savefig(p3, dpi=140)
    plt.close(fig)
    rutas.append(p3)
    return rutas


def _hoja(ws, filas: list[list], encabezado=True) -> None:
    from openpyxl.styles import Font, Alignment, PatternFill
    from openpyxl.utils import get_column_letter

    header_font = Font(bold=True, color="FFFFFF")
    fill = PatternFill("solid", fgColor="1F4E79")
    for i, fila in enumerate(filas, start=1):
        for j, val in enumerate(fila, start=1):
            cell = ws.cell(i, j, val)
            if i == 1 and encabezado:
                cell.font = header_font
                cell.fill = fill
                cell.alignment = Alignment(wrap_text=True, vertical="center")
            if isinstance(val, float) and math.isfinite(val):
                cell.number_format = "0.000"
    for j in range(1, (len(filas[0]) if filas else 1) + 1):
        ws.column_dimensions[get_column_letter(j)].width = min(28, 12 + 2)


def _df_a_filas(df: pd.DataFrame) -> list[list]:
    cols = list(df.columns)
    filas = [cols]
    for row in df.itertuples(index=False):
        vals = []
        for v in row:
            if isinstance(v, datetime):
                vals.append(v.isoformat(timespec="seconds"))
            elif isinstance(v, (pd.Timestamp,)):
                vals.append(v.isoformat(timespec="seconds"))
            elif isinstance(v, float) and not math.isfinite(v):
                vals.append(None)
            elif isinstance(v, (np.floating,)):
                vals.append(float(v) if math.isfinite(float(v)) else None)
            elif isinstance(v, (np.integer,)):
                vals.append(int(v))
            else:
                try:
                    if pd.isna(v):
                        vals.append(None)
                    else:
                        vals.append(v)
                except Exception:
                    vals.append(v)
        filas.append(vals)
    return filas


def escribir_excel(ruta: Path, hojas: dict[str, pd.DataFrame | list[list]], nota: str) -> None:
    from openpyxl import Workbook

    wb = Workbook()
    # portada
    ws0 = wb.active
    ws0.title = "Resumen"
    lineas = nota.strip().splitlines() or [nota]
    _hoja(ws0, [["Campo"], *[[ln] for ln in lineas]], encabezado=True)
    ws0.column_dimensions["A"].width = 110

    for nombre, contenido in hojas.items():
        ws = wb.create_sheet(nombre[:31])
        if isinstance(contenido, pd.DataFrame):
            _hoja(ws, _df_a_filas(contenido))
        else:
            _hoja(ws, contenido)
    ruta.parent.mkdir(parents=True, exist_ok=True)
    wb.save(ruta)


def snippet_c(ar2, arx, paso_min: float, fecha: str) -> str:
    a, b1, b2 = ar2
    lineas = [
        f"/* Coeficientes reentrenados el {fecha} (America/Santiago).",
        f"   Paso de la serie: {paso_min:.1f} min. Revisar antes de pegarlos en el firmware.",
        "   El firmware actual usa la MLP de forecast_weights.h, no este AR(2)/ARX. */",
        f"constexpr float kAr2A  = {a:.8f}f;",
        f"constexpr float kAr2B1 = {b1:.8f}f;",
        f"constexpr float kAr2B2 = {b2:.8f}f;",
        "inline float ar2_int_c(float t, float t_prev) {",
        "    return kAr2A + kAr2B1 * t + kAr2B2 * t_prev;",
        "}",
    ]
    if arx is not None:
        a, b1, b2, c = arx
        lineas += [
            "",
            "/* ARX: T_int(t+1) = a + b1 T_int(t) + b2 T_int(t-1) + c T_ext(t) */",
            f"constexpr float kArxA  = {a:.8f}f;",
            f"constexpr float kArxB1 = {b1:.8f}f;",
            f"constexpr float kArxB2 = {b2:.8f}f;",
            f"constexpr float kArxC  = {c:.8f}f;",
            "inline float arx_int_c(float t, float t_prev, float t_ext) {",
            "    return kArxA + kArxB1 * t + kArxB2 * t_prev + kArxC * t_ext;",
            "}",
        ]
    return "\n".join(lineas) + "\n"


# ---------------------------------------------------------------------------
# Serie de ejemplo ( claramente rotulada )
# ---------------------------------------------------------------------------

def serie_ejemplo(horas: float = 48.0, paso_min: float = 5.0, semilla: int = 27) -> pd.DataFrame:
    """Cápsula pasiva (actuadores apagados): el interior sigue al exterior con retraso."""
    rng = np.random.default_rng(semilla)
    n = int(round(horas * 60.0 / paso_min))
    inicio = datetime(2026, 11, 25, 0, 0, tzinfo=ZONA)
    ts = [inicio + timedelta(minutes=paso_min * i) for i in range(n)]
    h = np.arange(n) * (paso_min / 60.0)
    # Día típico de primavera en Santiago + una deriva lenta
    t_ext = 17.0 + 6.8 * np.sin(2 * np.pi * (h - 9.0) / 24.0)
    t_ext += 0.9 * np.sin(2 * np.pi * h / 48.0)
    t_ext += rng.normal(0.0, 0.18, n)
    # Interior: filtro de 1er orden, tau ≈ 2,6 h, ligero sesgo de invernadero
    tau_h = 2.6
    dt_h = paso_min / 60.0
    t_int = np.empty(n)
    t_int[0] = t_ext[0] + 0.8
    for i in range(1, n):
        t_int[i] = t_int[i - 1] + (dt_h / tau_h) * ((t_ext[i] + 1.1) - t_int[i - 1])
    t_int += rng.normal(0.0, 0.07, n)
    # Agua: todavía más lenta
    tau_w = 8.0
    t_agua = np.empty(n)
    t_agua[0] = t_int[0] - 0.3
    for i in range(1, n):
        t_agua[i] = t_agua[i - 1] + (dt_h / tau_w) * (t_int[i] - 0.4 - t_agua[i - 1])
    t_agua += rng.normal(0.0, 0.05, n)
    return pd.DataFrame({
        "timestamp": ts,
        "t_int_c": t_int,
        "t_ext_c": t_ext,
        "t_agua_c": t_agua,
        "t_hat_firmware_c": np.nan,
        "auto": 0,
        "fan": 0,
        "fan2": 0,
        "heater": 0,
        "fuente": "EJEMPLO_SINTETICO",
    })


# ---------------------------------------------------------------------------
# Registro periódico
# ---------------------------------------------------------------------------

def modo_registrar(args: argparse.Namespace) -> int:
    ruta = Path(args.salida or "registro_pt.csv")
    url = args.url or URL_PANEL
    intervalo = max(15, int(args.intervalo_s))
    fin = None
    if args.duracion_h and args.duracion_h > 0:
        fin = time.time() + float(args.duracion_h) * 3600.0
    print(f"Registrando {url}")
    print(f"Intervalo: {intervalo} s  ({intervalo/60:.1f} min). Recomendado: 1 a 5 min, durante 24–48 h.")
    print(f"Archivo: {ruta.resolve()}")
    print("Ctrl+C para terminar. Modo baseline: AUTO 0 y actuadores apagados (FAN/HEAT/bombas en 0).")
    n_ok = n_fail = 0
    try:
        while True:
            ahora = datetime.now(tz=ZONA)
            try:
                obj = get_json(url)
                fila = extraer_muestra(obj, ahora)
                fila["fuente"] = url
                append_csv(ruta, fila)
                n_ok += 1
                ti = fila.get("t_int_c")
                te = fila.get("t_ext_c")
                th = fila.get("t_hat_firmware_c")
                print(
                    f"{ahora.strftime('%Y-%m-%d %H:%M:%S')} America/Santiago  "
                    f"T_int={_fmt(ti)}  T_ext={_fmt(te)}  t_hat_fw={_fmt(th)}  "
                    f"auto={fila.get('auto')}  acu={fila.get('modo_acu')}  amb={fila.get('modo_amb')}  n={n_ok}"
                )
                if ti is None and te is None:
                    print("  aviso: esta muestra no trae T interior ni T exterior (¿nodos sin enlace?).")
                if th is None:
                    print("  aviso: esta muestra no trae t_hat_c; el análisis puede recalcularla con la MLP.")
            except Exception as exc:
                n_fail += 1
                print(f"{ahora.strftime('%Y-%m-%d %H:%M:%S')} America/Santiago  error: {exc}")
            if fin is not None and time.time() >= fin:
                break
            time.sleep(intervalo)
    except KeyboardInterrupt:
        print("\nRegistro detenido por el usuario.")
    print(f"Listo. Muestras bien: {n_ok}. Fallos: {n_fail}. Archivo: {ruta.resolve()}")
    return 0


def _fmt(v) -> str:
    return "—" if v is None or (isinstance(v, float) and not math.isfinite(v)) else f"{float(v):.2f}"


# ---------------------------------------------------------------------------
# Análisis
# ---------------------------------------------------------------------------

def _split_temporal(n: int, holdout: float) -> tuple[slice, slice]:
    holdout = min(0.5, max(0.1, float(holdout)))
    n_test = max(8, int(round(n * holdout)))
    n_train = n - n_test
    if n_train < 8:
        raise ValueError(f"Serie demasiado corta para reentrenar (n={n}). Hace falta una corrida de varias horas.")
    return slice(0, n_train), slice(n_train, n)


def modo_analizar(args: argparse.Namespace, df_in: pd.DataFrame | None = None) -> int:
    pesos = cargar_pesos_mlp(Path(args.pesos) if args.pesos else None)
    if df_in is None:
        df_raw = cargar_serie(Path(args.entrada))
    else:
        df_raw = df_in.copy()

    es_ejemplo = bool(args.ejemplo) or (
        "fuente" in df_raw.columns and df_raw["fuente"].astype(str).str.contains("EJEMPLO", case=False, na=False).any()
    )
    paso_nativo = paso_mediano_min(df_raw)
    if args.paso_min and args.paso_min > 0:
        paso = float(args.paso_min)
        df = remuestrear(df_raw, paso)
    elif np.isfinite(paso_nativo) and paso_nativo < 20:
        # Los modelos vigentes son horarios; para compararlos remuestreamos a 60 min.
        paso = 60.0
        df = remuestrear(df_raw, paso)
    else:
        paso = paso_nativo if np.isfinite(paso_nativo) else 60.0
        df = df_raw.copy()

    if len(df) < 5:
        raise ValueError("Quedan menos de 5 puntos después de limpiar/remuestrear. Revisa el archivo de entrada.")

    df = agregar_predicciones(df, pesos, paso)

    # Correlación en la resolución nativa (mejor para ver el retraso) y también en el paso de análisis
    df_corr_base = df_raw if (np.isfinite(paso_nativo) and paso_nativo < paso) else df
    paso_corr = paso_mediano_min(df_corr_base)
    if not np.isfinite(paso_corr) or paso_corr <= 0:
        paso_corr = paso
        df_corr_base = df
    xcorr = correlacion_cruzada(
        df_corr_base["t_ext_c"].to_numpy(float),
        df_corr_base["t_int_c"].to_numpy(float),
        paso_corr,
    )
    lag_txt = "no calculable"
    if xcorr["r"].notna().any():
        i = int(xcorr["r"].idxmax())
        lag_txt = (
            f"r máx = {xcorr.loc[i, 'r']:.3f} con un retraso de "
            f"{xcorr.loc[i, 'lag_min']:.0f} min ({xcorr.loc[i, 'lag_h']:.2f} h)"
        )

    # Métricas de los modelos vigentes (sobre toda la serie alineada)
    filas_met = [
        metricas(df["real_int_en_t1_c"], df["pred_ar2_int_mas1_c"], "AR(2) documentado (coef. vigentes)"),
        metricas(df["real_int_en_t1h_c"], df["pred_mlp_int_mas1h_c"], "MLP firmware + cruce cápsula (horizonte 1 h)"),
    ]
    if df["pred_fw_int_mas1h_c"].notna().any() and df["real_int_en_t1h_c"].notna().any():
        filas_met.append(metricas(df["real_int_en_t1h_c"], df["pred_fw_int_mas1h_c"], "t_hat_c publicado por el firmware"))

    reent = None
    snippet = ""
    if args.reentrenar:
        # Ajuste en el tramo de entrenamiento; evaluación en holdout
        # Usamos solo filas con T_int y T_ext finitos, en orden temporal
        work = df.dropna(subset=["t_int_c", "t_ext_c"]).reset_index(drop=True)
        if len(work) < 16:
            raise ValueError("Hacen falta al menos 16 puntos con T_int y T_ext para reentrenar.")
        sl_tr, sl_te = _split_temporal(len(work), args.holdout)
        tr, te = work.iloc[sl_tr], work.iloc[sl_te]
        a2, b12, b22 = ajustar_ar2(tr["t_int_c"].to_numpy(float))
        ax, b1x, b2x, cx = ajustar_arx(tr["t_int_c"].to_numpy(float), tr["t_ext_c"].to_numpy(float))

        def pred_bloque(bloque, a, b1, b2, c=None):
            ti = bloque["t_int_c"].to_numpy(float)
            te_ = bloque["t_ext_c"].to_numpy(float)
            y, p2, px = [], [], []
            for i in range(1, len(ti) - 1 + 1):
                # i es el tiempo t; predice t+1; necesita t-1 => i>=1 y i+1 < n
                if i + 1 >= len(ti):
                    break
                if i < 1:
                    continue
                if not (np.isfinite(ti[i]) and np.isfinite(ti[i - 1]) and np.isfinite(ti[i + 1])):
                    continue
                y.append(ti[i + 1])
                p2.append(ar2_predecir(ti[i], ti[i - 1], a, b1, b2))
                if c is not None and np.isfinite(te_[i]):
                    px.append(arx_predecir(ti[i], ti[i - 1], te_[i], a, b1, b2, c))
                elif c is not None:
                    px.append(np.nan)
            return np.array(y, float), np.array(p2, float), np.array(px, float) if c is not None else None

        # Coeficientes VIGENTES (AR2 documentado) vs NUEVOS, en el mismo holdout
        y_te, p_old, _ = pred_bloque(te, AR2_A, AR2_B1, AR2_B2)
        _, p_new, _ = pred_bloque(te, a2, b12, b22)
        yx, _, p_arx = pred_bloque(te, ax, b1x, b2x, cx)
        # Entrenamiento (para transparencia, no para elegir el modelo)
        y_tr, p_tr_old, _ = pred_bloque(tr, AR2_A, AR2_B1, AR2_B2)
        _, p_tr_new, _ = pred_bloque(tr, a2, b12, b22)
        _, _, p_tr_arx = pred_bloque(tr, ax, b1x, b2x, cx)

        filas_met.extend([
            metricas(y_tr, p_tr_old, "AR(2) vigente — entrenamiento"),
            metricas(y_te, p_old, "AR(2) vigente — prueba (holdout)"),
            metricas(y_tr, p_tr_new, "AR(2) reentrenado — entrenamiento"),
            metricas(y_te, p_new, "AR(2) reentrenado — prueba (holdout)"),
            metricas(y_tr, p_tr_arx, "ARX reentrenado — entrenamiento"),
            metricas(yx, p_arx, "ARX reentrenado — prueba (holdout)"),
        ])
        # Predicción ARX sobre toda la serie (coeficientes del train, para el gráfico)
        df = agregar_arx_alineado(df, ax, b1x, b2x, cx)
        ahora = datetime.now(tz=ZONA).strftime("%Y-%m-%d %H:%M")
        snippet = snippet_c((a2, b12, b22), (ax, b1x, b2x, cx), paso, ahora)
        reent = {
            "paso_min": paso,
            "n_train": int(len(tr)),
            "n_test": int(len(te)),
            "holdout": args.holdout,
            "ar2_vigente": {"a": AR2_A, "b1": AR2_B1, "b2": AR2_B2},
            "ar2_nuevo": {"a": a2, "b1": b12, "b2": b22},
            "arx_nuevo": {"a": ax, "b1": b1x, "b2": b2x, "c": cx},
            "formula_ar2": f"T_int(t+1) = {a2:.5f} + {b12:.5f}·T_int(t) + ({b22:.5f})·T_int(t-1)",
            "formula_arx": (
                f"T_int(t+1) = {ax:.5f} + {b1x:.5f}·T_int(t) + ({b2x:.5f})·T_int(t-1) "
                f"+ {cx:.5f}·T_ext(t)"
            ),
        }

    salida = Path(args.salida or ("salida_ejemplo" if es_ejemplo else "salida"))
    if salida.suffix.lower() in {".xlsx", ".csv"}:
        carpeta = salida.parent if str(salida.parent) != "" else Path(".")
        excel_path = salida if salida.suffix.lower() == ".xlsx" else carpeta / (salida.stem + ".xlsx")
        csv_path = salida if salida.suffix.lower() == ".csv" else carpeta / (salida.stem + "_tabla.csv")
    else:
        carpeta = salida
        excel_path = carpeta / "comparacion_pred_vs_real.xlsx"
        csv_path = carpeta / "comparacion_pred_vs_real.csv"
    carpeta.mkdir(parents=True, exist_ok=True)

    figs = graficar(df, xcorr, carpeta, es_ejemplo, paso_corr)
    cols_tabla = [c for c in [
        "timestamp", "t_int_c", "t_ext_c", "t_agua_c",
        "t_hat_firmware_c", "pred_mlp_int_mas1h_c", "pred_ar2_int_mas1_c", "pred_arx_int_mas1_c",
        "real_int_en_t1_c", "real_int_en_t1h_c",
        "err_ar2_int_c", "err_abs_ar2_int_c", "err_mlp_int_c", "err_abs_mlp_int_c",
        "err_arx_int_c", "err_abs_arx_int_c", "err_fw_int_c", "err_abs_fw_int_c",
        "auto", "fan", "heater", "fuente",
    ] if c in df.columns]
    tabla = df[cols_tabla].copy()
    tabla.to_csv(csv_path, index=False, encoding="utf-8")
    met_df = pd.DataFrame(filas_met)

    nota = _nota_resumen(
        es_ejemplo=es_ejemplo,
        n_raw=len(df_raw),
        n=len(df),
        paso_nativo=paso_nativo,
        paso=paso,
        lag_txt=lag_txt,
        met_df=met_df,
        reent=reent,
        entrada=str(args.entrada) if args.entrada else "(serie de ejemplo)",
    )
    hojas = {
        "Comparacion": tabla,
        "Metricas": met_df,
        "Correlacion": xcorr,
        "Lecturas_paso": df[["timestamp", "t_int_c", "t_ext_c", "t_agua_c"] + [c for c in ("auto", "fan", "heater") if c in df.columns]],
    }
    if reent:
        hojas["Reentreno"] = pd.DataFrame([
            {"item": "paso_min", "valor": reent["paso_min"]},
            {"item": "n_train", "valor": reent["n_train"]},
            {"item": "n_test", "valor": reent["n_test"]},
            {"item": "AR2 vigente a, b1, b2", "valor": f"{AR2_A}, {AR2_B1}, {AR2_B2}"},
            {"item": "AR2 nuevo", "valor": reent["formula_ar2"]},
            {"item": "ARX nuevo", "valor": reent["formula_arx"]},
        ])
    escribir_excel(excel_path, hojas, nota)
    if snippet:
        (carpeta / "coeficientes_nuevos.h").write_text(snippet, encoding="utf-8")
        (carpeta / "coeficientes_nuevos.txt").write_text(snippet, encoding="utf-8")
    (carpeta / "resumen.txt").write_text(nota, encoding="utf-8")

    print(nota)
    print()
    print("Archivos:")
    print(f"  Excel:  {excel_path.resolve()}")
    print(f"  CSV:    {csv_path.resolve()}")
    for p in figs:
        print(f"  Figura: {p.resolve()}")
    if snippet:
        print(f"  Snippet C: {(carpeta / 'coeficientes_nuevos.h').resolve()}")
    if es_ejemplo:
        print("\n*** Esta corrida usó una SERIE DE EJEMPLO SINTÉTICA, no lecturas reales del banco. ***")
    return 0


def _nota_resumen(*, es_ejemplo, n_raw, n, paso_nativo, paso, lag_txt, met_df, reent, entrada) -> str:
    lineas = []
    lineas.append("Comparación predicción vs realidad — banco PT (Bará)")
    lineas.append(f"Generado: {datetime.now(tz=ZONA).strftime('%Y-%m-%d %H:%M:%S')} America/Santiago")
    if es_ejemplo:
        lineas.append("FUENTE DE DATOS: EJEMPLO SINTÉTICO (no son lecturas del banco).")
    lineas.append(f"Entrada: {entrada}")
    lineas.append(f"Muestras leídas: {n_raw}. Tras remuestrear a {paso:.1f} min: {n}. Paso nativo ≈ {paso_nativo:.2f} min.")
    lineas.append("")
    lineas.append("Sensores (firmware actual):")
    lineas.append("  T interior (aire de la cápsula): SHT30 del nodo ambiental, campo amb.temp_c.")
    lineas.append("  T exterior: DS18B20 del nodo NODO_EXT, llega por ESP-NOW; campo amb.t_ext_c o ext.temp_c.")
    lineas.append("  T agua (no es el aire interior): DS18B20 del nodo acuático, campo temp_c de primer nivel.")
    lineas.append("  Predicción publicada: amb.t_hat_c = T_int + (T_ext_hat − T_ext).")
    lineas.append("  También: amb.t_ext_prev_c (T_ext de hace ~1 h) y amb.t_ext_hat_c (MLP, horizonte 1 h).")
    lineas.append("  El firmware usa una MLP (Santiago, horizonte 1/3/6 h), no el AR(2), para T_ext_hat.")
    lineas.append("  Si t_hat_c viene en la serie, esa predicción publicada se usa con prioridad en las métricas del firmware.")
    lineas.append("")
    lineas.append(f"Correlación cruzada T_ext → T_int: {lag_txt}.")
    lineas.append("")
    lineas.append("Métricas (°C). MAPE se calcula solo si |real| ≥ 1 °C.")
    for _, r in met_df.iterrows():
        lineas.append(
            f"  {r['modelo']}: n={r['n']}  MAE={r['MAE_C']:.3f}  RMSE={r['RMSE_C']:.3f}  MAPE={r['MAPE_pct']:.2f} %"
            if np.isfinite(r["MAE_C"]) else f"  {r['modelo']}: sin pares alineados"
        )
    if reent:
        lineas.append("")
        lineas.append("Reentrenamiento (mínimos cuadrados, corte temporal, sin barajar):")
        lineas.append(f"  Entrenamiento: {reent['n_train']} puntos. Prueba (holdout final): {reent['n_test']} puntos.")
        lineas.append(f"  AR(2) nuevo: {reent['formula_ar2']}")
        lineas.append(f"  ARX  nuevo: {reent['formula_arx']}")
        lineas.append("  El término c de ARX estima cuánto aporta T_ext(t) a T_int(t+1) ya descontado el auto-regresivo.")
        lineas.append("  Estos coeficientes NO se copiaron al firmware. Revisar el snippet C antes de usarlo.")
    lineas.append("")
    lineas.append("El tablero en Vercel solo guarda la última lectura (banco/latest.json), no un historial.")
    lineas.append("Por eso el modo --registrar va acumulando un CSV en el PC a un intervalo fijo.")
    return "\n".join(lineas) + "\n"


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

def construir_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(
        description="Tabla predicción vs realidad, correlación ext→int, y reentrenamiento AR(2)/ARX del banco PT.",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=(
            "Ejemplos:\n"
            "  py -3 pt_prediccion_vs_real.py --ejemplo --reentrenar\n"
            "  py -3 pt_prediccion_vs_real.py --registrar --url http://192.168.4.1/api/state --intervalo-s 120 --salida registro_pt.csv\n"
            "  py -3 pt_prediccion_vs_real.py --entrada registro_pt.csv --reentrenar --salida informe\n"
        ),
    )
    p.add_argument("--registrar", action="store_true", help="Consultar el API periódicamente y agregar filas a un CSV.")
    p.add_argument("--ejemplo", action="store_true", help="Correr el análisis con una serie sintética claramente rotulada.")
    p.add_argument("--reentrenar", action="store_true", help="Ajustar AR(2) y ARX por mínimos cuadrados y exportar coeficientes.")
    p.add_argument("--entrada", help="CSV/JSON/JSONL con la serie (análisis).")
    p.add_argument("--salida", help="Carpeta o archivo de salida (CSV de registro, o carpeta del informe).")
    p.add_argument("--url", help=f"URL de /api/state para --registrar. Por defecto: {URL_PANEL}")
    p.add_argument("--intervalo-s", type=int, default=120, help="Periodo de muestreo al registrar, en segundos (default 120).")
    p.add_argument("--duracion-h", type=float, default=0, help="Duración del registro en horas (0 = hasta Ctrl+C).")
    p.add_argument("--paso-min", type=float, default=0, help="Remuestreo del análisis en minutos (0 = 60 min si la serie es densa).")
    p.add_argument("--holdout", type=float, default=0.25, help="Fracción final de la serie para prueba al reentrenar (default 0.25).")
    p.add_argument("--pesos", help="Ruta alternativa a mlp_santiago_pesos.json.")
    return p


def main(argv: list[str] | None = None) -> int:
    _utf8_stdio()
    args = construir_parser().parse_args(argv)
    try:
        if args.registrar:
            return modo_registrar(args)
        if args.ejemplo:
            df = serie_ejemplo()
            if args.salida:
                out = Path(args.salida)
                raw_dir = out if out.suffix == "" else out.parent
            else:
                raw_dir = DIR_SCRIPT / "ejemplos"
            raw_dir.mkdir(parents=True, exist_ok=True)
            raw_csv = raw_dir / "serie_ejemplo.csv"
            # CSV de ejemplo con timestamp ISO
            tmp = df.copy()
            tmp["timestamp"] = [t.isoformat(timespec="seconds") for t in tmp["timestamp"]]
            tmp.to_csv(raw_csv, index=False, encoding="utf-8")
            args.entrada = str(raw_csv)
            if not args.salida:
                args.salida = str(DIR_SCRIPT / "salida_ejemplo")
            args.reentrenar = True  # el ejemplo siempre muestra también el reentreno
            return modo_analizar(args, df_in=df)
        if not args.entrada:
            print("Indica --entrada archivo.csv, o usa --ejemplo, o --registrar. Ver --help.", file=sys.stderr)
            return 2
        return modo_analizar(args)
    except Exception as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
