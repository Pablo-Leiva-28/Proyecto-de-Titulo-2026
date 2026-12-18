# Simulación de firmware — PT HIPI02 (nodo acuático + nodo ambiental)

Objetivo: escribir y probar el firmware **antes de que lleguen las placas**.
Base: `/workspace/pt/x/firmware/` (mapas de GPIO copiados tal cual; lo marcado
`PENDIENTE_VERIFICACION` sigue así).

```
pt_sim_firmware/
├── run_all.sh                  compila ambos nodos + pruebas native
├── acuatico/
│   ├── platformio.ini          envs: esp32 (placa) y native (pruebas en el PC)
│   ├── src/main.cpp, pins.h    capa ESP32 (Arduino): drivers + HAL real
│   ├── lib/logic/src/          LÓGICA PURA (compila en ESP32 y en el PC)
│   │   ├── aqua_logic.*        histéresis de nivel, máx. 2 bombas, fail-safe, parser A02, CRC DS18B20
│   │   └── aqua_hal.h          interfaz de hardware (Hal::write)
│   ├── test/test_logic/        pruebas Unity (native)
│   ├── chips/a02yyuw.*         chip Wokwi personalizado del A02YYUW (UART)
│   ├── diagram.json, wokwi.toml, scenario_llenado.yaml
└── terrestre/                  (misma estructura)
    ├── lib/logic/src/env_logic.*, env_hal.h   ventilador, PTC + enclavamiento, CRC Sensirion
    ├── chips/sht30.*, chips/scd41.*           chips Wokwi personalizados (I²C)
    └── diagram.json, wokwi.toml, scenario_ptc.yaml
```

La regla: **toda decisión** (qué GPIO prender) vive en `lib/logic`, que no incluye
`Arduino.h`. `src/main.cpp` solo lee sensores, llama a `Controller::step()` y
escribe las salidas a través de `Hal`. Por eso lo mismo se prueba en el PC.

## 1. Requisitos

- Python 3 + PlatformIO: `pip install platformio` (o la extensión PlatformIO de VS Code).
- Para `native` en Windows: un compilador `g++` (MSYS2/MinGW) en el PATH.
- Wokwi: extensión **Wokwi for VS Code** (licencia gratuita personal) o `wokwi-cli`.

## 2. Compilar para el ESP32

```bash
cd acuatico   && pio run      # o: cd terrestre && pio run
```
Genera `.pio/build/esp32/firmware.bin` / `.elf` (es el mismo binario que se
grabará en la placa: `pio run -t upload`).

## 3. Pruebas de lógica en el PC (sin placa, sin token)

```bash
cd acuatico  && pio test -e native
cd terrestre && pio test -e native
# o todo junto:
./run_all.sh
```

Qué cubren:

| Nodo | Prueba |
|---|---|
| Acuático | arranque seguro (todo OFF hasta la 1.ª lectura válida), sin consigna de fábrica, histéresis de nivel, comandos rechazados, máx. 2 bombas, fail-safe por falla de temperatura/nivel, turbidez → DEGRADADO, parser A02YYUW (checksum, timeout 2000 ms), CRC/decodificación DS18B20 |
| Ambiental | arranque seguro, sin consigna de fábrica, histéresis del ventilador, bandas que se cruzan rechazadas, **PTC solo con ventilador** (adelanto, post-ventilación, orden de escritura, `apply()` reimpone el enclavamiento), falla SHT30 → todo OFF, falla SCD41 → solo DEGRADADO, CRC/decodificación SHT30 y SCD41 |

Para agregar una prueba: nueva función `void test_x()` en `test/test_logic/test_main.cpp` + `RUN_TEST(test_x);`.

## 4. Simulación Wokwi (firmware real + sensores virtuales)

Partes del diagrama:

| Real | En Wokwi |
|---|---|
| A02YYUW (UART2 GPIO16/17) | chip propio `chip-a02yyuw` (sliders: distancia, periodo, "mudo", checksum malo) |
| DS18B20 (GPIO4) | `wokwi-ds18b20` + pull-up 4,7 kΩ |
| TS-300B (GPIO36 vía divisor 10k/20k) | potenciómetro en VP (representa la salida del divisor) |
| Bombas GPIO25/26/27, válvula GPIO14 | LEDs rotulados |
| SHT30 (0x44) | chip propio `chip-sht30` (Wokwi no trae SHT3x; incluye slider para forzar error de CRC) |
| SCD41 (0x62) | chip propio `chip-scd41` |
| Ventilador P0 GPIO25, extracción GPIO26, PTC GPIO27 | LEDs rotulados |

Los `.wasm` de los chips ya están compilados en `chips/`. Si cambias un `.chip.c`:
`wokwi-cli chip compile chips/sht30.chip.c -o chips/sht30.chip.wasm`.

**VS Code (recomendado):**
1. Abrir la carpeta `acuatico` (o `terrestre`) en VS Code.
2. `pio run`.
3. F1 → *Wokwi: Start Simulator*. La extensión lee `wokwi.toml` y `diagram.json`.
4. En el monitor serie escribir comandos, p. ej.:
   - Acuático: `ROLE FILL 1`, `SET LEVEL 300 100`, `PUMP 2 1`, `VALVE 1`
   - Ambiental: `SET FAN 30 28`, `SET HEAT 10 12`, `HEAT OFF`
   (son valores de prueba; no hay consignas de fábrica).
5. Mover los sliders de los chips (clic en el chip) y ver los LEDs.

**wokwi-cli (terminal / CI):** necesita `WOKWI_CLI_TOKEN` (se crea en
https://wokwi.com/dashboard/ci).
```bash
export WOKWI_CLI_TOKEN=...
cd terrestre && pio run && wokwi-cli --timeout 60000 --scenario scenario_ptc.yaml .
cd acuatico  && pio run && wokwi-cli --timeout 60000 --scenario scenario_llenado.yaml .
wokwi-cli --interactive .     # monitor serie interactivo
```

## 5. Valores PLACEHOLDER y pendientes (no inventados: hay que fijarlos en banco)

- Ninguna consigna de nivel, ventilador ni calefacción viene de fábrica: se entregan por comando (igual que el firmware original).
- `env::kHeatFanLeadMs = 2000` (adelanto del ventilador antes del PTC) — **PLACEHOLDER**.
- `env::kHeatFanPostMs = 30000` (post-ventilación tras apagar el PTC) — **PLACEHOLDER**.
- `env::kAirStaleMs` — declarado, **PLACEHOLDER**, aún sin uso.
- Política "la demanda de calor enciende P0" — **PENDIENTE_VERIFICACION** (alternativa: el PTC solo espera a que el ventilador ya esté encendido por enfriamiento).
- El enclavamiento usa el **comando** al ventilador; la placa no tiene tacómetro, así que no confirma que el ventilador realmente gire.
- Extracción P1 (GPIO26) queda en LOW como en el original.
- Timeout A02YYUW 2000 ms y orientación del sensor (mirando hacia abajo): **PENDIENTE_VERIFICACION** (AE-04).
- GPIO del nodo ambiental (AMB-V1): propuestos, **PENDIENTE_VERIFICACION**.
- Turbidez: cuentas ADC crudas, sin NTU (sin curva de calibración).
- La red neuronal (ANN Búzios) no está en este entorno: `model_data.h` no existe en el repo.
- Rangos de los sliders de los chips (p. ej. 0–5000 mm, 400–5000 ppm) son de la simulación, no especificaciones.

## 6. Diferencias con `/workspace/pt/x/firmware`

- El original del nodo acuático **no compila**: `sensors.cpp` usa `kPinDs`, pero `pins.h` define `kPinDs18`. Aquí se usa `kPinDs18`.
- La lógica se separó en `lib/logic` + `Hal`; el comportamiento del acuático es el mismo.
- Nodo ambiental: se agregó `SET HEAT`/`HEAT OFF`, el lazo del PTC con enclavamiento y la lectura del SCD41 (solo registro y salud, no controla nada). `CLOCK`/`METEO` y la ANN quedaron fuera.
