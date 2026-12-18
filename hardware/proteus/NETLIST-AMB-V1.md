# Netlist AMB-V1 — fuente de verdad de cableado

Nets: `VCC_12V`, `VCC_5V`, `VCC_SENS_3V3`, `3V3_MCU`, `GND`, `SDA`, `SCL`.

GPIO 21/22/25/26/27 = **propuesta** (`PENDIENTE_VERIFICACION` del silkscreen).

## Alimentación

| Desde | Hacia | Componente |
|---|---|---|
| J1+ | F1 | fusible **3 A T** |
| F1 | Drev ánodo | Schottky SS54 / 1N5822 |
| Drev cátodo | VCC_12V | |
| J1− | GND | |
| VCC_12V | D1 cátodo | SMAJ15A |
| D1 ánodo | GND | |
| VCC_12V | C1+ | 2200 µF/25 V |
| C1− | GND | |
| VCC_12V | C6+, LM3 IN | |
| LM3 GND | GND | |
| LM3 OUT | VCC_5V | 5,00 V |
| VCC_5V | C7, C8+ | 100 nF, 100 µF |
| VCC_5V | C10, U4 IN | LDO |
| U4 GND | GND | |
| U4 OUT | VCC_SENS_3V3 | 3,30 V |
| VCC_SENS_3V3 | C11+, C12 | 22 µF, 100 nF |

**No existe** `VCC_6V`.

## Actuadores (repetir patrón)

GPIO — Rg 100 Ω — gate MOSFET  
GPIO — Rpd 100 kΩ — GND  
source — GND  
drain — carga− y flyback ánodo  
carga+ y flyback cátodo — `VCC_12V`

| GPIO | Q | Carga |
|---|---|---|
| 25 | Q1 | FAN1 |
| 26 | Q2 | FAN2 |
| 27 | Q3 | HEAT (P2; DNP si no hay PTC) |

## Sensores

| Señal | Cadena |
|---|---|
| SDA | ESP32 GPIO21 ↔ SHT30 SDA ↔ SCD41 SDA; Rpu1 4,7 kΩ a VCC_SENS_3V3 |
| SCL | ESP32 GPIO22 ↔ SHT30 SCL ↔ SCD41 SCL; Rpu2 4,7 kΩ a VCC_SENS_3V3 |
| SHT30 | VDD=VCC_SENS_3V3; VSS=GND; ADDR=GND; C15 100 nF |
| SCD41 | VDD=VDDH=VCC_SENS_3V3; GND; C13 10 µF + C14 100 nF |

## ESP32

VIN → VCC_5V  
GND → GND  
3V3 → 3V3_MCU (**no** a sensores)  
pin 5V USB → NC
