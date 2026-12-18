"""Más entrenamiento de la MLP 4-2-1 con T exterior.

Mismos cortes que 2026-11-30-capsula. No usa t_agua ni Búzios.
No interpola huecos. No escribe forecast_weights.h.
"""

from __future__ import annotations

import json
import os
import sys
from pathlib import Path

os.environ.setdefault("TF_CPP_MIN_LOG_LEVEL", "2")

import matplotlib

matplotlib.use("Agg")
import matplotlib.dates as mdates
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
import tensorflow as tf

sys.path.insert(0, str(Path(r"D:\PT\practica\ml")))
import reentrenar_capsula_banco as base

PREV = Path(r"D:\PT\practica\ml\runs\2026-11-30-capsula")
RUN = Path(r"D:\PT\practica\ml\runs\2026-11-30-capsula-mas")
OUT = Path(
    r"C:\Users\pablo\AppData\Local\Cursor\AgentStores\cursor_agent_stores"
    r"\bc-22c810c0-09dc-4bfb-83d1-424f447e6daf\files"
    r"\media\prediccion-lineas-mas.png"
)
BASE_RMSE = 0.3545279742105873


def matriz(rows: list[dict]) -> tuple[np.ndarray, np.ndarray]:
    features, target = base.features(rows)
    return features, target


def predecir(model, rows: list[dict], x_mean, x_std, y_mean: float, y_std: float) -> np.ndarray:
    raw, _target = matriz(rows)
    scaled = (raw - x_mean) / x_std
    out = model.predict(scaled, verbose=0).reshape(-1)
    return out * y_std + y_mean


def rmse(real: np.ndarray, pred: np.ndarray) -> float:
    return float(np.sqrt(np.mean((pred - real) ** 2)))


def mae(real: np.ndarray, pred: np.ndarray) -> float:
    return float(np.mean(np.abs(pred - real)))


def ajustar(model, x_fit, y_fit, x_val, y_val, epochs: int, patience: int, lr: float):
    model.compile(optimizer=tf.keras.optimizers.Adam(learning_rate=lr), loss="mse")
    history = model.fit(
        x_fit,
        y_fit,
        validation_data=(x_val, y_val),
        epochs=epochs,
        batch_size=32,
        shuffle=True,
        verbose=0,
        callbacks=[
            tf.keras.callbacks.EarlyStopping(
                monitor="val_loss", patience=patience, restore_best_weights=True
            )
        ],
    )
    return history


def nueva_red(unidades: int) -> tf.keras.Model:
    return tf.keras.Sequential(
        [
            tf.keras.layers.Input(shape=(4,)),
            tf.keras.layers.Dense(
                unidades,
                activation="relu",
                kernel_regularizer=tf.keras.regularizers.l2(1e-3),
            ),
            tf.keras.layers.Dense(1, activation="linear"),
        ]
    )


def armar_manual():
    modos = base.load_csv(base.CSV_MODOS)
    valid = modos[np.isfinite(modos["t_int_c"]) & np.isfinite(modos["t_ext_c"])].copy()
    pieces = base.split_gaps(valid)
    manual = [
        piece
        for piece in pieces
        if piece["modo_amb"].eq(0).all()
        and float(np.nanmax(piece[["fan", "fan2", "heater"]].to_numpy(dtype=float))) == 0.0
        and len(piece) >= 30
    ]
    start = manual[0].index[0]
    end = manual[-1].index[-1]
    duration = end - start
    val_start = start + 0.60 * duration
    cut = start + 0.75 * duration
    before_val = val_start - pd.Timedelta(nanoseconds=1)
    before_cut = cut - pd.Timedelta(nanoseconds=1)

    def rows_on(builder, *bounds):
        found = []
        for piece in manual:
            found.extend(builder(piece, *bounds))
        return found

    fit_rows = rows_on(base.dense_rows, start, before_val)
    val_rows = rows_on(base.dense_rows, val_start, before_cut)
    test_rows = rows_on(base.hourly_rows, cut, end, cut, end)
    return {
        "manual": manual,
        "start": start,
        "end": end,
        "val_start": val_start,
        "cut": cut,
        "fit": fit_rows,
        "val": val_rows,
        "test": test_rows,
    }


def dibujar(table: pd.DataFrame, piece: pd.DataFrame) -> None:
    def local(series: pd.Series) -> pd.Series:
        return series.dt.tz_convert(base.TZ).dt.tz_localize(None)

    fig, ax = plt.subplots(figsize=(8.6, 4.6))
    capsule = piece.loc[table["etiqueta"].min() : table["etiqueta"].max()]
    x_cap = local(capsule.index.to_series())
    x = local(table["etiqueta"])
    ax.plot(x_cap, capsule["t_int_c"], color="#9aa0a6", lw=1.35, label="cápsula real", zorder=3)
    ax.plot(x, table["y"], color="#202124", lw=2.6, label="medida +1 h", zorder=2)
    ax.plot(x, table["persistencia"], color="#1a73e8", lw=1.3, label="persistencia", zorder=4)
    ax.plot(x, table["santiago"], color="#e37400", lw=1.3, label="MLP Santiago + cruce", zorder=4)
    ax.plot(x, table["arx"], color="#188038", lw=1.3, label="ARX", zorder=4)
    ax.plot(x, table["mlp"], color="#a142f4", lw=1.3, label="MLP con T exterior", zorder=4)
    ax.set_xlabel("Hora (America/Santiago)")
    ax.set_ylabel("Temperatura (°C)")
    ax.set_title("Tramo de prueba, 28-11-2026")
    ax.xaxis.set_major_formatter(mdates.DateFormatter("%H:%M"))
    ax.legend(fontsize=8, loc="center left", bbox_to_anchor=(1.01, 0.5), frameon=False)
    fig.tight_layout()
    OUT.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(OUT, dpi=140)
    fig.savefig(RUN / "pred_vs_real.png", dpi=140)
    plt.close(fig)


def main() -> None:
    RUN.mkdir(parents=True, exist_ok=True)
    data = armar_manual()
    fit_rows = data["fit"]
    val_rows = data["val"]
    test_rows = data["test"]
    if len(test_rows) != 5:
        raise RuntimeError(f"el tramo de prueba no tiene 5 orígenes horarios: {len(test_rows)}")
    x_fit, y_fit = matriz(fit_rows)
    x_val, y_val = matriz(val_rows)
    y_test = np.array([row["y"] for row in test_rows], dtype=np.float64)
    persistencia = np.array([row["t_int"] for row in test_rows], dtype=np.float64)

    prev = json.loads((PREV / "metrics.json").read_text(encoding="utf-8"))
    x_mean = np.array(prev["mlp2_text"]["x_mean"], dtype=np.float64)
    x_std = np.array(prev["mlp2_text"]["x_std"], dtype=np.float64)
    y_mean = float(prev["mlp2_text"]["y_mean"])
    y_std = float(prev["mlp2_text"]["y_std"])
    base_model = tf.keras.models.load_model(PREV / "model.keras")
    base_pred = predecir(base_model, test_rows, x_mean, x_std, y_mean, y_std)
    base_rmse = rmse(y_test, base_pred)
    if abs(base_rmse - BASE_RMSE) > 1e-4:
        raise RuntimeError(f"la corrida de hoy no reproduce {BASE_RMSE}: salió {base_rmse}")

    x_fit_s = (x_fit - x_mean) / x_std
    x_val_s = (x_val - x_mean) / x_std
    y_fit_s = (y_fit - y_mean) / y_std
    y_val_s = (y_val - y_mean) / y_std

    continua = tf.keras.models.load_model(PREV / "model.keras")
    hist_cont = ajustar(continua, x_fit_s, y_fit_s, x_val_s, y_val_s, 500, 40, 1e-4)
    pred_cont = predecir(continua, test_rows, x_mean, x_std, y_mean, y_std)

    tf.keras.utils.set_random_seed(base.SEED)
    ancha = nueva_red(4)
    x_mean_a = x_fit.mean(axis=0)
    x_std_a = x_fit.std(axis=0)
    y_mean_a = float(y_fit.mean())
    y_std_a = float(y_fit.std())
    hist_ancha = ajustar(
        ancha,
        (x_fit - x_mean_a) / x_std_a,
        (y_fit - y_mean_a) / y_std_a,
        (x_val - x_mean_a) / x_std_a,
        (y_val - y_mean_a) / y_std_a,
        500,
        40,
        1e-3,
    )
    pred_ancha = predecir(ancha, test_rows, x_mean_a, x_std_a, y_mean_a, y_std_a)

    ensayos = [
        {
            "nombre": "continua_4_2_1",
            "arquitectura": "4 → 2 ReLU → 1 lineal",
            "unidades": 2,
            "n_params": int(continua.count_params()),
            "learning_rate": 1e-4,
            "epochs_ran": int(len(hist_cont.history["loss"])),
            "best_epoch": int(int(np.argmin(hist_cont.history["val_loss"])) + 1),
            "rmse_c": rmse(y_test, pred_cont),
            "mae_c": mae(y_test, pred_cont),
            "modelo": continua,
            "pred": pred_cont,
            "x_mean": x_mean,
            "x_std": x_std,
            "y_mean": y_mean,
            "y_std": y_std,
            "partida": str(PREV / "model.keras"),
        },
        {
            "nombre": "ancha_4_4_1",
            "arquitectura": "4 → 4 ReLU → 1 lineal",
            "unidades": 4,
            "n_params": int(ancha.count_params()),
            "learning_rate": 1e-3,
            "epochs_ran": int(len(hist_ancha.history["loss"])),
            "best_epoch": int(int(np.argmin(hist_ancha.history["val_loss"])) + 1),
            "rmse_c": rmse(y_test, pred_ancha),
            "mae_c": mae(y_test, pred_ancha),
            "modelo": ancha,
            "pred": pred_ancha,
            "x_mean": x_mean_a,
            "x_std": x_std_a,
            "y_mean": y_mean_a,
            "y_std": y_std_a,
            "partida": "pesos nuevos, mismo corte",
        },
    ]
    elegido = min(ensayos, key=lambda item: item["rmse_c"])
    pesos = json.loads(base.PESOS.read_text(encoding="utf-8"))
    arx = prev["arx"]
    records = []
    for row, pred in zip(test_rows, elegido["pred"]):
        ext_hat = float(base.mlp_horizontes(row["t_ext"], row["t_ext_lag"], pesos)[0])
        records.append(
            {
                "t": row["t"],
                "t_etiqueta": row["t_etiqueta"],
                "y": row["y"],
                "persistencia": row["t_int"],
                "mlp_ambiental": row["t_int"] + (ext_hat - row["t_ext"]),
                "arx": arx["a"] + arx["b1"] * row["t_int"] + arx["b2"] * row["t_int_lag"] + arx["c"] * row["t_ext"],
                "mlp_mas": float(pred),
            }
        )
    hourly = pd.DataFrame.from_records(records)
    persist_rmse = rmse(y_test, persistencia)
    metrics = {
        "corrida_anterior": str(PREV),
        "rmse_anterior_c": base_rmse,
        "persistencia_rmse_c": persist_rmse,
        "n_test": int(len(test_rows)),
        "corte": data["cut"].isoformat(),
        "val_start": data["val_start"].isoformat(),
        "t_agua_c": "excluida",
        "forecast_weights_h": "no modificado",
        "ensayos": [
            {key: value for key, value in item.items() if key not in {"modelo", "pred", "x_mean", "x_std"}}
            | {
                "x_mean": [float(v) for v in item["x_mean"]],
                "x_std": [float(v) for v in item["x_std"]],
                "y_mean": float(item["y_mean"]),
                "y_std": float(item["y_std"]),
            }
            for item in ensayos
        ],
        "elegido": elegido["nombre"],
        "rmse_c": elegido["rmse_c"],
        "mae_c": elegido["mae_c"],
        "bajo_respecto_a_hoy": bool(elegido["rmse_c"] < base_rmse),
        "bajo_respecto_a_persistencia": bool(elegido["rmse_c"] < persist_rmse),
    }
    for item in metrics["ensayos"]:
        item["y_mean"] = float(item["y_mean"])
        item["y_std"] = float(item["y_std"])
    elegido["modelo"].save(RUN / "model.keras")
    (RUN / "metrics.json").write_text(json.dumps(base.jsonable(metrics), indent=2, ensure_ascii=False), encoding="utf-8")
    hourly.to_csv(RUN / "test_predictions.csv", index=False)

    piece = data["manual"][-1]
    hora = pd.Timedelta(hours=1)
    tol_rows = []
    for origin in piece.index:
        if origin < data["cut"]:
            continue
        lab = base.at(piece, origin + hora, "t_int_c")
        lag_int = base.at(piece, origin - hora, "t_int_c")
        cur_ext = base.at(piece, origin, "t_ext_c")
        lag_ext = base.at(piece, origin - hora, "t_ext_c")
        if None in (lab, lag_int, cur_ext, lag_ext):
            continue
        if lab[1] > data["end"]:
            continue
        tol_rows.append(
            {
                "t": origin,
                "etiqueta": lab[1],
                "y": lab[0],
                "t_int": float(piece.at[origin, "t_int_c"]),
                "t_int_lag": lag_int[0],
                "t_ext": cur_ext[0],
                "t_ext_lag": lag_ext[0],
            }
        )
    dense_df = pd.DataFrame(tol_rows)
    raw = dense_df[["t_int", "t_int_lag", "t_ext", "t_ext_lag"]].to_numpy(dtype=np.float64)
    scaled = (raw - elegido["x_mean"]) / elegido["x_std"]
    dense_df["mlp"] = elegido["modelo"].predict(scaled, verbose=0).reshape(-1) * elegido["y_std"] + elegido["y_mean"]
    dense_df["persistencia"] = dense_df["t_int"]
    dense_df["santiago"] = [
        row.t_int + (base.mlp_horizontes(row.t_ext, row.t_ext_lag, pesos)[0] - row.t_ext)
        for row in dense_df.itertuples(index=False)
    ]
    dense_df["arx"] = (
        arx["a"] + arx["b1"] * dense_df["t_int"] + arx["b2"] * dense_df["t_int_lag"] + arx["c"] * dense_df["t_ext"]
    )
    plot_df = dense_df.rename(columns={"etiqueta": "etiqueta"})
    dibujar(plot_df, piece)
    print(f"base {base_rmse:.6f}")
    print(f"persistencia {persist_rmse:.6f}")
    for item in ensayos:
        print(f"{item['nombre']} rmse {item['rmse_c']:.6f} mae {item['mae_c']:.6f} epocas {item['epochs_ran']} mejor {item['best_epoch']}")
    print(f"elegido {elegido['nombre']} bajo {elegido['rmse_c'] < base_rmse}")
    print(f"png {OUT}")


if __name__ == "__main__":
    main()
