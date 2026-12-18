"""Reentreno de la temperatura de la cápsula con el banco real.

No lee Búzios, no escribe forecast_weights.h y no abre wifi_secrets.
La serie de ejemplo sintética no entra. t_agua_c no es entrada.

Tramo de prueba, declarado antes de mirar errores: orígenes horarios +1 h
del manual (modo_amb 0, actuadores en 0) con t en el último 25 % del tramo
y con todas las lecturas dentro de la misma pieza. Los huecos no se
interpolan, tampoco el de las 22:27.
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

TZ = "America/Santiago"
TOL = pd.Timedelta(seconds=90)
MAX_GAP_S = 180
HORIZON = pd.Timedelta(hours=1)
SEED = 42
AR2_DOC = (0.5475, 1.78306, -0.81602)

DATA = Path(
    r"C:\Users\pablo\AppData\Local\Cursor\AgentStores\cursor_agent_stores"
    r"\bc-22c810c0-09dc-4bfb-83d1-424f447e6daf\files"
    r"\internal\reentrenamiento-capsula"
)
CSV_MODOS = DATA / "registro_pt_modos_c0cf.csv"
CSV_CORTO = DATA / "registro_pt_809f.csv"
PESOS = DATA / "mlp_santiago_pesos_a067.json"
RUN = Path(r"D:\PT\practica\ml\runs\2026-11-30-capsula")


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def load_csv(path: Path) -> pd.DataFrame:
    frame = pd.read_csv(path)
    frame["timestamp"] = pd.to_datetime(frame["timestamp"], utc=True).dt.tz_convert(TZ)
    frame = frame.sort_values("timestamp")
    if frame["timestamp"].duplicated().any():
        raise RuntimeError(f"timestamps duplicados en {path.name}")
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


def at(frame: pd.DataFrame, moment: pd.Timestamp, column: str) -> tuple[float, pd.Timestamp] | None:
    pos = nearest_pos(frame.index, moment, TOL)
    if pos is None:
        return None
    value = float(frame.iloc[pos][column])
    if not np.isfinite(value):
        return None
    return value, frame.index[pos]


def capa(weights: np.ndarray, bias: np.ndarray, values: np.ndarray, relu: bool) -> np.ndarray:
    matrix = np.asarray(weights, dtype=np.float64).reshape(len(values), len(bias))
    total = np.asarray(bias, dtype=np.float64) + values @ matrix
    if relu:
        return np.maximum(total, 0.0)
    return total


def mlp_horizontes(t_ahora: float, t_prev: float, pesos: dict) -> np.ndarray:
    mean = float(pesos["mean"])
    std = float(pesos["std"])
    values = np.array([(t_ahora - mean) / std, (t_prev - mean) / std], dtype=np.float64)
    hidden1 = capa(pesos["W1"], pesos["B1"], values, True)
    hidden2 = capa(pesos["W2"], pesos["B2"], hidden1, True)
    hidden3 = capa(pesos["W3"], pesos["B3"], hidden2, True)
    output = capa(pesos["W4"], pesos["B4"], hidden3, False)
    return output * std + mean


def errores(real: np.ndarray, pred: np.ndarray) -> dict:
    residual = pred - real
    return {
        "n": int(len(real)),
        "rmse_c": float(np.sqrt(np.mean(residual**2))),
        "mae_c": float(np.mean(np.abs(residual))),
        "sesgo_c": float(np.mean(residual)),
    }


def lstsq(design: np.ndarray, target: np.ndarray) -> tuple[np.ndarray, int]:
    coef, _, rank, _ = np.linalg.lstsq(design, target, rcond=None)
    return coef.astype(np.float64), int(rank)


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


def slice_between(frame: pd.DataFrame, start: pd.Timestamp, end: pd.Timestamp) -> pd.DataFrame:
    return frame[(frame.index >= start) & (frame.index <= end)]


def hourly_rows(
    frame: pd.DataFrame,
    t_lo: pd.Timestamp,
    t_hi: pd.Timestamp,
    label_lo: pd.Timestamp,
    label_hi: pd.Timestamp,
) -> list[dict]:
    """Orígenes horarios con t en [t_lo, t_hi] y etiqueta en [label_lo, label_hi]."""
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
        label_time = origin + HORIZON
        lag_time = origin - HORIZON
        current_int = at(frame, origin, "t_int_c")
        lag_int = at(frame, lag_time, "t_int_c")
        current_ext = at(frame, origin, "t_ext_c")
        lag_ext = at(frame, lag_time, "t_ext_c")
        label = at(frame, label_time, "t_int_c")
        if None in (current_int, lag_int, current_ext, lag_ext, label):
            continue
        if label[1] < label_lo or label[1] > label_hi:
            continue
        if lag_int[1] < frame.index[0] or label[1] > frame.index[-1]:
            continue
        hat = at(frame, origin, "t_hat_firmware_c") if "t_hat_firmware_c" in frame.columns else None
        rows.append(
            {
                "t": origin.isoformat(),
                "t_etiqueta": label[1].isoformat(),
                "t_int": current_int[0],
                "t_int_lag": lag_int[0],
                "t_ext": current_ext[0],
                "t_ext_lag": lag_ext[0],
                "y": label[0],
                "t_hat_firmware": None if hat is None else hat[0],
            }
        )
    return rows


def dense_rows(frame: pd.DataFrame, label_lo: pd.Timestamp, label_hi: pd.Timestamp) -> list[dict]:
    rows: list[dict] = []
    for origin in frame.index:
        label = at(frame, origin + HORIZON, "t_int_c")
        lag_int = at(frame, origin - HORIZON, "t_int_c")
        current_ext = at(frame, origin, "t_ext_c")
        lag_ext = at(frame, origin - HORIZON, "t_ext_c")
        if None in (label, lag_int, current_ext, lag_ext):
            continue
        if label[1] < label_lo or label[1] > label_hi:
            continue
        if origin > label_hi:
            continue
        rows.append(
            {
                "t_int": float(frame.at[origin, "t_int_c"]),
                "t_int_lag": lag_int[0],
                "t_ext": current_ext[0],
                "t_ext_lag": lag_ext[0],
                "y": label[0],
            }
        )
    return rows


def features(rows: list[dict]) -> tuple[np.ndarray, np.ndarray]:
    matrix = np.array(
        [[row["t_int"], row["t_int_lag"], row["t_ext"], row["t_ext_lag"]] for row in rows],
        dtype=np.float64,
    )
    target = np.array([row["y"] for row in rows], dtype=np.float64)
    return matrix, target


def predict_table(rows: list[dict], pesos: dict, ar2: np.ndarray, arx: np.ndarray, mlp) -> pd.DataFrame:
    records = []
    for row in rows:
        ext_hat = float(mlp_horizontes(row["t_ext"], row["t_ext_lag"], pesos)[0])
        cruce = row["t_int"] + (ext_hat - row["t_ext"])
        records.append(
            {
                "t": row["t"],
                "t_etiqueta": row["t_etiqueta"],
                "y": row["y"],
                "persistencia": row["t_int"],
                "mlp_ambiental": cruce,
                "t_hat_firmware": row["t_hat_firmware"],
                "ar2_documentado": AR2_DOC[0] + AR2_DOC[1] * row["t_int"] + AR2_DOC[2] * row["t_int_lag"],
                "ar2_reajustado": float(ar2[0] + ar2[1] * row["t_int"] + ar2[2] * row["t_int_lag"]),
                "arx": float(arx[0] + arx[1] * row["t_int"] + arx[2] * row["t_int_lag"] + arx[3] * row["t_ext"]),
                "mlp2_text": float(mlp(row)),
            }
        )
    return pd.DataFrame.from_records(records)


def score_frame(frame: pd.DataFrame) -> dict:
    scores = {}
    y = frame["y"].to_numpy(dtype=np.float64)
    for name in (
        "persistencia",
        "mlp_ambiental",
        "t_hat_firmware",
        "ar2_documentado",
        "ar2_reajustado",
        "arx",
        "mlp2_text",
    ):
        pred = frame[name].to_numpy(dtype=np.float64)
        mask = np.isfinite(pred) & np.isfinite(y)
        if int(mask.sum()) == 0:
            scores[name] = {"n": 0, "rmse_c": None, "mae_c": None, "sesgo_c": None}
            continue
        scores[name] = errores(y[mask], pred[mask])
    return scores


def train_mlp(fit_rows: list[dict], val_rows: list[dict]):
    x_fit, y_fit = features(fit_rows)
    x_val, y_val = features(val_rows)
    x_mean = x_fit.mean(axis=0)
    x_std = x_fit.std(axis=0)
    y_mean = float(y_fit.mean())
    y_std = float(y_fit.std())
    if np.any(x_std == 0.0) or y_std == 0.0:
        raise RuntimeError("desviación nula en el ajuste; no se normaliza")
    tf.keras.utils.set_random_seed(SEED)
    model = tf.keras.Sequential(
        [
            tf.keras.layers.Input(shape=(4,)),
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

    def predict(row: dict) -> float:
        raw = np.array([[row["t_int"], row["t_int_lag"], row["t_ext"], row["t_ext_lag"]]], dtype=np.float64)
        scaled = (raw - x_mean) / x_std
        out = model.predict(scaled, verbose=0)
        return float(out[0, 0] * y_std + y_mean)

    meta = {
        "arquitectura": "4 → 2 ReLU → 1 lineal",
        "entradas": ["t_int(t)", "t_int(t-1h)", "t_ext(t)", "t_ext(t-1h)"],
        "t_agua_c": "excluida",
        "n_params": int(model.count_params()),
        "n_fit_denso": int(len(fit_rows)),
        "n_val_denso": int(len(val_rows)),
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
        "nota": "32-8-3 no se ajustó: 399 parámetros no caben en las horas independientes de este banco.",
    }
    return predict, meta, model


def score_piece(frame: pd.DataFrame, pesos: dict, ar2: np.ndarray, arx: np.ndarray, mlp) -> dict:
    if len(frame) < 3:
        return {"n_origenes": 0}
    rows = hourly_rows(frame, frame.index[0], frame.index[-1], frame.index[0], frame.index[-1])
    if not rows:
        return {"n_origenes": 0, "span": piece_span(frame)}
    table = predict_table(rows, pesos, ar2, arx, mlp)
    return {"n_origenes": int(len(table)), "span": piece_span(frame), "metricas": score_frame(table)}


def main() -> None:
    RUN.mkdir(parents=True, exist_ok=True)
    pesos = json.loads(PESOS.read_text(encoding="utf-8"))
    modos = load_csv(CSV_MODOS)
    corto = load_csv(CSV_CORTO)

    valid = modos[np.isfinite(modos["t_int_c"]) & np.isfinite(modos["t_ext_c"])].copy()
    pieces = split_gaps(valid)
    named = []
    for piece in pieces:
        info = piece_span(piece)
        info["modo_amb"] = sorted({int(v) for v in piece["modo_amb"].dropna().unique()})
        info["fan_max"] = float(np.nanmax(piece["fan"].to_numpy(dtype=float)))
        info["fan2_max"] = float(np.nanmax(piece["fan2"].to_numpy(dtype=float)))
        info["heater_max"] = float(np.nanmax(piece["heater"].to_numpy(dtype=float)))
        named.append(info)

    manual_pieces = [
        piece
        for piece in pieces
        if piece["modo_amb"].eq(0).all()
        and float(np.nanmax(piece[["fan", "fan2", "heater"]].to_numpy(dtype=float))) == 0.0
        and len(piece) >= 30
    ]
    if len(manual_pieces) < 2:
        raise RuntimeError(f"el manual no quedó en piezas separadas por hueco; hay {len(manual_pieces)}")
    for piece in manual_pieces:
        if float(piece[["fan", "fan2", "heater"]].max().max()) != 0.0:
            raise RuntimeError("el tramo manual tiene un actuador distinto de cero")

    huecos_manual = [
        float((right.index[0] - left.index[-1]).total_seconds())
        for left, right in zip(manual_pieces, manual_pieces[1:])
    ]
    start = manual_pieces[0].index[0]
    end = manual_pieces[-1].index[-1]
    duration = end - start
    val_start = start + 0.60 * duration
    cut = start + 0.75 * duration
    before_val = val_start - pd.Timedelta(nanoseconds=1)
    before_cut = cut - pd.Timedelta(nanoseconds=1)

    def rows_on_pieces(builder, pieces_in, *bounds):
        found = []
        for piece in pieces_in:
            found.extend(builder(piece, *bounds))
        return found

    fit_dense = rows_on_pieces(dense_rows, manual_pieces, start, before_val)
    val_dense = rows_on_pieces(dense_rows, manual_pieces, val_start, before_cut)
    train_hourly = rows_on_pieces(
        hourly_rows, manual_pieces, start, before_cut, start, before_cut
    )
    test_hourly = rows_on_pieces(hourly_rows, manual_pieces, cut, end, cut, end)
    if len(train_hourly) < 8 or len(test_hourly) < 3:
        raise RuntimeError(f"pocos orígenes horarios: train {len(train_hourly)} test {len(test_hourly)}")
    if len(fit_dense) < 30 or len(val_dense) < 10:
        raise RuntimeError(f"pocas filas densas: fit {len(fit_dense)} val {len(val_dense)}")

    y_train = np.array([row["y"] for row in train_hourly], dtype=np.float64)
    ar2_x = np.column_stack(
        [
            np.ones(len(train_hourly)),
            [row["t_int"] for row in train_hourly],
            [row["t_int_lag"] for row in train_hourly],
        ]
    )
    arx_x = np.column_stack([ar2_x, [row["t_ext"] for row in train_hourly]])
    ar2, ar2_rank = lstsq(ar2_x, y_train)
    arx, arx_rank = lstsq(arx_x, y_train)

    mlp, mlp_meta, mlp_model = train_mlp(fit_dense, val_dense)
    test = predict_table(test_hourly, pesos, ar2, arx, mlp)
    decision_cols = ["persistencia", "mlp_ambiental", "arx", "mlp2_text"]
    if not np.isfinite(test[decision_cols].to_numpy(dtype=float)).all():
        raise RuntimeError("hay predicciones no finitas en el tramo de prueba")
    scores = score_frame(test)
    ranking = sorted(
        ((name, scores[name]["rmse_c"]) for name in decision_cols),
        key=lambda item: item[1],
    )

    checked = modos[np.isfinite(modos["t_ext_c"]) & np.isfinite(modos["t_ext_prev_c"]) & np.isfinite(modos["t_ext_hat_c"])]
    reproduced = np.array(
        [
            float(mlp_horizontes(float(row.t_ext_c), float(row.t_ext_prev_c), pesos)[0])
            for row in checked.itertuples()
        ]
    )
    logged_hat = checked["t_ext_hat_c"].to_numpy(dtype=np.float64)
    repro_abs = np.abs(reproduced - logged_hat)

    def subframe(source: pd.DataFrame, t0: str, t1: str) -> pd.DataFrame:
        return slice_between(source, pd.Timestamp(t0, tz=TZ), pd.Timestamp(t1, tz=TZ))

    follow = valid[(valid.index >= pd.Timestamp("2026-11-29 15:17:19", tz=TZ)) & (valid["fan2"] == 1)]
    follow_pieces = {
        "antes_18": subframe(follow, "2026-11-29 15:17:19", "2026-11-29 17:59:59"),
        "extractor_18_00_18_30": subframe(follow, "2026-11-29 18:00:00", "2026-11-29 18:30:00"),
        "despues_18_30_hasta_corte": subframe(follow, "2026-11-29 18:30:01", "2026-11-29 22:27:44"),
    }
    after_gap = valid[valid.index >= pd.Timestamp("2026-11-29 22:43:12", tz=TZ)]
    auto26 = valid[
        (valid.index >= pd.Timestamp("2026-11-29 00:51:00", tz=TZ))
        & (valid.index <= pd.Timestamp("2026-11-29 15:15:19", tz=TZ))
        & (valid["modo_amb"] == 1)
        & (valid["fan2"] == 0)
    ]
    auto_corto = valid[
        (valid.index >= pd.Timestamp("2026-11-28 23:27:23", tz=TZ))
        & (valid.index <= pd.Timestamp("2026-11-28 23:31:23", tz=TZ))
    ]

    transfer = {
        "auto26_modelos_del_manual": score_piece(auto26, pesos, ar2, arx, mlp),
        "auto_corto_23_27_23_31": piece_span(auto_corto) if len(auto_corto) else {"n": 0},
        "seguir_exterior": {name: score_piece(piece, pesos, ar2, arx, mlp) for name, piece in follow_pieces.items()},
        "despues_del_corte": score_piece(after_gap, pesos, ar2, arx, mlp),
    }

    auto_train = hourly_rows(
        auto26,
        auto26.index[0],
        auto26.index[0] + 0.75 * (auto26.index[-1] - auto26.index[0]),
        auto26.index[0],
        auto26.index[0] + 0.75 * (auto26.index[-1] - auto26.index[0]) - pd.Timedelta(seconds=1),
    )
    auto_cut = auto26.index[0] + 0.75 * (auto26.index[-1] - auto26.index[0])
    auto_test_rows = hourly_rows(auto26, auto_cut, auto26.index[-1], auto_cut, auto26.index[-1])
    auto_split: dict = {
        "n_train": len(auto_train),
        "n_test": len(auto_test_rows),
        "corte": auto_cut.isoformat(),
    }
    if len(auto_train) >= 8 and len(auto_test_rows) >= 3:
        y_auto = np.array([row["y"] for row in auto_train], dtype=np.float64)
        x_auto = np.column_stack(
            [
                np.ones(len(auto_train)),
                [row["t_int"] for row in auto_train],
                [row["t_int_lag"] for row in auto_train],
                [row["t_ext"] for row in auto_train],
            ]
        )
        arx_auto, rank_auto = lstsq(x_auto, y_auto)
        table_auto = predict_table(auto_test_rows, pesos, ar2, arx_auto, mlp)
        table_auto["arx_auto26"] = [
            float(arx_auto[0] + arx_auto[1] * row["t_int"] + arx_auto[2] * row["t_int_lag"] + arx_auto[3] * row["t_ext"])
            for row in auto_test_rows
        ]
        scored = score_frame(table_auto)
        y_auto_test = table_auto["y"].to_numpy(dtype=np.float64)
        pred_auto = table_auto["arx_auto26"].to_numpy(dtype=np.float64)
        scored["arx_ajustado_en_auto26"] = errores(y_auto_test, pred_auto)
        auto_split["rank"] = rank_auto
        auto_split["coef"] = [float(v) for v in arx_auto]
        auto_split["metricas"] = scored
        auto_split["nota"] = (
            "ARX ajustado solo en el primer 75 % de AUTO 26 °C. "
            "mlp2_text de esta tabla sigue siendo el del tramo manual."
        )

    fan2_sub = follow_pieces["extractor_18_00_18_30"]
    corto_pieces = []
    for piece in split_gaps(corto[np.isfinite(corto["t_int_c"]) & np.isfinite(corto["t_ext_c"])]):
        info = piece_span(piece)
        info["origenes_horarios_1h"] = len(
            hourly_rows(piece, piece.index[0], piece.index[-1], piece.index[0], piece.index[-1])
        )
        info["actuadores_max"] = float(np.nanmax(piece[["fan", "fan2", "heater"]].to_numpy(dtype=float)))
        corto_pieces.append(info)

    metrics = {
        "fuente": "registro_pt_modos_c0cf.csv y registro_pt_809f.csv",
        "no_usado": [
            "serie_ejemplo_263e.csv",
            "Búzios",
            "t_agua_c como entrada",
            "forecast_weights.h (no reemplazado)",
        ],
        "sha256": {"registro_pt_modos_c0cf.csv": sha256(CSV_MODOS), "registro_pt_809f.csv": sha256(CSV_CORTO)},
        "zona": TZ,
        "horizonte": "1 h",
        "paso_log_s": 120,
        "tolerancia_emparejado_s": 90,
        "hueco_max_mismo_tramo_s": MAX_GAP_S,
        "regla_prueba": (
            "Corte al 75 % del tramo manual (modo_amb 0, actuadores en 0), "
            "desde la primera lectura válida hasta la última antes del AUTO. "
            "Los huecos de 203 s y 255 s parten la serie: un origen solo usa "
            "lecturas de su pieza. No se interpola. La prueba queda en la "
            "última pieza, que empieza después de las 14:03. "
            "Ganador = menor RMSE entre persistencia, MLP de Santiago con cruce, "
            "ARX reajustado y MLP 4-2-1 con T exterior."
        ),
        "tramo_manual": {
            "inicio": start.isoformat(),
            "fin": end.isoformat(),
            "n_filas": int(sum(len(piece) for piece in manual_pieces)),
            "n_piezas": len(manual_pieces),
            "piezas": [piece_span(piece) for piece in manual_pieces],
            "actuadores": "fan=fan2=heater=0",
            "modo_amb": 0,
            "t_int_min_c": float(min(piece["t_int_c"].min() for piece in manual_pieces)),
            "t_int_max_c": float(max(piece["t_int_c"].max() for piece in manual_pieces)),
            "val_start": val_start.isoformat(),
            "corte_75": cut.isoformat(),
            "n_train_horario": len(train_hourly),
            "n_test_horario": len(test_hourly),
            "huecos_no_interpolados_s": huecos_manual,
        },
        "piezas_por_hueco": named,
        "registro_809f": {
            "n": int(len(corto)),
            "piezas": corto_pieces,
            "uso": "audited; no entra al ajuste porque ninguna pieza continua arma un origen +1 h",
        },
        "extractor": {
            "fan2_pasa_a_1": "2026-11-29T15:17:19-03:00",
            "subsegmento_marcado": "2026-11-29 18:00 a 18:30 America/Santiago",
            "n_filas_subsegmento": int(len(fan2_sub)),
            "fan2_en_subsegmento": sorted({float(v) for v in fan2_sub["fan2"].dropna().unique()}),
            "nota": "En el CSV fan2 ya está en 1 desde las 15:17 y no cambia entre 18:00 y 18:30. El subsegmento se marca por la nota de Pablo, no por un flanco del registro.",
        },
        "corte_de_luz": {
            "antes": "2026-11-29T22:27:44-03:00",
            "despues": "2026-11-29T22:43:12-03:00",
            "interpolado": False,
        },
        "mlp_santiago": {
            "pesos": str(PESOS),
            "corrida": r"D:\PT\practica\ml\runs\2026-11-23-santiago",
            "arquitectura": "2 → 32 ReLU → 8 ReLU → 3 ReLU → 3 lineal",
            "cruce": "t_int + (t_ext_hat_1h - t_ext)",
            "reproduccion_t_ext_hat_del_registro": {
                "n": int(len(logged_hat)),
                "mae_c": float(np.mean(repro_abs)),
                "max_abs_c": float(np.max(repro_abs)),
            },
            "reentrenado": False,
        },
        "ar2_documentado": {"a": AR2_DOC[0], "b1": AR2_DOC[1], "b2": AR2_DOC[2], "reajustado": False},
        "ar2_reajustado": {"a": float(ar2[0]), "b1": float(ar2[1]), "b2": float(ar2[2]), "rank": ar2_rank},
        "arx": {
            "forma": "T_int(t+1h) = a + b1*T_int(t) + b2*T_int(t-1h) + c*T_ext(t)",
            "a": float(arx[0]),
            "b1": float(arx[1]),
            "b2": float(arx[2]),
            "c": float(arx[3]),
            "rank": arx_rank,
            "n_train": len(train_hourly),
        },
        "mlp2_text": mlp_meta,
        "prueba_manual": scores,
        "ranking_rmse_decision": [{"modelo": name, "rmse_c": rmse} for name, rmse in ranking],
        "ganador_tramo_prueba": ranking[0][0],
        "transferencia_sin_reajustar": transfer,
        "auto26_split_propio": auto_split,
        "tensorflow": tf.__version__,
        "firmware": "forecast_weights.h no se modificó; no hay pesos nuevos para flashear",
    }

    (RUN / "metrics.json").write_text(json.dumps(jsonable(metrics), indent=2, ensure_ascii=False), encoding="utf-8")
    test.to_csv(RUN / "test_predictions.csv", index=False)
    mlp_model.save(RUN / "model.keras")

    fig, ax = plt.subplots(figsize=(8.2, 4.4))
    for i, piece in enumerate(manual_pieces):
        ax.plot(
            piece.index,
            piece["t_int_c"],
            color="#9aa0a6",
            lw=1.0,
            label="T cápsula, tramo manual" if i == 0 else None,
        )
    times = pd.to_datetime(test["t_etiqueta"])
    ax.plot(times, test["y"], "o", color="#202124", label="medida +1 h")
    ax.plot(times, test["persistencia"], "s", color="#1a73e8", label="persistencia")
    ax.plot(times, test["mlp_ambiental"], "^", color="#e37400", label="MLP Santiago + cruce")
    ax.plot(times, test["arx"], "D", color="#188038", label="ARX")
    ax.plot(times, test["mlp2_text"], "v", color="#a142f4", label="MLP 4-2-1 con T ext")
    ax.axvline(cut, color="#5f6368", ls="--", lw=0.8, label="corte 75 %")
    ax.set_ylabel("Temperatura (°C)")
    ax.set_title("Tramo de prueba: último 25 % manual, horizonte 1 h")
    ax.legend(fontsize=8, loc="best")
    fig.autofmt_xdate()
    fig.tight_layout()
    fig.savefig(RUN / "pred_vs_real.png", dpi=120)
    plt.close(fig)

    lines = [
        f"Ganador en el tramo de prueba: {ranking[0][0]}",
        f"RMSE {scores[ranking[0][0]]['rmse_c']:.6f} °C, MAE {scores[ranking[0][0]]['mae_c']:.6f} °C, n={scores[ranking[0][0]]['n']}",
        f"Corte: {cut.isoformat()}",
        f"Manual: {start.isoformat()} → {end.isoformat()}",
    ]
    for name, _rmse in ranking:
        block = scores[name]
        lines.append(f"{name}: RMSE {block['rmse_c']:.6f} MAE {block['mae_c']:.6f} n={block['n']}")
    (RUN / "resumen.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines))


if __name__ == "__main__":
    main()
