# Cálculo: ESP32-WROOM-32E en placa (V2.3)

Requisito: el profesor pide **módulos integrados en PCB**. Sustituir el DevKit por `ESP32-WROOM-32E-N4`. El SoC **no acepta 5 V** en el pin de alimentación.

Fuente: Espressif *ESP32-WROOM-32E/UE Datasheet* **v2.1**. GPIO36 = `SENSOR_VP` (Table 3). Alimentación 3,0–3,6 V. Fig. 9: C1 **22 µF** + C2 **0,1 µF** en 3V3. EN: RC **10 kΩ + 1 µF** (nota tras Fig. 9). TX 802.11b pico **379 mA** (Table 16).

## GPIO36 (turbidez)

En el DevKit, `SP` = Sensor_VP = GPIO36.  
En el WROOM, el mismo ADC es **pin 4 `SENSOR_VP`**.

La cadena V2.1 no cambia: AOUT → 10 kΩ → net `GPIO_36` → pin 4. Divisor 15 kΩ + 10 µF a GND → **3,00 V máx.** Cabe en ADC1 (VDD+0,3 V abs. típ.). El pin es **solo entrada**: no usarlo como GPIO de bomba.

`SENSOR_VN` (GPIO39) queda NC.

## Alimentación

El DevKit tenía AMS1117 interno y pin VIN/V5 a 5 V. El WROOM **solo** tiene pin **2 `3V3`**.

\[
V_{\mathrm{in,mod}} = 3{,}0\ldots 3{,}6\,\mathrm{V}
\]

Inyectar `VCC_5V` en el pin 2 destruye el módulo.

Cadena:

`VCC_5V` (LM2596 5,03 V) → **U4 AMS1117-3.3** → net `3V3` → pin 2 WROOM + DS18B20 + R11.

Dropout AMS1117 ~1,1 V. 5,03 − 3,3 = 1,73 V > 1,1 V. **No 78xx** (dropout ~2 V: 5−3,3 no alcanza).

I pico RF 379 mA + DS18B20 ~1 mA. Fuente 3,3 V ≥ **500 mA**. AMS1117 800 mA–1 A (ficha del lote = `PENDIENTE_VERIFICACION`).

\[
P_{\mathrm{U4,pico}} \approx (5{,}03-3{,}3)\times 0{,}379 \approx 0{,}66\,\mathrm{W}
\]

SOT-223 con cobre. Medir temperatura en banco.

| Ref | Valor | Dónde |
|---|---|---|
| Cin LDO | 10 µF electro + 100 nF | `VCC_5V` junto a U4 IN |
| Cout LDO | **22 µF** electro/tántalo (no cerámico solo) + 100 nF | salida U4 = `3V3` |
| Cmod | **22 µF** + **100 nF** | junto al pin 2 del WROOM (Fig. 9) |

## Arranque (si no se cablea, el chip no programa ni resetea)

Datasheet: **EN no flotar**. R = 10 kΩ a `3V3`, C = 1 µF a GND. Pulsador RESET opcional: EN a GND.

IO0: 10 kΩ a `3V3` (boot normal). Pulsador BOOT opcional: IO0 a GND.

UART0: `TXD0` pin 35 y `RXD0` pin 34 a header o USB-UART (CP2102/CH340). Sin eso no hay firmware. Pablo no usará programador USB-UART (TECH-014); medio de carga: PENDIENTE_VERIFICACION.

IO12: dejar NC (strapping: no subir al encender).

## Qué medir

1. `3V3` = 3,30 V ± 0,10 V **antes** de soldar el WROOM.
2. Pin 2 del módulo: nunca > 3,6 V.
3. `GPIO_36` en vacío (AOUT turbidez a 5 V) ≤ 3,1 V.
4. EN ~ 3,3 V; al pulsar RESET cae a 0 V y el módulo reinicia.
