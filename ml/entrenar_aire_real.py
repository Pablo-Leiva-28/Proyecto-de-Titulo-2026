"""Entrena la MLP del aire del recinto con un CSV del SHT30.

Salidas iguales a la corrida de Búzios: temperatura a +1 h, +3 h y +6 h.
No lee ni copia runs/2026-10-09-buzios, no parte de esos pesos y no escribe firmware.
Si el CSV no está, dice las columnas y sale. No inventa filas.
"""

from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent
BUZIOS_RUN = ROOT / "runs" / "2026-10-09-buzios"
DEFAULT_CSV = ROOT / "data" / "sht30_aire.csv"
RUN_DIR = ROOT / "runs" / "aire-real"

COLUMNS = ("t_ms", "T_C")
HOUR_MS = 3_600_000
WINDOW_H = 12
HORIZONS = (1, 3, 6)
SEED = 42
BATCH = 64
MAX_EPOCHS = 80
PATIENCE = 10
LEARNING_RATE = 1e-3
EPOCH_MS = 1_000_000_000_000


def _columnas() -> str:
    return (
        "Columnas que espera el CSV del SHT30:\n"
        "  t_ms   tiempo de cada lectura, en milisegundos (reloj del nodo o epoch)\n"
        "  T_C    temperatura del SHT30, en grados Celsius\n"
        "Una fila es una lectura. No se rellenan huecos ni se inventan filas.\n"
        f"Ejemplo: python entrenar_aire_real.py {DEFAULT_CSV}"
    )


def _falta(path: Path, detalle: str) -> None:
    print(detalle)
    print(f"CSV: {path}")
    print(_columnas())
    print("La corrida de Búzios no se modifica.")
    raise SystemExit(1)


def _sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def _cargar(path: Path):
    import pandas as pd  # después de comprobar el archivo: sin CSV no hace falta el resto

    frame = pd.read_csv(path)
    faltan = [name for name in COLUMNS if name not in frame.columns]
    if faltan:
        _falta(path, "El CSV no trae las columnas " + ", ".join(faltan) + ".")
    work = frame.loc[:, list(COLUMNS)].copy()
    work["t_ms"] = pd.to_numeric(work["t_ms"], errors="coerce")
    work["T_C"] = pd.to_numeric(work["T_C"], errors="coerce")
    vacias = int(work.isna().any(axis=1).sum())
    work = work.dropna()
    work = work.sort_values("t_ms")
    duplicadas = int(work["t_ms"].duplicated().sum())
    work = work.drop_duplicates("t_ms", keep="first")
    if work.empty:
        _falta(path, "El CSV no dejó ninguna fila con t_ms y T_C numéricos.")
    reloj = "epoch_ms" if float(work["t_ms"].median()) >= EPOCH_MS else "reloj_nodo_ms"
    return work, {"filas_vacias_o_invalidas": vacias, "filas_t_ms_duplicadas": duplicadas, "reloj": reloj}


def _por_hora(work):
    import numpy as np
    import pandas as pd

    horas = work.copy()
    horas["hora_ms"] = (horas["t_ms"] // HOUR_MS) * HOUR_MS
    grouped = horas.groupby("hora_ms", as_index=False).agg(T_C=("T_C", "mean"), n=("T_C", "size"))
    grouped = grouped.sort_values("hora_ms")
    presentes = set(int(v) for v in grouped["hora_ms"])
    inicio = int(grouped["hora_ms"].iloc[0])
    fin = int(grouped["hora_ms"].iloc[-1])
    esperadas = list(range(inicio, fin + HOUR_MS, HOUR_MS))
    huecos = [hora for hora in esperadas if hora not in presentes]
    tabla = {int(row.hora_ms): float(row.T_C) for row in grouped.itertuples(index=False)}
    return tabla, {
        "horas_con_lectura": len(tabla),
        "huecos_de_1h": len(huecos),
        "hora_inicio_ms": inicio,
        "hora_fin_ms": fin,
        "lecturas_en_horas": grouped["n"].tolist(),
    }, np, pd


def _muestras(tabla: dict[int, float], reloj: str):
    import numpy as np

    origenes = []
    ventanas = []
    ciclos = []
    objetivos = []
    persistencia = []
    for hora in sorted(tabla):
        pasadas = [hora - (WINDOW_H - 1 - k) * HOUR_MS for k in range(WINDOW_H)]
        futuras = [hora + h * HOUR_MS for h in HORIZONS]
        if any(stamp not in tabla for stamp in [*pasadas, *futuras]):
            continue
        origenes.append(hora)
        ventanas.append([tabla[stamp] for stamp in pasadas])
        objetivos.append([tabla[stamp] for stamp in futuras])
        persistencia.append([tabla[hora], tabla[hora], tabla[hora]])
        if reloj == "epoch_ms":
            stamp = dt.datetime.fromtimestamp(hora / 1000.0, dt.timezone.utc)
            hour_ang = 2.0 * np.pi * stamp.hour / 24.0
            doy_ang = 2.0 * np.pi * stamp.timetuple().tm_yday / 365.25
            ciclos.append([np.sin(hour_ang), np.cos(hour_ang), np.sin(doy_ang), np.cos(doy_ang)])
        else:
            ciclos.append([])

    if not origenes:
        print(
            "No hay ninguna ventana completa de 12 h con las horas +1, +3 y +6 presentes. "
            "Los huecos no se rellenan."
        )
        raise SystemExit(2)

    t0 = origenes[0]
    t1 = origenes[-1]
    if t1 <= t0:
        print("La serie cabe en un solo instante. No se inventan horas para partir train, validación y prueba.")
        raise SystemExit(2)
    train_end = t0 + int(0.70 * (t1 - t0))
    val_end = t0 + int(0.85 * (t1 - t0))
    grupos = {"train": [], "val": [], "test": []}
    for i, hora in enumerate(origenes):
        plus6 = hora + HORIZONS[-1] * HOUR_MS
        if hora < train_end and plus6 < train_end:
            grupos["train"].append(i)
        elif train_end <= hora and plus6 < val_end:
            grupos["val"].append(i)
        elif hora >= val_end:
            grupos["test"].append(i)
    if any(len(idxs) < 1 for idxs in grupos.values()):
        print(
            f"Hay {len(origenes)} ventanas, pero algún tramo temporal quedó vacío. "
            "No se rellenan huecos ni se mezclan las fechas."
        )
        raise SystemExit(2)

    def _pack(idxs: list[int]) -> dict:
        return {
            "x_temp": np.asarray([ventanas[i] for i in idxs], dtype=np.float64),
            "ciclo": np.asarray([ciclos[i] for i in idxs], dtype=np.float64) if reloj == "epoch_ms" else None,
            "y": np.asarray([objetivos[i] for i in idxs], dtype=np.float64),
            "persistencia": np.asarray([persistencia[i] for i in idxs], dtype=np.float64),
            "origen_ms": np.asarray([origenes[i] for i in idxs], dtype=np.int64),
        }

    packs = {nombre: _pack(idxs) for nombre, idxs in grupos.items()}
    temp = packs["train"]["x_temp"].reshape(-1)
    mean = float(temp.mean())
    std = float(temp.std())
    if std == 0.0:
        print("La temperatura de entrenamiento no varía. No se normaliza ni se inventa ruido.")
        raise SystemExit(2)
    for pack in packs.values():
        x_temp = ((pack["x_temp"] - mean) / std).astype(np.float32)
        if pack["ciclo"] is not None and pack["ciclo"].size:
            pack["x"] = np.concatenate([x_temp, pack["ciclo"].astype(np.float32)], axis=1)
        else:
            pack["x"] = x_temp
        pack["y_scaled"] = ((pack["y"] - mean) / std).astype(np.float32)
    return packs, {"temp_mean": mean, "temp_std": std, "n": {k: int(len(v["y"])) for k, v in packs.items()}}


def _puntajes(y_real, y_pred) -> dict:
    import numpy as np

    error = y_pred - y_real
    out = {}
    for i, horizonte in enumerate(HORIZONS):
        out[f"h{horizonte}"] = {
            "rmse_c": float(np.sqrt(np.mean(error[:, i] ** 2))),
            "mae_c": float(np.mean(np.abs(error[:, i]))),
        }
    return out


def _entrenar(packs: dict):
    import numpy as np
    import tensorflow as tf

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
    lote = min(BATCH, len(packs["train"]["x"]))
    history = model.fit(
        packs["train"]["x"],
        packs["train"]["y_scaled"],
        validation_data=(packs["val"]["x"], packs["val"]["y_scaled"]),
        epochs=MAX_EPOCHS,
        batch_size=lote,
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
        "batch_size": lote,
        "tensorflow": tf.__version__,
    }
    return model, info


def _grafico(origen_ms, y_real, y_pred, path: Path) -> None:
    import matplotlib

    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    import pandas as pd

    when = pd.to_datetime(origen_ms, unit="ms", utc=True)
    fig, axes = plt.subplots(3, 1, figsize=(10, 8), sharex=True)
    for axis, horizonte in zip(axes, HORIZONS):
        col = HORIZONS.index(horizonte)
        axis.plot(when, y_real[:, col], color="black", lw=1.0, label="Medida")
        axis.plot(when, y_pred[:, col], color="#1d6a5a", lw=1.0, label="MLP")
        axis.set_ylabel("°C")
        axis.set_title(f"+{horizonte} h")
        axis.grid(True, alpha=0.3)
        axis.legend(loc="upper right")
    axes[-1].set_xlabel("Tiempo del CSV")
    fig.suptitle("Aire del recinto, prueba\npredicción contra temperatura del SHT30")
    fig.tight_layout()
    fig.savefig(path, dpi=120)
    plt.close(fig)


def main() -> None:
    if RUN_DIR.resolve() == BUZIOS_RUN.resolve() or BUZIOS_RUN in RUN_DIR.parents:
        print("Esta corrida no puede escribir en runs/2026-10-09-buzios.")
        raise SystemExit(1)
    parser = argparse.ArgumentParser(description="Entrena +1 h, +3 h y +6 h con el CSV del SHT30.")
    parser.add_argument("csv", nargs="?", default=str(DEFAULT_CSV), help="CSV con columnas t_ms y T_C")
    args = parser.parse_args()
    path = Path(args.csv)
    if not path.is_file():
        _falta(path, "No está el CSV del SHT30.")

    work, limpieza = _cargar(path)
    tabla, horas_meta, _, pd = _por_hora(work)
    packs, escala = _muestras(tabla, limpieza["reloj"])
    model, ajuste = _entrenar(packs)
    RUN_DIR.mkdir(parents=True, exist_ok=True)
    model.save(RUN_DIR / "model.keras")

    medio = escala["temp_mean"]
    desvio = escala["temp_std"]
    pred = model.predict(packs["test"]["x"], batch_size=ajuste["batch_size"], verbose=0)
    y_mlp = pred * desvio + medio
    puntajes = {
        "test_mlp": _puntajes(packs["test"]["y"], y_mlp),
        "test_persistencia": _puntajes(packs["test"]["y"], packs["test"]["persistencia"]),
    }
    _grafico(packs["test"]["origen_ms"], packs["test"]["y"], y_mlp, RUN_DIR / "pred_vs_real.png")
    pd.DataFrame(
        {
            "origen_ms": packs["test"]["origen_ms"],
            "t_plus_1h_c": packs["test"]["y"][:, 0],
            "t_plus_3h_c": packs["test"]["y"][:, 1],
            "t_plus_6h_c": packs["test"]["y"][:, 2],
            "mlp_1h_c": y_mlp[:, 0],
            "mlp_3h_c": y_mlp[:, 1],
            "mlp_6h_c": y_mlp[:, 2],
        }
    ).to_csv(RUN_DIR / "test_predictions.csv", index=False)

    metrics = {
        "fuente": "CSV del SHT30 en el recinto. No es Búzios y no se cargó en el firmware.",
        "csv": str(path),
        "sha256_csv": _sha256(path),
        "columnas": list(COLUMNS),
        "salida": ["+1 h", "+3 h", "+6 h"],
        "ventana_h": WINDOW_H,
        "arquitectura": "32 ReLU / 8 ReLU / 3 ReLU / 3 lineal",
        "pesos_iniciales": "azar, semilla 42. No se leen los pesos de Búzios.",
        "run_dir": str(RUN_DIR),
        "seed": SEED,
        "learning_rate": LEARNING_RATE,
        "shuffle": False,
        "temp_mean": medio,
        "temp_std": desvio,
        **limpieza,
        **horas_meta,
        **escala,
        **ajuste,
        **puntajes,
    }
    metrics.pop("lecturas_en_horas", None)
    (RUN_DIR / "metrics.json").write_text(
        json.dumps(metrics, indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8",
    )
    print(json.dumps({"run": str(RUN_DIR), "n": escala["n"], "test_mlp": puntajes["test_mlp"]}, indent=2))


if __name__ == "__main__":
    main()
