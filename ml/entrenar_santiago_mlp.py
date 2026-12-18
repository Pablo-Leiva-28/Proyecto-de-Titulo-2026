"""MLP de Búzios reentrenada con la temperatura horaria de Santiago.

Misma pila que practica/ml/train.py: 32 ReLU, 8 ReLU, 3 ReLU y 3 lineal
(+1 h, +3 h, +6 h). Lee datos/santiago_horario.json y no descarga nada.
Ese JSON solo trae temperature_2m, y el nodo terrestre llama
forecast_c(t_ahora, t_hace_una_hora): la entrada son esas dos lecturas.
No fabrica horas ni otras variables. No escribe la corrida de Búzios.
"""

from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path

os.environ.setdefault("TF_CPP_MIN_LOG_LEVEL", "2")

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
import tensorflow as tf

ROOT = Path(__file__).resolve().parent
RAW = ROOT / "datos" / "santiago_horario.json"
RUN_DIR = ROOT / "runs" / "2026-11-23-santiago"
BUZIOS_DIR = ROOT / "runs" / "2026-10-09-buzios"
HEADER = (
    Path(r"D:\PT\Firmware_Arduino\PT_Ambiental_banco\PT_Ambiental")
    / "forecast_weights.h"
)

HORIZONS = (1, 3, 6)
SEED = 42
BATCH = 64
# 2026-11-22 corrió las 80 épocas y la mejor val_loss quedó en la última.
# Cuatro veces ese tope; la paciencia de 10 sigue cortando si la validación se estanca.
MAX_EPOCHS = 320
PATIENCE = 10
# RMSE de test a +1 h de esa corrida (el 1,933 °C ya cargado en el nodo).
PREVIOUS_H1_RMSE_C = 1.9327603487338925
LEARNING_RATE = 1e-3
# Misma proporción que Búzios (2 años / 6 meses / 6 meses de un tramo de 3 años).
TRAIN_NUM = 2
TRAIN_DEN = 3
VAL_NUM = 5
VAL_DEN = 6


def _sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def load_series(path: Path) -> tuple[pd.DataFrame, dict]:
    doc = json.loads(path.read_text(encoding="utf-8"))
    hourly = doc.get("hourly") or {}
    keys = list(hourly.keys())
    if keys != ["time", "temperature_2m"]:
        raise RuntimeError(
            "santiago_horario.json no trae solo time y temperature_2m: " + ",".join(keys)
        )
    times = hourly["time"]
    temps = hourly["temperature_2m"]
    if len(times) != len(temps) or len(times) < 24 * 14:
        raise RuntimeError("la serie de Santiago no tiene suficientes horas pareadas")
    frame = pd.DataFrame({"time": pd.to_datetime(times), "temperature_2m": temps})
    null_rows = int(frame["temperature_2m"].isna().sum())
    if null_rows:
        raise RuntimeError("hay temperaturas nulas; no se rellenan")
    if not np.isfinite(frame["temperature_2m"].to_numpy(dtype=np.float64)).all():
        raise RuntimeError("hay temperaturas no finitas")
    duplicate_rows = int(frame["time"].duplicated().sum())
    if duplicate_rows:
        raise RuntimeError("hay horas duplicadas; no se elige una")
    frame = frame.sort_values("time").set_index("time")
    diffs = frame.index.to_series().diff().dropna()
    gap_hours = int((diffs != pd.Timedelta(hours=1)).sum())
    if gap_hours:
        raise RuntimeError("hay huecos; no se interpolan")
    meta = {
        "lat": float(doc["latitude"]),
        "lon": float(doc["longitude"]),
        "timezone": str(doc["timezone"]),
        "elevation_m": float(doc["elevation"]),
        "raw_rows": int(len(frame)),
        "null_rows_dropped": null_rows,
        "duplicate_rows_dropped": duplicate_rows,
        "gaps_longer_than_1h": gap_hours,
        "time_start": frame.index.min().isoformat(sep=" "),
        "time_end": frame.index.max().isoformat(sep=" "),
    }
    return frame, meta


def build_samples(frame: pd.DataFrame) -> tuple[dict[str, dict[str, np.ndarray]], dict]:
    start = frame.index.min()
    span_hours = int((frame.index.max() - start) / pd.Timedelta(hours=1))
    train_end = start + pd.Timedelta(hours=(span_hours * TRAIN_NUM) // TRAIN_DEN)
    val_end = start + pd.Timedelta(hours=(span_hours * VAL_NUM) // VAL_DEN)
    lookup = {stamp: float(temp) for stamp, temp in frame["temperature_2m"].items()}

    buckets: dict[str, list[int]] = {"train": [], "val": [], "test": []}
    origins: list[pd.Timestamp] = []
    inputs: list[np.ndarray] = []
    targets: list[np.ndarray] = []
    persistence: list[np.ndarray] = []
    daily: list[np.ndarray] = []

    for origin in frame.index:
        needed = [
            origin - pd.Timedelta(hours=1),
            origin,
            *[origin + pd.Timedelta(hours=h) for h in HORIZONS],
            *[origin + pd.Timedelta(hours=h - 24) for h in HORIZONS],
        ]
        if any(stamp not in lookup for stamp in needed):
            continue
        plus6 = origin + pd.Timedelta(hours=HORIZONS[-1])
        if origin < train_end and plus6 < train_end:
            split = "train"
        elif origin >= train_end and plus6 < val_end:
            split = "val"
        elif origin >= val_end:
            split = "test"
        else:
            continue
        recent = lookup[origin]
        previous = lookup[origin - pd.Timedelta(hours=1)]
        future = [lookup[origin + pd.Timedelta(hours=h)] for h in HORIZONS]
        yesterday = [lookup[origin + pd.Timedelta(hours=h - 24)] for h in HORIZONS]
        buckets[split].append(len(origins))
        origins.append(origin)
        inputs.append(np.array([recent, previous], dtype=np.float64))
        targets.append(np.array(future, dtype=np.float64))
        persistence.append(np.repeat(recent, 3))
        daily.append(np.array(yesterday, dtype=np.float64))

    train_rows = frame.loc[(frame.index >= start) & (frame.index < train_end), "temperature_2m"]
    temp_mean = float(train_rows.mean())
    temp_std = float(train_rows.std(ddof=0))
    if temp_std == 0.0:
        raise RuntimeError("desviación nula en el entrenamiento; no se normaliza")

    x = ((np.stack(inputs) - temp_mean) / temp_std).astype(np.float32)
    y = np.stack(targets).astype(np.float64)
    y_scaled = ((y - temp_mean) / temp_std).astype(np.float32)
    pers = np.stack(persistence).astype(np.float64)
    day = np.stack(daily).astype(np.float64)
    origin_s = np.array([stamp.isoformat(sep=" ") for stamp in origins])

    packs: dict[str, dict[str, np.ndarray]] = {}
    for name, rows in buckets.items():
        idx = np.array(rows, dtype=int)
        if len(idx) == 0:
            raise RuntimeError("el corte " + name + " quedó vacío")
        packs[name] = {
            "x": x[idx],
            "y": y[idx],
            "y_scaled": y_scaled[idx],
            "persistence": pers[idx],
            "daily": day[idx],
            "origin": origin_s[idx],
        }

    info = {
        "train_end_exclusive": pd.Timestamp(train_end).isoformat(sep=" "),
        "val_end_exclusive": pd.Timestamp(val_end).isoformat(sep=" "),
        "temp_mean": temp_mean,
        "temp_std": temp_std,
        "n": {name: int(len(rows)) for name, rows in buckets.items()},
        "origin_min": {name: packs[name]["origin"][0] for name in packs},
        "origin_max": {name: packs[name]["origin"][-1] for name in packs},
        "input_order": ["temperature_2m_ahora", "temperature_2m_hace_1h"],
    }
    return packs, info


def _scores(y_true: np.ndarray, y_pred: np.ndarray) -> dict:
    err = y_pred - y_true
    out = {}
    for i, horizon in enumerate(HORIZONS):
        out[f"h{horizon}"] = {
            "rmse_c": float(np.sqrt(np.mean(err[:, i] ** 2))),
            "mae_c": float(np.mean(np.abs(err[:, i]))),
            "bias_c": float(np.mean(err[:, i])),
        }
    return out


def train_mlp(packs: dict) -> tuple[tf.keras.Model, dict]:
    tf.keras.utils.set_random_seed(SEED)
    model = tf.keras.Sequential(
        [
            tf.keras.layers.Input(shape=(packs["train"]["x"].shape[1],)),
            tf.keras.layers.Dense(32, activation="relu"),
            tf.keras.layers.Dense(8, activation="relu"),
            tf.keras.layers.Dense(3, activation="relu"),
            tf.keras.layers.Dense(3, activation="linear"),
        ]
    )
    model.compile(optimizer=tf.keras.optimizers.Adam(learning_rate=LEARNING_RATE), loss="mse")
    history = model.fit(
        packs["train"]["x"],
        packs["train"]["y_scaled"],
        validation_data=(packs["val"]["x"], packs["val"]["y_scaled"]),
        epochs=MAX_EPOCHS,
        batch_size=BATCH,
        shuffle=False,
        verbose=2,
        callbacks=[
            tf.keras.callbacks.EarlyStopping(
                monitor="val_loss",
                patience=PATIENCE,
                restore_best_weights=True,
            )
        ],
    )
    val_loss = history.history["val_loss"]
    best = int(np.argmin(val_loss))
    info = {
        "epochs_ran": len(val_loss),
        "best_epoch": best + 1,
        "n_params": int(model.count_params()),
        "final_train_loss": float(history.history["loss"][best]),
        "best_val_loss": float(val_loss[best]),
    }
    return model, info


def predict_c(model: tf.keras.Model, x: np.ndarray, temp_mean: float, temp_std: float) -> np.ndarray:
    scaled = model.predict(x, batch_size=BATCH, verbose=0)
    return scaled * temp_std + temp_mean


def layer_weights(model: tf.keras.Model) -> list[tuple[np.ndarray, np.ndarray]]:
    layers = []
    for layer in model.layers:
        if not isinstance(layer, tf.keras.layers.Dense):
            continue
        kernel, bias = layer.get_weights()
        layers.append((kernel.astype(np.float32), bias.astype(np.float32)))
    if [k.shape[1] for k, _ in layers] != [32, 8, 3, 3]:
        raise RuntimeError("la pila de capas no es 32-8-3-3")
    if layers[0][0].shape[0] != 2:
        raise RuntimeError("la entrada no son las dos temperaturas")
    return layers


def forward_f32(
    x: np.ndarray,
    layers: list[tuple[np.ndarray, np.ndarray]],
    temp_mean: float,
    temp_std: float,
) -> np.ndarray:
    """Mismo orden que forecast_weights.h: acumulador float32 y ReLU en las tres primeras."""
    mean = np.float32(temp_mean)
    std = np.float32(temp_std)
    hidden = x.astype(np.float32)
    out = np.empty((len(x), 3), dtype=np.float64)
    kernels = [(k, b) for k, b in layers]
    for row_i, row in enumerate(hidden):
        vec = row
        for depth, (kernel, bias) in enumerate(kernels):
            acc = bias.copy()
            for src in range(kernel.shape[0]):
                acc = acc + np.float32(vec[src]) * kernel[src]
            if depth < 3:
                acc = np.maximum(acc, np.float32(0))
            vec = acc
        out[row_i] = (vec.astype(np.float64) * float(std)) + float(mean)
    return out


def _c_floats(values: np.ndarray) -> str:
    flat = values.astype(np.float32).reshape(-1)
    parts = [format(float(v), ".8e") + "f" for v in flat]
    lines = []
    for offset in range(0, len(parts), 4):
        lines.append("    " + ", ".join(parts[offset : offset + 4]) + ",")
    return "\n".join(lines)


def write_header(
    path: Path,
    layers: list[tuple[np.ndarray, np.ndarray]],
    temp_mean: float,
    temp_std: float,
    meta: dict,
) -> None:
    names = ("W1", "B1", "W2", "B2", "W3", "B3", "W4", "B4")
    blocks = []
    arrays = []
    for kernel, bias in layers:
        arrays.append(kernel)
        arrays.append(bias)
    decls = []
    shapes = [(2, 32), (32,), (32, 8), (8,), (8, 3), (3,), (3, 3), (3,)]
    for name, values, shape in zip(names, arrays, shapes):
        if tuple(values.shape) != shape:
            raise RuntimeError("forma inesperada en " + name)
        n = int(np.prod(shape))
        decls.append(f"constexpr float kForecast{name}[{n}] = {{\n{_c_floats(values)}\n}};")
        blocks.append(name)
    if blocks != ["W1", "B1", "W2", "B2", "W3", "B3", "W4", "B4"]:
        raise RuntimeError("faltan bloques de pesos")
    body = "\n".join(decls)
    text = f"""#pragma once
/* Pesos de la MLP de Búzios reentrenada solo con temperature_2m horaria de Santiago
   (Open-Meteo archive, {meta["time_start"]} a {meta["time_end"]}, America/Santiago).
   Archivo santiago_horario.json. No es la cápsula ni la serie de Búzios.
   Pila: 32 ReLU, 8 ReLU, 3 ReLU, 3 lineal (+1 h, +3 h, +6 h).
   Entradas, en este orden: t_ext_ahora y t_ext_hace_una_hora.
   forecast_c devuelve el horizonte +1 h en °C, que es el que ya usa el cruce.
   forecast_horizons_c escribe +1 h, +3 h y +6 h.
   El cruce con la cápsula sigue siendo t_hat = t_capsula + (t_ext_hat - t_ext_ahora).
   Sirve solo como pronóstico de acción temprana. No escribe el GPIO solo.
   Generado por practica/ml/entrenar_santiago_mlp.py. */
namespace env {{

constexpr float kForecastTempMean = {float(np.float32(temp_mean)):.8e}f;
constexpr float kForecastTempStd = {float(np.float32(temp_std)):.8e}f;

/* kernel Keras (entrada, neurona), fila a fila, luego el sesgo. */
{body}

inline float forecast_relu(float v) {{ return v > 0.0f ? v : 0.0f; }}

inline void forecast_layer(const float *w, const float *b, const float *x, int n_in, int n_out, float *y, bool relu) {{
    for (int n = 0; n < n_out; ++n) {{
        float s = b[n];
        for (int i = 0; i < n_in; ++i) s += w[i * n_out + n] * x[i];
        y[n] = relu ? forecast_relu(s) : s;
    }}
}}

inline void forecast_horizons_c(float t_recent, float t_previous, float out_c[3]) {{
    const float x[2] = {{
        (t_recent - kForecastTempMean) / kForecastTempStd,
        (t_previous - kForecastTempMean) / kForecastTempStd,
    }};
    float h1[32];
    float h2[8];
    float h3[3];
    float y[3];
    forecast_layer(kForecastW1, kForecastB1, x, 2, 32, h1, true);
    forecast_layer(kForecastW2, kForecastB2, h1, 32, 8, h2, true);
    forecast_layer(kForecastW3, kForecastB3, h2, 8, 3, h3, true);
    forecast_layer(kForecastW4, kForecastB4, h3, 3, 3, y, false);
    for (int n = 0; n < 3; ++n) out_c[n] = y[n] * kForecastTempStd + kForecastTempMean;
}}

inline float forecast_c(float t_recent, float t_previous) {{
    float y[3];
    forecast_horizons_c(t_recent, t_previous, y);
    return y[0];
}}

}}  // namespace env
"""
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8", newline="\n")


def plot_test(origins: np.ndarray, y_true: np.ndarray, y_pred: np.ndarray, path: Path) -> str:
    when = pd.to_datetime(origins)
    start = when.min()
    stop = start + pd.Timedelta(days=14)
    fig, axes = plt.subplots(3, 1, figsize=(10, 8), sharex=True)
    for axis, horizon in zip(axes, HORIZONS):
        col = list(HORIZONS).index(horizon)
        target_time = when + pd.to_timedelta(horizon, unit="h")
        keep = (target_time >= start) & (target_time < stop)
        axis.plot(target_time[keep], y_true[keep, col], color="black", lw=1.0, label="Medida")
        axis.plot(target_time[keep], y_pred[keep, col], color="#c45c26", lw=1.0, label="MLP")
        axis.set_ylabel("°C")
        axis.set_title(f"+{horizon} h")
        axis.grid(True, alpha=0.3)
        axis.legend(loc="upper right")
    axes[-1].set_xlabel("Hora local (America/Santiago)")
    fig.suptitle(
        "Santiago, primeros 14 días del conjunto de prueba\npredicción contra temperatura medida"
    )
    fig.tight_layout()
    fig.savefig(path, dpi=120)
    plt.close(fig)
    return f"{start.isoformat(sep=' ')} → {stop.isoformat(sep=' ')}"


def main() -> None:
    if RUN_DIR.resolve() == BUZIOS_DIR.resolve():
        raise RuntimeError("la corrida nueva apunta a la carpeta de Búzios")
    if not RAW.is_file():
        raise RuntimeError("no está santiago_horario.json")
    RUN_DIR.mkdir(parents=True, exist_ok=True)
    frame, meta = load_series(RAW)
    packs, sample_info = build_samples(frame)
    model, fit_info = train_mlp(packs)
    model.save(RUN_DIR / "model.keras")

    temp_mean = sample_info["temp_mean"]
    temp_std = sample_info["temp_std"]
    y_mlp = predict_c(model, packs["test"]["x"], temp_mean, temp_std)
    layers = layer_weights(model)
    y_f32 = forward_f32(packs["test"]["x"], layers, temp_mean, temp_std)
    max_abs = float(np.max(np.abs(y_f32 - y_mlp)))
    if max_abs > 1e-4:
        raise RuntimeError(f"el avance float32 no coincide con Keras: {max_abs}")

    scores = {
        "test_mlp": _scores(packs["test"]["y"], y_mlp),
        "test_mlp_f32": _scores(packs["test"]["y"], y_f32),
        "test_persistence": _scores(packs["test"]["y"], packs["test"]["persistence"]),
        "test_daily_persistence": _scores(packs["test"]["y"], packs["test"]["daily"]),
    }
    slice_label = plot_test(
        packs["test"]["origin"], packs["test"]["y"], y_mlp, RUN_DIR / "pred_vs_real.png"
    )
    pred = pd.DataFrame(
        {
            "origin_local": packs["test"]["origin"],
            "t_plus_1h_c": packs["test"]["y"][:, 0],
            "t_plus_3h_c": packs["test"]["y"][:, 1],
            "t_plus_6h_c": packs["test"]["y"][:, 2],
            "mlp_1h_c": y_mlp[:, 0],
            "mlp_3h_c": y_mlp[:, 1],
            "mlp_6h_c": y_mlp[:, 2],
            "f32_1h_c": y_f32[:, 0],
            "f32_3h_c": y_f32[:, 1],
            "f32_6h_c": y_f32[:, 2],
            "pers_1h_c": packs["test"]["persistence"][:, 0],
            "pers_3h_c": packs["test"]["persistence"][:, 1],
            "pers_6h_c": packs["test"]["persistence"][:, 2],
            "daily_1h_c": packs["test"]["daily"][:, 0],
            "daily_3h_c": packs["test"]["daily"][:, 1],
            "daily_6h_c": packs["test"]["daily"][:, 2],
        }
    )
    pred.to_csv(RUN_DIR / "test_predictions.csv", index=False)

    header_copy = RUN_DIR / "forecast_weights.h"
    write_header(header_copy, layers, temp_mean, temp_std, meta)
    new_h1 = float(scores["test_mlp"]["h1"]["rmse_c"])
    header_replaced = new_h1 < PREVIOUS_H1_RMSE_C
    if header_replaced:
        HEADER.write_text(header_copy.read_text(encoding="utf-8"), encoding="utf-8", newline="\n")

    metrics = {
        "source": "Open-Meteo Historical Weather API (archive), archivo local santiago_horario.json",
        "lat": meta["lat"],
        "lon": meta["lon"],
        "timezone": meta["timezone"],
        "elevation_m": meta["elevation_m"],
        "features": ["temperature_2m"],
        "input_order": sample_info["input_order"],
        "input_note": (
            "El JSON no trae humedad, presión, viento ni radiación. "
            "No se inventaron. La entrada es la temperatura de ahora y la de hace una hora, "
            "que es el par que forecast_c ya recibe en el nodo terrestre."
        ),
        "units": {"temperature_2m": "°C"},
        "horizons_h": list(HORIZONS),
        "architecture": "32 ReLU / 8 ReLU / 3 ReLU / 3 lineal",
        "seed": SEED,
        "optimizer": "Adam",
        "learning_rate": LEARNING_RATE,
        "batch_size": BATCH,
        "max_epochs": MAX_EPOCHS,
        "patience": PATIENCE,
        "shuffle": False,
        "tensorflow": tf.__version__,
        "sha256_json": _sha256(RAW),
        "plot_slice_local": slice_label,
        "max_abs_f32_vs_keras_c": max_abs,
        "split_rule": "corte temporal 2/3 y 5/6 del tramo, misma proporción que Búzios; sin barajar",
        **{k: meta[k] for k in (
            "raw_rows",
            "null_rows_dropped",
            "duplicate_rows_dropped",
            "gaps_longer_than_1h",
            "time_start",
            "time_end",
        )},
        **{k: sample_info[k] for k in (
            "train_end_exclusive",
            "val_end_exclusive",
            "temp_mean",
            "temp_std",
            "n",
            "origin_min",
            "origin_max",
        )},
        **fit_info,
        "previous_run": "2026-11-22-santiago",
        "previous_test_h1_rmse_c": PREVIOUS_H1_RMSE_C,
        "header_replaced": header_replaced,
        "n_train": sample_info["n"]["train"],
        "n_val": sample_info["n"]["val"],
        "n_test": sample_info["n"]["test"],
        **scores,
        "spec_note": (
            "Aire libre de Santiago, no la cápsula del banco y no la corrida de Búzios. "
            "forecast_c del nodo terrestre devuelve solo el horizonte +1 h."
        ),
    }
    (RUN_DIR / "metrics.json").write_text(
        json.dumps(metrics, indent=2, ensure_ascii=False) + "\n", encoding="utf-8"
    )
    print(json.dumps({
        "n": metrics["n"],
        "epochs_ran": metrics["epochs_ran"],
        "best_epoch": metrics["best_epoch"],
        "n_params": metrics["n_params"],
        "test_mlp": metrics["test_mlp"],
        "test_mlp_f32": metrics["test_mlp_f32"],
        "test_persistence": metrics["test_persistence"],
        "test_daily_persistence": metrics["test_daily_persistence"],
        "previous_test_h1_rmse_c": PREVIOUS_H1_RMSE_C,
        "header_replaced": header_replaced,
        "max_abs_f32_vs_keras_c": max_abs,
        "time_start": metrics["time_start"],
        "time_end": metrics["time_end"],
        "header": str(HEADER),
    }, indent=2))


if __name__ == "__main__":
    main()
