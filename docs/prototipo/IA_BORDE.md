# IA de borde — red neuronal de baja complejidad (TECH-006)

**Para `ia-borde` (entrenamiento y exportación) y `hardware-electronica` (lazo e integración en firmware):** este archivo congela *qué* IA se implementa. No reabrir LSTM, visión ni modelos en la nube. No inventar épocas, dataset ni umbrales °C.

Fecha: **2026-08-25**. Pedido del docente: profundizar la red neuronal de baja complejidad ya prometida.  
Definición de alcance: `informe/es1/ajuste-docente-2026-08-25.md`.  
Literatura: `referencias/notas/cluster-h-ia-borde.md`.

---

## 1. Rol en el sistema

La ANN **asesora**. El lazo de histéresis + fail-safe **mandan** el GPIO.

```
sensores → diagnóstico de módulo
                ↓
        si ERROR → fail-safe (regla)
        si OK    → histéresis local  ←──────────────┐
                ↓                                    │
        ANN (pronóstico T)  →  sugerencia / alarma   │
                ↓                                    │
        límites del recinto  →  GPIO ventilador/bomba
```

La API meteorológica sigue siendo **referencia** (perfil a simular). No es entrada que encienda un MOSFET. La ANN no sustituye a la API ni al contrario.

---

## 2. Tarea de la red (una, no tres)

**Tarea P0 (obligatoria, ES3):** pronóstico de **temperatura de aire del recinto terrestre** a corto plazo, a partir de una ventana de lecturas internas (enfoque *time series* de Codeluppi et al., 2021).

**Tarea P1 (si hay datos y tiempo):** la misma idea en el nodo acuático con T del agua (DS18B20), o una salida extra de 3 clases (adecuado / desviado / crítico) **después** de tener P0 con métrica.

**No:** clasificar especies, detectar estrés, cámara, audio, federated learning, entrenar *on-device*.

---

## 3. Arquitectura congelada (baja complejidad)

| Ítem | Decisión | Fuente | Qué falta |
|---|---|---|---|
| Tipo | **MLP / ANN** feed-forward, no LSTM ni RNN como primer modelo | Codeluppi et al. (2021): ANN5(10) mejor compromiso error/complejidad (NetScore); LSTM/RNN más MAC y parámetros | — |
| Punto de partida literario | 3 capas ocultas **32 / 8 / 3**; entrada = ventana SW; 1 salida (T futura) | Mismo paper: capas ocultas fijas 32/8/3; mejor caso SW = 5, Tsamp = 10 min | **Nuestro** SW, Tsamp y nº de neuronas = `PENDIENTE_VERIFICACION` al tener dataset de banco |
| Activación | ReLU en ocultas (el paper la cita como ejemplo); lineal en la salida de T | Codeluppi 2021 | Confirmar al implementar |
| Entrenamiento | **Offline** (PC, Keras o equivalente), *backprop* | Codeluppi: Keras 2.4, lr 0,002, batch 20, 20 épocas **en su ensayo**, no copiar a ciegas | Hiperparámetros nuestros = `PENDIENTE` |
| Inferencia | ESP32, **TensorFlow Lite Micro** | David et al. (2021) | RAM/flash medidos en ES3 |
| Cuantización | int8 si entra en SRAM; si no, float32 y se documenta por qué | `PENDIENTE` | No afirmar kB |

No implementar LSTM “porque es más moderna”: el paper de borde muestra que la ANN gana en complejidad con error comparable (RMSE 0,289–0,402 °C en *su* invernadero; **no** es la cifra de este proto).

---

## 4. Datos

- Origen: SHT30 (o BME280) del nodo ambiental de banco, período de muestreo a definir.
- No usar un dataset de zoológico real que no exista.
- Etiqueta de la P0: T(t + horizonte). Horizonte (1 paso vs N minutos) = `PENDIENTE_VERIFICACION`.
- Split train/val/test **después** de tener N muestras; N mínimo para defender ES3 = `PENDIENTE` (no inventar 10 000).
- Si el banco es corto: aumentación **declarada** (ruido gaussiano acotado), no datos sintéticos vendidos como recinto real.

---

## 5. Métricas (sin esto no hay capítulo de IA)

1. RMSE y MAE del pronóstico vs T medida (°C).
2. Comparación contra *baseline* no neuronal: último valor (persistencia) y/o umbral if-else.
3. Recursos: flash del `.tflite`, SRAM de arena TFLM, latencia de una inferencia (ms).
4. Ensayo de fallos: sensor TIMEOUT → **no** inferir; GPIO según fail-safe.
5. Ensayo de red: Wi-Fi down → inferencia y lazo **siguen**.

Pass/fail numérico: `PENDIENTE` hasta caracterizar el banco (no copiar el RMSE de Codeluppi como meta).

---

## 6. Qué debe entregar firmware

1. Módulo de histéresis **primero** (ventilador ON/OFF con histéresis). Prueba AMB de actuación.
2. Logger de T (CSV o SPIFFS) para armar el dataset.
3. Script de entrenamiento fuera del MCU en `prototipo/ml/` (agente `ia-borde`).
4. Inferencia TFLM en el ESP32 **después** de (1) y (2).
5. `TECH-XXX` + prueba. Si TFLM no entra en el DevKit del lote, documentar fallback: MLP en C con pesos fijos (misma topología), no pasar a la nube.

Pinout: no toca la IA. Usar el de AMB-V1 / V2.1.

---

## 7. Oral (una frase)

“Usamos un perceptrón multicapa en el ESP32 para pronosticar la temperatura del recinto, como Codeluppi et al. (2021) en un *gateway* de borde; la red no mueve el actuador si el diagnóstico o los límites locales lo prohíben.”
