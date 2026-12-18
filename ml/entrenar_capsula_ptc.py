"""MLP de la cápsula con el PTC como quinta entrada.

Usa solo los tramos AUTO del banco real: 26 °C y seguir exterior.
No lee Búzios, no abre wifi_secrets y no escribe el firmware.
t_agua_c no entra. El corte de las 22:27 no se interpola.

El PTC de cada origen es 1 si la media de heater en [t, t+1 h) es
al menos 0,5, y 0 si no. Esa ventana no cruza un hueco. El corte de
prueba es el último 25 % de cada pieza, declarado aquí, antes de
mirar el error. La validación es el tramo [60 %, 75 %) de cada pieza.
"""

from __future__ import annotations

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

import reentrenar_capsula_banco as base

RUN = Path(r"D:\PT\practica\ml\runs\2026-11-30-ptc")
SEED = base.SEED
PTC_ON = 0.5


def ptc_en_hora(frame: pd.DataFrame, origin: pd.Timestamp) -> float | None:
    window = frame.loc[(frame.index >= origin) & (frame.index < origin + base.HORIZON), "heater"]
    values = window.to_numpy(dtype=np.float64)
    values = values[np.isfinite(values)]
    if len(values) == 0:
        return None
    return 1.0 if float(values.mean()) >= PTC_ON else 0.0


def rows_of(frame: pd.DataFrame, hourly: bool) -> list[dict]:
    if frame.empty:
        return []
    if hourly:
        first = (frame.index[0] + base.HORIZON).ceil("h")
        last = (frame.index[-1] - base.HORIZON).floor("h")
        if first > last:
            return []
        origins = pd.date_range(first, last, freq="h", tz=base.TZ)
    else:
        origins = frame.index
    rows: list[dict] = []
    for origin in origins:
        label = base.at(frame, origin + base.HORIZON, "t_int_c")
        lag_int = base.at(frame, origin - base.HORIZON, "t_int_c")
        current_ext = base.at(frame, origin, "t_ext_c")
        lag_ext = base.at(frame, origin - base.HORIZON, "t_ext_c")
        current_int = base.at(frame, origin, "t_int_c")
        ptc = ptc_en_hora(frame, origin)
        if None in (label, lag_int, current_ext, lag_ext, current_int, ptc):
            continue
        if lag_int[1] < frame.index[0] or label[1] > frame.index[-1]:
            continue
        rows.append(
            {
                "t": origin.isoformat(),
                "t_etiqueta": label[1].isoformat(),
                "t_int": current_int[0],
                "t_int_lag": lag_int[0],
                "t_ext": current_ext[0],
                "t_ext_lag": lag_ext[0],
                "ptc": float(ptc),
                "y": label[0],
            }
        )
    return rows


def matrix(rows: list[dict]) -> tuple[np.ndarray, np.ndarray]:
    raw = np.array(
        [[row["t_int"], row["t_int_lag"], row["t_ext"], row["t_ext_lag"], row["ptc"]] for row in rows],
        dtype=np.float64,
    )
    target = np.array([row["y"] for row in rows], dtype=np.float64)
    return raw, target


def main() -> None:
    modos = base.load_csv(base.CSV_MODOS)
    valid = modos[np.isfinite(modos["t_int_c"]) & np.isfinite(modos["t_ext_c"])]
    auto26 = valid[
        (valid.index >= pd.Timestamp("2026-11-29 00:51:00", tz=base.TZ))
        & (valid.index <= pd.Timestamp("2026-11-29 15:15:19", tz=base.TZ))
        & (valid["modo_amb"] == 1)
        & (valid["fan2"] == 0)
    ]
    follow = valid[(valid.index >= pd.Timestamp("2026-11-29 15:17:19", tz=base.TZ)) & (valid["fan2"] == 1)]
    pieces = [("auto26", piece) for piece in base.split_gaps(auto26)] + [
        ("seguir_exterior", piece) for piece in base.split_gaps(follow)
    ]
    fit_rows: list[dict] = []
    val_rows: list[dict] = []
    test_rows: list[dict] = []
    piece_info = []
    for name, piece in pieces:
        span = piece.index[-1] - piece.index[0]
        val_start = piece.index[0] + 0.60 * span
        cut = piece.index[0] + 0.75 * span
        dense = rows_of(piece, hourly=False)
        hourly = rows_of(piece, hourly=True)
        fit = [row for row in dense if pd.Timestamp(row["t_etiqueta"]) < val_start]
        val = [
            row
            for row in dense
            if val_start <= pd.Timestamp(row["t_etiqueta"]) < cut
        ]
        test = [row for row in hourly if pd.Timestamp(row["t_etiqueta"]) >= cut]
        for row in fit + val + test:
            row["tramo"] = name
        fit_rows.extend(fit)
        val_rows.extend(val)
        test_rows.extend(test)
        piece_info.append(
            {
                "tramo": name,
                **base.piece_span(piece),
                "val_start": val_start.isoformat(),
                "corte_75": cut.isoformat(),
                "n_fit_denso": len(fit),
                "n_val_denso": len(val),
                "n_test_horario": len(test),
                "heater_unos": int((piece["heater"] == 1).sum()),
                "heater_ceros": int((piece["heater"] == 0).sum()),
            }
        )

    if len(fit_rows) < 30 or len(val_rows) < 10 or len(test_rows) < 3:
        raise RuntimeError(
            f"corte sin filas suficientes: fit={len(fit_rows)} val={len(val_rows)} test={len(test_rows)}"
        )
    x_fit, y_fit = matrix(fit_rows)
    x_val, y_val = matrix(val_rows)
    x_mean = x_fit.mean(axis=0)
    x_std = x_fit.std(axis=0)
    y_mean = float(y_fit.mean())
    y_std = float(y_fit.std())
    if np.any(x_std < 1e-6) or y_std == 0.0:
        raise RuntimeError(f"desviación nula: x_std={x_std.tolist()} y_std={y_std}")
    ptc_fit = x_fit[:, 4]
    if len(np.unique(ptc_fit)) < 2:
        raise RuntimeError("el ajuste no tiene PTC en 0 y en 1")

    def fit_net(target: np.ndarray, target_val: np.ndarray):
        t_mean = float(target.mean())
        t_std = float(target.std())
        if t_std == 0.0:
            raise RuntimeError("desviación nula en el objetivo")
        tf.keras.utils.set_random_seed(SEED)
        net = tf.keras.Sequential(
            [
                tf.keras.layers.Input(shape=(5,)),
                tf.keras.layers.Dense(
                    2, activation="relu", kernel_regularizer=tf.keras.regularizers.l2(1e-3)
                ),
                tf.keras.layers.Dense(1, activation="linear"),
            ]
        )
        net.compile(optimizer=tf.keras.optimizers.Adam(learning_rate=1e-3), loss="mse")
        history = net.fit(
            (x_fit - x_mean) / x_std,
            (target - t_mean) / t_std,
            validation_data=((x_val - x_mean) / x_std, (target_val - t_mean) / t_std),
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
        return net, history, t_mean, t_std

    y_mean = float(y_fit.mean())
    y_std = float(y_fit.std())
    direct, direct_hist, _, _ = fit_net(y_fit, y_val)
    direct_val = direct.predict(((x_val - x_mean) / x_std).astype(np.float32), verbose=0).reshape(-1)
    direct_val = direct_val * y_std + y_mean
    direct_val_rmse = float(np.sqrt(np.mean((direct_val - y_val) ** 2)))

    z_fit = y_fit - x_fit[:, 0]
    z_val = y_val - x_val[:, 0]
    residual, history, z_mean, z_std = fit_net(z_fit, z_val)
    residual_val = residual.predict(((x_val - x_mean) / x_std).astype(np.float32), verbose=0).reshape(-1)
    residual_val = x_val[:, 0] + residual_val * z_std + z_mean
    residual_val_rmse = float(np.sqrt(np.mean((residual_val - y_val) ** 2)))

    # La elección usa solo la validación. El test se calcula después, una vez.
    use_residual = residual_val_rmse < direct_val_rmse
    model = residual if use_residual else direct
    y_head_mean = z_mean if use_residual else y_mean
    y_head_std = z_std if use_residual else y_std
    chosen_hist = history if use_residual else direct_hist

    def predict(raw: np.ndarray) -> np.ndarray:
        scaled = ((raw - x_mean) / x_std).astype(np.float32)
        out = model.predict(scaled, verbose=0).reshape(-1) * y_head_std + y_head_mean
        if use_residual:
            return raw[:, 0] + out
        return out

    x_test, y_test = matrix(test_rows)
    pred = predict(x_test)
    persist = x_test[:, 0]
    score = base.errores(y_test, pred)
    score_p = base.errores(y_test, persist)
    by_tract = {}
    for name in ("auto26", "seguir_exterior"):
        mask = np.array([row["tramo"] == name for row in test_rows])
        if int(mask.sum()) == 0:
            by_tract[name] = {"n": 0}
            continue
        by_tract[name] = {
            "mlp": base.errores(y_test[mask], pred[mask]),
            "persistencia": base.errores(y_test[mask], persist[mask]),
        }

    RUN.mkdir(parents=True, exist_ok=True)
    table = pd.DataFrame(test_rows)
    table["pred"] = pred
    table["persistencia"] = persist
    table.to_csv(RUN / "test_predictions.csv", index=False)

    fig, ax = plt.subplots(figsize=(8.6, 4.6), dpi=140)
    times = pd.to_datetime(table["t_etiqueta"]).dt.tz_convert(base.TZ).dt.tz_localize(None)
    ax.plot(times, table["y"], color="#202124", lw=2.2, label="cápsula real")
    ax.plot(times, table["persistencia"], color="#1a73e8", lw=1.6, label="persistencia")
    ax.plot(times, table["pred"], color="#a142f4", lw=1.8, label="MLP con PTC")
    ax.set_ylabel("°C")
    ax.set_xlabel("hora America/Santiago")
    ax.set_title("Prueba AUTO, cápsula a +1 h")
    ax.legend(loc="center left", bbox_to_anchor=(1.02, 0.5))
    fig.autofmt_xdate()
    fig.tight_layout()
    fig.savefig(RUN / "pred_vs_real.png")
    plt.close(fig)

    model.save(RUN / "model.keras")
    metrics = {
        "fuente": "registro_pt_modos_c0cf.csv",
        "sha256": base.sha256(base.CSV_MODOS),
        "no_usado": ["serie_ejemplo_263e.csv", "Búzios", "t_agua_c", "tramo manual", "registro_pt_809f.csv"],
        "zona": base.TZ,
        "horizonte": "1 h",
        "arquitectura": "5 → 2 ReLU → 1 lineal",
        "entradas": ["t_int(t)", "t_int(t-1h)", "t_ext(t)", "t_ext(t-1h)", "ptc"],
        "ptc": "1 si la media de heater en [t, t+1h) es >= 0.5; 0 si no. Misma pieza, sin interpolar.",
        "t_hat_set": "en el firmware la quinta entrada va en 1",
        "n_params": int(model.count_params()),
        "n_fit_denso": len(fit_rows),
        "n_val_denso": len(val_rows),
        "n_test_horario": len(test_rows),
        "salida": "t_int + delta" if use_residual else "temperatura",
        "elegido_por": "menor RMSE de validacion, antes del test",
        "val_rmse_directa_c": direct_val_rmse,
        "val_rmse_residual_c": residual_val_rmse,
        "epochs_ran": int(len(chosen_hist.history["loss"])),
        "best_epoch": int(np.argmin(chosen_hist.history["val_loss"]) + 1),
        "learning_rate": 0.001,
        "batch_size": 32,
        "l2": 0.001,
        "patience": 15,
        "seed": SEED,
        "x_mean": [float(v) for v in x_mean],
        "x_std": [float(v) for v in x_std],
        "y_mean": y_head_mean,
        "y_std": y_head_std,
        "rmse_c": score["rmse_c"],
        "mae_c": score["mae_c"],
        "sesgo_c": score["sesgo_c"],
        "persistencia_rmse_c": score_p["rmse_c"],
        "persistencia_mae_c": score_p["mae_c"],
        "por_tramo": by_tract,
        "piezas": piece_info,
        "ptc_fit_unos": int((ptc_fit == 1).sum()),
        "ptc_fit_ceros": int((ptc_fit == 0).sum()),
        "ptc_test_unos": int(sum(row["ptc"] == 1 for row in test_rows)),
        "ptc_test_ceros": int(sum(row["ptc"] == 0 for row in test_rows)),
        "corte_de_luz_interpolado": False,
        "forecast_weights_h": "lo escribe el paso de firmware, no este script",
    }
    (RUN / "metrics.json").write_text(json.dumps(metrics, indent=2, ensure_ascii=False), encoding="utf-8")
    print(json.dumps({k: metrics[k] for k in ("salida", "rmse_c", "mae_c", "persistencia_rmse_c", "n_test_horario", "por_tramo", "best_epoch", "val_rmse_directa_c", "val_rmse_residual_c")}, ensure_ascii=False, indent=2))


if __name__ == "__main__":
    main()
