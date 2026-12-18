# Pipeline ANN (PC)

Agente: `ia-borde`. Skills: `entrenamiento-mlp`, `inferencia-tflm`.  
Spec del recinto: `prototipo/docs/IA_BORDE.md` (TECH-006).  
Paper de diseño: Codeluppi et al. (2021), *Sensors*, 10.3390/s21123973.

## Modelo base Búzios (2026-10-09)

Meteorología pública, no el aire del recinto. No modifica TECH-006.

```bash
prototipo/ml/.venv/Scripts/python.exe prototipo/ml/train.py
```

Salida: `prototipo/ml/runs/2026-10-09-buzios/` (`metrics.json`, `pred_vs_real.png`, `model_int8.tflite`, `model_data.h`). El header también se copia a `prototipo/firmware/terrestre/ann/`.

## Recinto (cuando exista el CSV del SHT30)

1. Firmware terrestre loguea `t_ms, T_C` (y opcional HR).
2. Ventana y horizonte según `IA_BORDE.md`. No reutilizar el RMSE de Búzios como cifra del banco.
3. Comparar contra persistencia.
4. Exportar `.tflite` o header C.
5. Inferencia en `prototipo/firmware/terrestre/ann/`. La red no escribe GPIO.

## No hacer

- Llamar “recinto zoológico” a la serie de Open-Meteo.
- LSTM como primer modelo, ni entrenar en el ESP32.
- Usar el RMSE 0,289 °C de Codeluppi como meta de este banco.
- Mezclar temperatura de agua y de aire en el mismo modelo sin decirlo.
