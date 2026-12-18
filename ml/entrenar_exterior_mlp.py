"""MLP 2-2-1 de la temperatura exterior a +1 h.

Mismo estilo que la MLP de la cápsula: entrada de ahora y de hace ~1 h,
oculta de 2 ReLU, salida lineal. Solo t_ext_c de registro_pt_modos.
No usa t_agua, no usa Búzios, no interpola huecos (tampoco el de las 22:27).
"""

from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path

os.environ.setdefault("TF_CPP_MIN_LOG_LEVEL", "2")

import matplotlib

matplotlib.use("Agg")
import matplotlib.dates as mdates
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
import tensorflow as tf

TZ = "America/Santiago"
TOL = pd.Timedelta(seconds=90)
MAX_GAP_S = 180
HORIZON = pd.Timedelta(hours=1)
SEED = 42
CSV_SHA = "0b1cab9858df5c793e0b4efbf526fe3463560f618029924e8419d544e23f57c0"

CSV = Path(
    r"C:\Users\pablo\AppData\Local\Cursor\AgentStores\cursor_agent_stores"
    r"\bc-22c810c0-09dc-4bfb-83d1-424f447e6daf\files"
    r"\internal\reentrenamiento-capsula\registro_pt_modos_c0cf.csv"
)
RUN = Path(r"D:\PT\practica\ml\runs\2026-11-30-exterior")
HEADER_COPIES = (
    Path(r"D:\PT\Firmware_finales\PT_Exterior\forecast_weights.h"),
    Path(r"D:\PT\Firmware_Arduino\PT_Exterior\PT_Exterior\forecast_weights.h"),
)


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def load_exterior(path: Path) -> pd.DataFrame:
    frame = pd.read_csv(path, usecols=["timestamp", "t_ext_c"])
    frame["timestamp"] = pd.to_datetime(frame["timestamp"], utc=True).dt.tz_convert(TZ)
    frame = frame.sort_values("timestamp")
    if frame["timestamp"].duplicated().any():
        raise RuntimeError("timestamps duplicados")
    return frame.set_index("timestamp")


def split_gaps(frame: pd.DataFrame, max_gap_s: float = MAX_GAP_S) -> list[pd.DataFrame]:
    if frame.empty:
        return []
    pieces: list[pd.DataFrame] = []
    start = 0
    index = frame.index
    for i in range(1, len(index)):
        gap_s = (index[i] - index[i - 1]).total_seconds()
        if gap_s > max_gap_s:
            pieces.append(frame.iloc[start:i])
            start = i
    pieces.append(frame.iloc[start:])
    return pieces


def piece_span(frame: pd.DataFrame) -> dict:
    diffs = frame.index.to_series().diff().dt.total_seconds().dropna()
    return {
        "n": int(len(frame)),
        "inicio": frame.index[0].isoformat(),
        "fin": frame.index[-1].isoformat(),
        "dt_mediano_s": float(diffs.median()) if len(diffs) else None,
        "dt_max_s": float(diffs.max()) if len(diffs) else None,
    }


def nearest_pos(index: pd.DatetimeIndex, moment: pd.Timestamp, tol: pd.Timedelta) -> int | None:
    if len(index) == 0:
        return None
    target = pd.Timestamp(moment)
    if target.tzinfo is None:
        target = target.tz_localize(TZ)
    else:
        target = target.tz_convert(TZ)
    deltas = np.abs(index - target)
    pos = int(np.argmin(deltas.to_numpy()))
    if deltas[pos] <= tol:
        return pos
    return None


def at(frame: pd.DataFrame, moment: pd.Timestamp) -> tuple[float, pd.Timestamp] | None:
    pos = nearest_pos(frame.index, moment, TOL)
    if pos is None:
        return None
    value = float(frame.iloc[pos]["t_ext_c"])
    if not np.isfinite(value):
        return None
    return value, frame.index[pos]


def sample_at(frame: pd.DataFrame, origin: pd.Timestamp) -> dict | None:
    current = at(frame, origin)
    lag = at(frame, origin - HORIZON)
    label = at(frame, origin + HORIZON)
    if None in (current, lag, label):
        return None
    return {
        "t": origin.isoformat(),
        "t_lag": lag[1].isoformat(),
        "t_etiqueta": label[1].isoformat(),
        "t_ext": current[0],
        "t_ext_lag": lag[0],
        "y": label[0],
    }


def dense_rows(frame: pd.DataFrame, label_lo: pd.Timestamp, label_hi: pd.Timestamp) -> list[dict]:
    rows: list[dict] = []
    for origin in frame.index:
        if origin > label_hi:
            continue
        row = sample_at(frame, origin)
        if row is None:
            continue
        label_time = pd.Timestamp(row["t_etiqueta"])
        if label_time < label_lo or label_time > label_hi:
            continue
        rows.append(row)
    return rows


def hourly_rows(frame: pd.DataFrame, t_lo: pd.Timestamp, t_hi: pd.Timestamp) -> list[dict]:
    if frame.empty:
        return []
    first = (frame.index[0] + HORIZON).ceil("h")
    last = (frame.index[-1] - HORIZON).floor("h")
    if first > last:
        return []
    rows: list[dict] = []
    for origin in pd.date_range(first, last, freq="h", tz=TZ):
        if origin < t_lo or origin > t_hi:
            continue
        row = sample_at(frame, origin)
        if row is None:
            continue
        label_time = pd.Timestamp(row["t_etiqueta"])
        if label_time < t_lo or label_time > t_hi:
            continue
        rows.append(row)
    return rows


def rows_on(builder, pieces: list[pd.DataFrame], *bounds) -> list[dict]:
    found: list[dict] = []
    for piece in pieces:
        found.extend(builder(piece, *bounds))
    return found


def errores(real: np.ndarray, pred: np.ndarray) -> dict:
    residual = pred - real
    return {
        "n": int(len(real)),
        "rmse_c": float(np.sqrt(np.mean(residual**2))),
        "mae_c": float(np.mean(np.abs(residual))),
        "sesgo_c": float(np.mean(residual)),
    }


def c_floats(values: np.ndarray) -> str:
    flat = np.asarray(values, dtype=np.float32).reshape(-1)
    parts = [format(float(v), ".8e") + "f" for v in flat]
    lines = []
    for offset in range(0, len(parts), 4):
        lines.append("    " + ", ".join(parts[offset : offset + 4]) + ",")
    return "\n".join(lines)


def forward_f32(
    raw: np.ndarray,
    kernel1: np.ndarray,
    bias1: np.ndarray,
    kernel2: np.ndarray,
    bias2: np.ndarray,
    x_mean: np.ndarray,
    x_std: np.ndarray,
    y_mean: float,
    y_std: float,
) -> np.ndarray:
    """Mismo orden que forecast_weights.h: acumulador float32, ReLU en la oculta."""
    out = np.empty(len(raw), dtype=np.float64)
    mean = x_mean.astype(np.float32)
    std = x_std.astype(np.float32)
    y_mean32 = np.float32(y_mean)
    y_std32 = np.float32(y_std)
    for i, row in enumerate(raw.astype(np.float32)):
        x = (row - mean) / std
        hidden = bias1.astype(np.float32).copy()
        for src in range(kernel1.shape[0]):
            hidden = hidden + np.float32(x[src]) * kernel1[src]
        hidden = np.maximum(hidden, np.float32(0))
        y = bias2.astype(np.float32).copy()
        for src in range(kernel2.shape[0]):
            y = y + np.float32(hidden[src]) * kernel2[src]
        out[i] = float(y[0] * y_std32 + y_mean32)
    return out


def write_header(
    path: Path,
    kernel1: np.ndarray,
    bias1: np.ndarray,
    kernel2: np.ndarray,
    bias2: np.ndarray,
    x_mean: np.ndarray,
    x_std: np.ndarray,
    y_mean: float,
    y_std: float,
) -> None:
    text = f"""#pragma once
/* MLP 2-2-1 de la temperatura exterior, corrida
   practica/ml/runs/2026-11-30-exterior.
   Entradas, en este orden: t_ext ahora, t_ext hace ~1 h.
   Cada entrada tiene su media y su desviacion. La salida es t_ext a +1 h,
   en C, ya desescalada. No usa t_agua. No escribe el GPIO. */
namespace extforecast {{

constexpr float kForecastXMean[2] = {{
{c_floats(x_mean)}
}};
constexpr float kForecastXStd[2] = {{
{c_floats(x_std)}
}};
constexpr float kForecastYMean = {float(np.float32(y_mean)):.8e}f;
constexpr float kForecastYStd = {float(np.float32(y_std)):.8e}f;

/* kernel Keras (entrada, neurona), fila a fila, luego el sesgo. */
constexpr float kForecastW1[4] = {{
{c_floats(kernel1)}
}};
constexpr float kForecastB1[2] = {{
{c_floats(bias1)}
}};
constexpr float kForecastW2[2] = {{
{c_floats(kernel2)}
}};
constexpr float kForecastB2 = {float(np.float32(bias2.reshape(-1)[0])):.8e}f;

inline void forecast_layer(const float *w, const float *b, const float *x,
                           int n_in, int n_out, bool relu, float *y) {{
    for (int n = 0; n < n_out; ++n) {{
        float s = b[n];
        for (int i = 0; i < n_in; ++i) s += w[i * n_out + n] * x[i];
        y[n] = relu ? (s > 0.f ? s : 0.f) : s;
    }}
}}

/* t_ext ahora y t_ext hace ~1 h. Devuelve t_ext a +1 h, en C. */
inline float forecast_c(float t_now, float t_prev) {{
    const float raw[2] = {{t_now, t_prev}};
    float x[2];
    for (int i = 0; i < 2; ++i) x[i] = (raw[i] - kForecastXMean[i]) / kForecastXStd[i];
    float h[2];
    forecast_layer(kForecastW1, kForecastB1, x, 2, 2, true, h);
    float y[1];
    const float b2[1] = {{kForecastB2}};
    forecast_layer(kForecastW2, b2, h, 2, 1, false, y);
    return y[0] * kForecastYStd + kForecastYMean;
}}

}}  // namespace extforecast
"""
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8", newline="\n")


def jsonable(value):
    if isinstance(value, dict):
        return {str(key): jsonable(item) for key, item in value.items()}
    if isinstance(value, (list, tuple)):
        return [jsonable(item) for item in value]
    if isinstance(value, (np.floating, float)):
        number = float(value)
        return number if np.isfinite(number) else None
    if isinstance(value, (np.integer, int)):
        return int(value)
    if isinstance(value, (np.bool_, bool)):
        return bool(value)
    if value is None or isinstance(value, str):
        return value
    raise TypeError(type(value))


def main() -> None:
    digest = sha256(CSV)
    if digest != CSV_SHA:
        raise RuntimeError("el CSV no es el registro_pt_modos ya auditado")
    raw = load_exterior(CSV)
    n_vacio = int((~np.isfinite(raw["t_ext_c"].to_numpy(dtype=float))).sum())
    valid = raw[np.isfinite(raw["t_ext_c"].to_numpy(dtype=float))].copy()
    pieces = split_gaps(valid)
    gaps = []
    for left, right in zip(pieces, pieces[1:]):
        gaps.append(
            {
                "antes": left.index[-1].isoformat(),
                "despues": right.index[0].isoformat(),
                "s": float((right.index[0] - left.index[-1]).total_seconds()),
                "interpolado": 0,
            }
        )
    if not any(item["antes"].startswith("2026-11-29T22:27") for item in gaps):
        raise RuntimeError("no apareció el corte de las 22:27; no se sigue")

    start = valid.index[0]
    end = valid.index[-1]
    duration = end - start
    val_start = start + 0.60 * duration
    cut = start + 0.75 * duration
    before_val = val_start - pd.Timedelta(nanoseconds=1)
    before_cut = cut - pd.Timedelta(nanoseconds=1)

    fit_rows = rows_on(dense_rows, pieces, start, before_val)
    val_rows = rows_on(dense_rows, pieces, val_start, before_cut)
    test_rows = rows_on(hourly_rows, pieces, cut, end)
    if len(fit_rows) < 30 or len(val_rows) < 10 or len(test_rows) < 3:
        raise RuntimeError(
            f"pocas muestras: fit {len(fit_rows)} val {len(val_rows)} test {len(test_rows)}"
        )

    gap_points = [(pd.Timestamp(item["antes"]), pd.Timestamp(item["despues"])) for item in gaps]
    for row in fit_rows + val_rows + test_rows:
        lag_time = pd.Timestamp(row["t_lag"])
        label_time = pd.Timestamp(row["t_etiqueta"])
        for gap_before, gap_after in gap_points:
            if lag_time <= gap_before and label_time >= gap_after:
                raise RuntimeError("una muestra cruza un hueco")

    x_fit = np.array([[row["t_ext"], row["t_ext_lag"]] for row in fit_rows], dtype=np.float64)
    y_fit = np.array([row["y"] for row in fit_rows], dtype=np.float64)
    x_val = np.array([[row["t_ext"], row["t_ext_lag"]] for row in val_rows], dtype=np.float64)
    y_val = np.array([row["y"] for row in val_rows], dtype=np.float64)
    x_test = np.array([[row["t_ext"], row["t_ext_lag"]] for row in test_rows], dtype=np.float64)
    y_test = np.array([row["y"] for row in test_rows], dtype=np.float64)
    persistencia = x_test[:, 0].copy()

    x_mean = x_fit.mean(axis=0)
    x_std = x_fit.std(axis=0)
    y_mean = float(y_fit.mean())
    y_std = float(y_fit.std())
    if np.any(x_std == 0.0) or y_std == 0.0:
        raise RuntimeError("desviación nula en el ajuste")

    tf.keras.utils.set_random_seed(SEED)
    model = tf.keras.Sequential(
        [
            tf.keras.layers.Input(shape=(2,)),
            tf.keras.layers.Dense(
                2,
                activation="relu",
                kernel_regularizer=tf.keras.regularizers.l2(1e-3),
            ),
            tf.keras.layers.Dense(1, activation="linear"),
        ]
    )
    model.compile(optimizer=tf.keras.optimizers.Adam(learning_rate=1e-3), loss="mse")
    history = model.fit(
        (x_fit - x_mean) / x_std,
        (y_fit - y_mean) / y_std,
        validation_data=((x_val - x_mean) / x_std, (y_val - y_mean) / y_std),
        epochs=200,
        batch_size=32,
        shuffle=True,
        verbose=0,
        callbacks=[
            tf.keras.callbacks.EarlyStopping(
                monitor="val_loss", patience=15, restore_best_weights=True
            )
        ],
    )
    pred = model.predict((x_test - x_mean) / x_std, verbose=0).reshape(-1) * y_std + y_mean
    dense1 = model.layers[0]
    dense2 = model.layers[1]
    kernel1, bias1 = dense1.get_weights()
    kernel2, bias2 = dense2.get_weights()
    kernel1 = kernel1.astype(np.float32)
    bias1 = bias1.astype(np.float32)
    kernel2 = kernel2.astype(np.float32)
    bias2 = bias2.astype(np.float32)
    if kernel1.shape != (2, 2) or bias1.shape != (2,) or kernel2.shape != (2, 1) or bias2.shape != (1,):
        raise RuntimeError("la red entrenada no es 2-2-1")
    pred_f32 = forward_f32(x_test, kernel1, bias1, kernel2, bias2, x_mean, x_std, y_mean, y_std)
    max_abs = float(np.max(np.abs(pred_f32 - pred)))
    if max_abs > 1e-4:
        raise RuntimeError(f"el avance float32 no coincide con Keras: {max_abs}")

    score_mlp = errores(y_test, pred_f32)
    score_pers = errores(y_test, persistencia)
    RUN.mkdir(parents=True, exist_ok=True)
    model.save(RUN / "model.keras")
    header_path = RUN / "forecast_weights.h"
    write_header(header_path, kernel1, bias1, kernel2, bias2, x_mean, x_std, y_mean, y_std)
    header_text = header_path.read_text(encoding="utf-8")
    for copy in HEADER_COPIES:
        copy.write_text(header_text, encoding="utf-8", newline="\n")

    table = pd.DataFrame(
        {
            "t": [row["t"] for row in test_rows],
            "t_lag": [row["t_lag"] for row in test_rows],
            "t_etiqueta": [row["t_etiqueta"] for row in test_rows],
            "t_ext": x_test[:, 0],
            "t_ext_lag": x_test[:, 1],
            "y": y_test,
            "persistencia": persistencia,
            "mlp": pred_f32,
        }
    )
    table.to_csv(RUN / "test_predictions.csv", index=False)

    labels = pd.to_datetime(table["t_etiqueta"]).dt.tz_convert(TZ)
    fig, ax = plt.subplots(figsize=(8.6, 4.4))
    x = labels.dt.tz_localize(None)
    ax.plot(x, table["y"], color="#202124", lw=2.2, label="medida +1 h")
    ax.plot(x, table["persistencia"], color="#1a73e8", lw=1.3, label="persistencia")
    ax.plot(x, table["mlp"], color="#a142f4", lw=1.3, label="MLP 2-2-1")
    ax.set_xlabel("Hora de la etiqueta (America/Santiago)")
    ax.set_ylabel("Temperatura exterior (°C)")
    ax.set_title("Prueba a +1 h, temperatura exterior")
    ax.xaxis.set_major_formatter(mdates.DateFormatter("%d %H:%M"))
    ax.legend(fontsize=8, frameon=False)
    fig.tight_layout()
    fig.savefig(RUN / "pred_vs_real.png", dpi=140)
    plt.close(fig)

    metrics = {
        "fuente": str(CSV),
        "sha256": digest,
        "columnas_leidas": ["timestamp", "t_ext_c"],
        "no_usado": [
            "t_agua_c",
            "t_int_c",
            "t_ext_prev_c",
            "t_ext_hat_c",
            "t_hat_firmware_c",
            "registro_pt_809f.csv",
            "serie_ejemplo_263e.csv",
            "Búzios",
        ],
        "zona": TZ,
        "horizonte": "1 h",
        "tolerancia_emparejado_s": 90,
        "hueco_max_mismo_tramo_s": MAX_GAP_S,
        "n_filas_csv": int(len(raw)),
        "n_t_ext_vacio": n_vacio,
        "n_t_ext_finito": int(len(valid)),
        "regla": (
            "Serie solo con t_ext_c finito. Hueco mayor que 180 s corta la pieza; "
            "no se interpola. Cada muestra usa t_ext(t) y t_ext(t-1 h) de la misma pieza, "
            "emparejados a ±90 s, y la etiqueta es t_ext(t+1 h) de esa pieza. "
            "Corte temporal al 60 % y al 75 % del reloj entre la primera y la última t_ext. "
            "El ajuste y la validación son densos; la prueba son orígenes horarios del último 25 %. "
            "El escalador sale solo del ajuste."
        ),
        "inicio": start.isoformat(),
        "fin": end.isoformat(),
        "val_start": val_start.isoformat(),
        "corte_75": cut.isoformat(),
        "piezas": [piece_span(piece) for piece in pieces],
        "huecos": gaps,
        "corte_22_27_interpolado": 0,
        "arquitectura": "2 → 2 ReLU → 1 lineal",
        "entradas": ["t_ext(t)", "t_ext(t-1h)"],
        "salida": "t_ext(t+1h)",
        "n_params": int(model.count_params()),
        "n_fit_denso": int(len(fit_rows)),
        "n_val_denso": int(len(val_rows)),
        "n_test_horario": int(len(test_rows)),
        "epochs_ran": int(len(history.history["loss"])),
        "best_epoch": int(int(np.argmin(history.history["val_loss"])) + 1),
        "learning_rate": 0.001,
        "batch_size": 32,
        "l2": 0.001,
        "patience": 15,
        "seed": SEED,
        "shuffle": "solo dentro del ajuste; el corte es temporal",
        "x_mean": [float(v) for v in x_mean],
        "x_std": [float(v) for v in x_std],
        "y_mean": y_mean,
        "y_std": y_std,
        "max_abs_keras_vs_f32_c": max_abs,
        "prueba_horaria": {"mlp": score_mlp, "persistencia": score_pers},
        "tensorflow": tf.__version__,
        "pesos": str(header_path),
        "copias_firmware": [str(path) for path in HEADER_COPIES],
    }
    (RUN / "metrics.json").write_text(
        json.dumps(jsonable(metrics), indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8",
    )
    print(json.dumps(jsonable(metrics["prueba_horaria"]), indent=2))
    print("n_test", len(test_rows), "epochs", metrics["epochs_ran"], "best", metrics["best_epoch"])
    print("header", header_path)


if __name__ == "__main__":
    main()
