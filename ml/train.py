"""Modelo base MLP con histórico horario público de Búzios (Open-Meteo).

No es la temperatura del recinto ni el dataset del SHT30. TECH-006 no se modifica.
La salida son tres horizontes (+1 h, +3 h, +6 h). La red no escribe GPIO.
"""

from __future__ import annotations

import hashlib
import json
import os
import urllib.request
from datetime import date
from pathlib import Path

os.environ.setdefault("TF_CPP_MIN_LOG_LEVEL", "2")

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
import tensorflow as tf

ROOT = Path(__file__).resolve().parent
DATA_DIR = ROOT / "data"
RUN_DIR = ROOT / "runs" / "2026-10-09-buzios"
FW_DIR = ROOT.parent / "firmware" / "terrestre" / "ann"

LAT = -22.7469
LON = -41.8817
TIMEZONE = "America/Sao_Paulo"
FEATURES = [
    "temperature_2m",
    "relative_humidity_2m",
    "surface_pressure",
    "wind_speed_10m",
    "shortwave_radiation",
]
WINDOW_H = 12
HORIZONS = (1, 3, 6)
SEED = 42
BATCH = 64
MAX_EPOCHS = 80
PATIENCE = 10
LEARNING_RATE = 1e-3
DOY_PERIOD = 365.25

START = date(2023, 10, 9)
END = date(2026, 10, 8)


def _sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def _fmt(value: float, digits: int = 3) -> str:
    return f"{value:.{digits}f}".replace(".", ",")


def download_raw(path: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    url = (
        "https://archive-api.open-meteo.com/v1/archive"
        f"?latitude={LAT}&longitude={LON}"
        f"&start_date={START.isoformat()}&end_date={END.isoformat()}"
        "&hourly=" + ",".join(FEATURES) +
        "&timezone=America%2FSao_Paulo"
    )
    request = urllib.request.Request(url, headers={"User-Agent": "proyecto-titulo-mlp/1.0"})
    with urllib.request.urlopen(request, timeout=120) as response:
        payload = json.load(response)
    hourly = payload["hourly"]
    frame = pd.DataFrame({key: hourly[key] for key in ["time", *FEATURES]})
    frame.to_csv(path, index=False)


def load_clean(raw_path: Path, clean_path: Path) -> tuple[pd.DataFrame, dict]:
    raw = pd.read_csv(raw_path)
    raw_rows = int(len(raw))
    raw["time"] = pd.to_datetime(raw["time"])
    null_rows = int(raw[FEATURES].isna().any(axis=1).sum())
    clean = raw.dropna(subset=FEATURES).sort_values("time")
    duplicate_rows = int(clean["time"].duplicated().sum())
    clean = clean.drop_duplicates("time").set_index("time")
    clean.to_csv(clean_path)
    diffs = clean.index.to_series().diff().dropna()
    gap_hours = int((diffs > pd.Timedelta(hours=1)).sum())
    meta = {
        "raw_rows": raw_rows,
        "null_rows_dropped": null_rows,
        "duplicate_rows_dropped": duplicate_rows,
        "clean_rows": int(len(clean)),
        "gaps_longer_than_1h": gap_hours,
        "time_start": clean.index.min().isoformat(sep=" "),
        "time_end": clean.index.max().isoformat(sep=" "),
    }
    return clean, meta


def _features_at(frame: pd.DataFrame, stamps: list[pd.Timestamp]) -> np.ndarray:
    return frame.loc[stamps, FEATURES].to_numpy(dtype=np.float64)


def build_samples(frame: pd.DataFrame) -> tuple[dict[str, dict[str, np.ndarray]], dict]:
    start = frame.index.min()
    train_end = start + pd.DateOffset(years=2)
    val_end = train_end + pd.DateOffset(months=6)
    lookup = {stamp: i for i, stamp in enumerate(frame.index)}
    stamps = frame.index

    buckets: dict[str, list[int]] = {"train": [], "val": [], "test": []}
    origins: list[pd.Timestamp] = []
    windows: list[np.ndarray] = []
    targets: list[np.ndarray] = []
    cycles: list[np.ndarray] = []
    persistence: list[np.ndarray] = []
    daily: list[np.ndarray] = []

    for origin in stamps:
        needed = [origin - pd.Timedelta(hours=11 - k) for k in range(WINDOW_H)]
        future = [origin + pd.Timedelta(hours=h) for h in HORIZONS]
        yesterday = [origin + pd.Timedelta(hours=h - 24) for h in HORIZONS]
        if any(stamp not in lookup for stamp in [*needed, *future, *yesterday]):
            continue
        plus6 = future[-1]
        if origin < train_end and plus6 < train_end:
            split = "train"
        elif origin >= train_end and plus6 < val_end:
            split = "val"
        elif origin >= val_end:
            split = "test"
        else:
            continue
        buckets[split].append(len(origins))
        origins.append(origin)
        windows.append(_features_at(frame, needed).reshape(-1))
        targets.append(frame.loc[future, "temperature_2m"].to_numpy(dtype=np.float64))
        hour_ang = 2.0 * np.pi * origin.hour / 24.0
        doy_ang = 2.0 * np.pi * origin.dayofyear / DOY_PERIOD
        cycles.append(np.array([np.sin(hour_ang), np.cos(hour_ang), np.sin(doy_ang), np.cos(doy_ang)]))
        persistence.append(np.repeat(frame.loc[origin, "temperature_2m"], 3))
        daily.append(frame.loc[yesterday, "temperature_2m"].to_numpy(dtype=np.float64))

    train_rows = frame.loc[(frame.index >= start) & (frame.index < train_end), FEATURES]
    mean = train_rows.mean().to_numpy(dtype=np.float64)
    std = train_rows.std(ddof=0).to_numpy(dtype=np.float64)
    if np.any(std == 0):
        raise RuntimeError("Desviación nula en el entrenamiento; no se normaliza.")
    temp_mean = float(train_rows["temperature_2m"].mean())
    temp_std = float(train_rows["temperature_2m"].std(ddof=0))

    x_raw = np.stack(windows)
    x_norm = (x_raw - np.tile(mean, WINDOW_H)) / np.tile(std, WINDOW_H)
    x = np.concatenate([x_norm, np.stack(cycles)], axis=1).astype(np.float32)
    y = np.stack(targets).astype(np.float64)
    y_scaled = ((y - temp_mean) / temp_std).astype(np.float32)
    pers = np.stack(persistence).astype(np.float64)
    day = np.stack(daily).astype(np.float64)
    origin_s = np.array([stamp.isoformat(sep=" ") for stamp in origins])

    packs = {}
    for name, rows in buckets.items():
        idx = np.array(rows, dtype=int)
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
        "feature_mean": mean.tolist(),
        "feature_std": std.tolist(),
        "temp_mean": temp_mean,
        "temp_std": temp_std,
        "n": {name: int(len(rows)) for name, rows in buckets.items()},
        "origin_min": {name: packs[name]["origin"][0] for name in packs},
        "origin_max": {name: packs[name]["origin"][-1] for name in packs},
    }
    return packs, info


def _scores(y_true: np.ndarray, y_pred: np.ndarray) -> dict:
    err = y_pred - y_true
    out = {}
    for i, horizon in enumerate(HORIZONS):
        out[f"h{horizon}"] = {
            "rmse_c": float(np.sqrt(np.mean(err[:, i] ** 2))),
            "mae_c": float(np.mean(np.abs(err[:, i]))),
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
    info = {
        "epochs_ran": len(val_loss),
        "best_epoch": int(np.argmin(val_loss) + 1),
        "n_params": int(model.count_params()),
        "final_train_loss": float(history.history["loss"][int(np.argmin(val_loss))]),
        "best_val_loss": float(np.min(val_loss)),
    }
    return model, info


def predict_c(model: tf.keras.Model, x: np.ndarray, temp_mean: float, temp_std: float) -> np.ndarray:
    scaled = model.predict(x, batch_size=BATCH, verbose=0)
    return scaled * temp_std + temp_mean


def export_int8(model: tf.keras.Model, x_train: np.ndarray, path: Path) -> dict:
    def representative():
        take = np.linspace(0, len(x_train) - 1, num=min(500, len(x_train)), dtype=int)
        for row in x_train[take]:
            yield [row.astype(np.float32).reshape(1, -1)]

    converter = tf.lite.TFLiteConverter.from_keras_model(model)
    converter.optimizations = [tf.lite.Optimize.DEFAULT]
    converter.representative_dataset = representative
    converter.target_spec.supported_ops = [tf.lite.OpsSet.TFLITE_BUILTINS_INT8]
    converter.inference_input_type = tf.int8
    converter.inference_output_type = tf.int8
    blob = converter.convert()
    path.write_bytes(blob)
    interpreter = tf.lite.Interpreter(model_path=str(path))
    interpreter.allocate_tensors()
    details_in = interpreter.get_input_details()[0]
    details_out = interpreter.get_output_details()[0]
    ops = []
    if hasattr(interpreter, "_get_ops_details"):
        ops = [item.get("op_name", "") for item in interpreter._get_ops_details()]
    return {
        "bytes": path.stat().st_size,
        "input_dtype": details_in["dtype"].__name__,
        "output_dtype": details_out["dtype"].__name__,
        "input_scale": float(details_in["quantization"][0]),
        "input_zero": int(details_in["quantization"][1]),
        "output_scale": float(details_out["quantization"][0]),
        "output_zero": int(details_out["quantization"][1]),
        "input_shape": [int(v) for v in details_in["shape"]],
        "output_shape": [int(v) for v in details_out["shape"]],
        "ops": ops,
    }


def predict_int8(path: Path, x: np.ndarray, temp_mean: float, temp_std: float, quant: dict) -> np.ndarray:
    interpreter = tf.lite.Interpreter(model_path=str(path))
    interpreter.allocate_tensors()
    index_in = interpreter.get_input_details()[0]["index"]
    index_out = interpreter.get_output_details()[0]["index"]
    scale = quant["input_scale"]
    zero = quant["input_zero"]
    out_scale = quant["output_scale"]
    out_zero = quant["output_zero"]
    preds = np.empty((len(x), 3), dtype=np.float64)
    for i, row in enumerate(x):
        quantized = np.clip(np.round(row / scale + zero), -128, 127).astype(np.int8)
        interpreter.set_tensor(index_in, quantized.reshape(1, -1))
        interpreter.invoke()
        raw = interpreter.get_tensor(index_out).astype(np.float64).reshape(-1)
        preds[i] = (raw - out_zero) * out_scale * temp_std + temp_mean
    return preds


def _c_array(blob: bytes) -> str:
    lines = []
    for offset in range(0, len(blob), 12):
        chunk = ", ".join(f"0x{byte:02x}" for byte in blob[offset : offset + 12])
        lines.append(f"    {chunk},")
    return "\n".join(lines)


def write_header(
    path: Path,
    blob: bytes,
    info: dict,
    quant: dict,
    check_in: np.ndarray,
    check_q_in: np.ndarray,
    check_q_out: np.ndarray,
) -> None:
    means = ", ".join(f"{v:.9e}f" for v in info["feature_mean"])
    stds = ", ".join(f"{v:.9e}f" for v in info["feature_std"])
    check_in_txt = ", ".join(f"{v:.8e}f" for v in check_in)
    check_qin_txt = ", ".join(str(int(v)) for v in check_q_in)
    check_q_txt = ", ".join(str(int(v)) for v in check_q_out)
    text = f"""#pragma once
/* Generado por prototipo/ml/train.py. Modelo base Búzios, no recinto.
   Incluir solo desde ann_forecast.cpp. */
#include <stdint.h>

#define ANN_WINDOW_HOURS {WINDOW_H}
#define ANN_N_FEATURES {len(FEATURES)}
#define ANN_N_INPUTS {WINDOW_H * len(FEATURES) + 4}
#define ANN_N_OUTPUTS 3
#define ANN_DOY_PERIOD 365.25f

alignas(16) const unsigned char g_ann_model[] = {{
{_c_array(blob)}
}};
const unsigned int g_ann_model_len = sizeof(g_ann_model);

const float k_ann_feature_mean[ANN_N_FEATURES] = {{ {means} }};
const float k_ann_feature_std[ANN_N_FEATURES] = {{ {stds} }};
const float k_ann_temp_mean = {info["temp_mean"]:.9e}f;
const float k_ann_temp_std = {info["temp_std"]:.9e}f;
const float k_ann_in_scale = {quant["input_scale"]:.9e}f;
const int32_t k_ann_in_zero = {quant["input_zero"]};
const float k_ann_out_scale = {quant["output_scale"]:.9e}f;
const int32_t k_ann_out_zero = {quant["output_zero"]};

/* Primera muestra de prueba, para ann_selftest. Salida int8 del intérprete. */
const float k_ann_check_input[ANN_N_INPUTS] = {{ {check_in_txt} }};
const int8_t k_ann_check_input_q[ANN_N_INPUTS] = {{ {check_qin_txt} }};
const int8_t k_ann_check_output[ANN_N_OUTPUTS] = {{ {check_q_txt} }};
"""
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
    axes[-1].set_xlabel("Hora local (America/Sao_Paulo)")
    fig.suptitle(
        "Búzios, primeros 14 días del conjunto de prueba\npredicción contra temperatura medida"
    )
    fig.tight_layout()
    fig.savefig(path, dpi=120)
    plt.close(fig)
    return f"{start.isoformat(sep=' ')} → {stop.isoformat(sep=' ')}"


def write_paragraph(path: Path, metrics: dict) -> None:
    mlp = metrics["test_mlp"]
    pers = metrics["test_persistence"]
    daily = metrics["test_daily_persistence"]
    q = metrics["test_mlp_int8"]
    text = (
        "Se entrenó fuera del microcontrolador un perceptrón multicapa con capas ocultas de 32, 8 y 3 neuronas "
        f"(ReLU) y una salida lineal de tres horizontes, sobre el histórico horario público de Búzios "
        f"({metrics['time_start']} a {metrics['time_end']}, Open-Meteo, {LAT}°, {LON}°, America/Sao_Paulo). "
        f"La entrada es la ventana de las últimas {WINDOW_H} h de temperatura, humedad relativa, presión superficial, "
        "viento a 10 m y radiación de onda corta, más el seno y el coseno de la hora y del día del año. "
        f"El ajuste usó únicamente las estadísticas del tramo de entrenamiento "
        f"({metrics['n_train']} muestras; validación {metrics['n_val']}; prueba {metrics['n_test']}), "
        "sin barajar la serie. En la prueba, el RMSE de la red fue "
        f"{_fmt(mlp['h1']['rmse_c'])} °C, {_fmt(mlp['h3']['rmse_c'])} °C y {_fmt(mlp['h6']['rmse_c'])} °C "
        f"a +1 h, +3 h y +6 h (MAE {_fmt(mlp['h1']['mae_c'])} °C, {_fmt(mlp['h3']['mae_c'])} °C y "
        f"{_fmt(mlp['h6']['mae_c'])} °C). La persistencia del último valor obtuvo RMSE "
        f"{_fmt(pers['h1']['rmse_c'])} °C, {_fmt(pers['h3']['rmse_c'])} °C y {_fmt(pers['h6']['rmse_c'])} °C, "
        f"y la persistencia del mismo horario del día anterior "
        f"{_fmt(daily['h1']['rmse_c'])} °C, {_fmt(daily['h3']['rmse_c'])} °C y {_fmt(daily['h6']['rmse_c'])} °C. "
        f"El archivo cuantizado a entero de 8 bits ocupa {_fmt(metrics['tflite_kib'], 2)} KiB "
        f"({metrics['tflite_bytes']} bytes) y su RMSE de prueba es "
        f"{_fmt(q['h1']['rmse_c'])} °C, {_fmt(q['h3']['rmse_c'])} °C y {_fmt(q['h6']['rmse_c'])} °C. "
        "Este resultado es un modelo base de atmósfera exterior en Búzios: no describe el aire del recinto, "
        "no sustituye la histéresis ni el fail-safe, no actúa sobre los GPIO y queda pendiente de afinarse "
        "con las lecturas del nodo terrestre."
    )
    path.write_text(text + "\n", encoding="utf-8", newline="\n")


def main() -> None:
    DATA_DIR.mkdir(parents=True, exist_ok=True)
    RUN_DIR.mkdir(parents=True, exist_ok=True)
    raw_path = DATA_DIR / "buzios_hourly_raw.csv"
    clean_path = DATA_DIR / "buzios_hourly_clean.csv"
    if not raw_path.exists():
        download_raw(raw_path)
    frame, meta = load_clean(raw_path, clean_path)
    packs, sample_info = build_samples(frame)
    model, fit_info = train_mlp(packs)
    model.save(RUN_DIR / "model.keras")

    temp_mean = sample_info["temp_mean"]
    temp_std = sample_info["temp_std"]
    y_mlp = predict_c(model, packs["test"]["x"], temp_mean, temp_std)
    tflite_path = RUN_DIR / "model_int8.tflite"
    quant = export_int8(model, packs["train"]["x"], tflite_path)
    y_q = predict_int8(tflite_path, packs["test"]["x"], temp_mean, temp_std, quant)

    scores = {
        "test_mlp": _scores(packs["test"]["y"], y_mlp),
        "test_persistence": _scores(packs["test"]["y"], packs["test"]["persistence"]),
        "test_daily_persistence": _scores(packs["test"]["y"], packs["test"]["daily"]),
        "test_mlp_int8": _scores(packs["test"]["y"], y_q),
    }
    slice_label = plot_test(packs["test"]["origin"], packs["test"]["y"], y_mlp, RUN_DIR / "pred_vs_real.png")

    pred = pd.DataFrame(
        {
            "origin_local": packs["test"]["origin"],
            "t_plus_1h_c": packs["test"]["y"][:, 0],
            "t_plus_3h_c": packs["test"]["y"][:, 1],
            "t_plus_6h_c": packs["test"]["y"][:, 2],
            "mlp_1h_c": y_mlp[:, 0],
            "mlp_3h_c": y_mlp[:, 1],
            "mlp_6h_c": y_mlp[:, 2],
            "pers_1h_c": packs["test"]["persistence"][:, 0],
            "pers_3h_c": packs["test"]["persistence"][:, 1],
            "pers_6h_c": packs["test"]["persistence"][:, 2],
            "daily_1h_c": packs["test"]["daily"][:, 0],
            "daily_3h_c": packs["test"]["daily"][:, 1],
            "daily_6h_c": packs["test"]["daily"][:, 2],
            "int8_1h_c": y_q[:, 0],
            "int8_3h_c": y_q[:, 1],
            "int8_6h_c": y_q[:, 2],
        }
    )
    pred.to_csv(RUN_DIR / "test_predictions.csv", index=False)

    interpreter = tf.lite.Interpreter(model_path=str(tflite_path))
    interpreter.allocate_tensors()
    check_row = packs["test"]["x"][0]
    q_in = np.clip(np.round(check_row / quant["input_scale"] + quant["input_zero"]), -128, 127).astype(np.int8)
    interpreter.set_tensor(interpreter.get_input_details()[0]["index"], q_in.reshape(1, -1))
    interpreter.invoke()
    check_q = interpreter.get_tensor(interpreter.get_output_details()[0]["index"]).reshape(-1).astype(np.int8)

    header = RUN_DIR / "model_data.h"
    write_header(header, tflite_path.read_bytes(), sample_info, quant, check_row, q_in, check_q)
    FW_DIR.mkdir(parents=True, exist_ok=True)
    (FW_DIR / "model_data.h").write_bytes(header.read_bytes())

    metrics = {
        "source": "Open-Meteo Historical Weather API (archive), sin clave",
        "lat": LAT,
        "lon": LON,
        "timezone": TIMEZONE,
        "requested_start": START.isoformat(),
        "requested_end": END.isoformat(),
        "features": FEATURES,
        "units": {
            "temperature_2m": "°C",
            "relative_humidity_2m": "%",
            "surface_pressure": "hPa",
            "wind_speed_10m": "m/s",
            "shortwave_radiation": "W/m^2",
        },
        "window_hours": WINDOW_H,
        "horizons_h": list(HORIZONS),
        "architecture": "32 ReLU / 8 ReLU / 3 ReLU / 3 lineal",
        "seed": SEED,
        "optimizer": "Adam",
        "learning_rate": LEARNING_RATE,
        "batch_size": BATCH,
        "shuffle": False,
        "tensorflow": tf.__version__,
        "sha256_clean_csv": _sha256(clean_path),
        "sha256_raw_csv": _sha256(raw_path),
        "plot_slice_local": slice_label,
        "tflite_bytes": quant["bytes"],
        "tflite_kib": quant["bytes"] / 1024.0,
        "quantization": quant,
        **meta,
        **{k: sample_info[k] for k in (
            "train_end_exclusive",
            "val_end_exclusive",
            "feature_mean",
            "feature_std",
            "temp_mean",
            "temp_std",
            "n",
            "origin_min",
            "origin_max",
        )},
        **fit_info,
        "n_train": sample_info["n"]["train"],
        "n_val": sample_info["n"]["val"],
        "n_test": sample_info["n"]["test"],
        **scores,
        "spec_note": (
            "Modelo base con meteorología pública de Búzios. "
            "No reemplaza IA_BORDE.md ni TECH-006 (una salida, lecturas internas del recinto)."
        ),
    }
    (RUN_DIR / "metrics.json").write_text(json.dumps(metrics, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    write_paragraph(RUN_DIR / "parrafo-informe.md", metrics)
    print(json.dumps({
        "n": metrics["n"],
        "epochs_ran": metrics["epochs_ran"],
        "best_epoch": metrics["best_epoch"],
        "n_params": metrics["n_params"],
        "test_mlp": metrics["test_mlp"],
        "test_persistence": metrics["test_persistence"],
        "test_daily_persistence": metrics["test_daily_persistence"],
        "test_mlp_int8": metrics["test_mlp_int8"],
        "tflite_bytes": metrics["tflite_bytes"],
        "ops": quant["ops"],
        "time_start": metrics["time_start"],
        "time_end": metrics["time_end"],
        "null_rows_dropped": metrics["null_rows_dropped"],
    }, indent=2))


if __name__ == "__main__":
    main()
