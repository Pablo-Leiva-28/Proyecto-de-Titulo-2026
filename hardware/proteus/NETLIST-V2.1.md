# Netlist V2.1 — fuente de verdad de cableado

Nets: `VCC_12V`, `VCC_6V`, `VCC_5V`, `3V3`, `GND`.

## Alimentación

| Desde | Hacia | Componente |
|---|---|---|
| J1+ | F1 | |
| F1 | Drev ánodo | Schottky |
| Drev cátodo | VCC_12V | |
| J1− | GND | |
| VCC_12V | D1 cátodo | SMAJ15A |
| D1 ánodo | GND | |
| VCC_12V | C1+ | 2200 µF/25 V |
| C1− | GND | |
| VCC_12V | C2+, LM2 IN | |
| LM2 GND | GND | |
| LM2 OUT | VCC_6V | 6.0 V |
| VCC_6V | C3, C4, C5 (+) | 100 nF, 100 µF, 470 µF |
| VCC_12V | C6+, LM3 IN | |
| LM3 GND | GND | |
| LM3 OUT | VCC_5V | 5.0 V |
| VCC_5V | C7, C8 (+) | 100 nF, 100 µF |

## Actuadores (repetir patrón)

GPIO — Rg 100 Ω — gate MOSFET  
GPIO — Rpd 100 kΩ — GND  
source — GND  
drain — carga− y flyback ánodo  
carga+ y flyback cátodo — VCC del canal (`VCC_6V` o `VCC_12V`)

| GPIO | Q | Carga | VCC |
|---|---|---|---|
| 25 | Q1 | PUMP1 | 6 V |
| 26 | Q2 | PUMP2 | 6 V |
| 27 | Q3 | PUMP3 | 6 V |
| 14 | Q4 | VALVE | 12 V |

## Sensores

| Señal | Cadena |
|---|---|
| TRIG | GPIO5 → HC-SR04 TRIG (sin pull-down) |
| ECHO | HC-SR04 ECHO → R9 10 k → GPIO18 y R10 20 k → GND |
| DQ | DS18B20 DQ ↔ GPIO4; R11 4.7 k a 3V3; VDD a 3V3 |
| TURB | AOUT → R13 10 k → GPIO36; R14 15 k y C9 10 µF a GND |

## ESP32

VIN → VCC_5V  
GND → GND  
3V3 → 3V3  
pin 5V USB → NC
