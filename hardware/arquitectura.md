# Arquitectura de bloques

Alineada a `prototipo/docs/ARCHITECTURE.md`.

```mermaid
flowchart TB
  API[API meteorológica] --> REF[Motor de referencia]
  REF --> LIM[Validación de límites]
  LIM --> CFG[Configuración del nodo]
  CFG --> NA[Nodo ambiental ESP32]
  CFG --> NQ[Nodo acuático ESP32]
  NA --> APP[App móvil]
  NQ --> APP
  NFC[NFC trigger] --> APP
  APP -->|"BLE / Wi-Fi"| NA
  APP -->|"BLE / Wi-Fi"| NQ
```

## Nodo acuático (baseline Proteus vs V2.1)

El baseline visual sigue en `prototipo/evidence/`. **A dibujar ahora:** V2.1 (F1 5 A T, SMAJ15A, divisores 10k/20k y 10k/15k, VIN ESP32).

| Bloque | V2.1 | Riesgo residual |
|---|---|---|
| Entrada 12 V | F1 5 A T + Schottky + C1 25 V + SMAJ15A | inrush; I bombas no medida |
| LM2596 6 V / 5 V | 6 V bombas (≤2 A); 5 V lógica | no usar 78xx en bombas |
| ESP32 DevKit | VIN=5 V; USB 5 V NC | firmware no recuperado |
| IRLZ44N + 1N5408 ×4 | ON/OFF, no PWM | Vgs 3.3 V no datasheet-5 V |
| HC-SR04 | 10 k / 20 k → 3.33 V | GPIO5 strapping |
| DS18B20 | 3.3 V + 4.7 kΩ | parásitos |
| Turbidez | 10 k / 15 k + 10 µF → 3.00 V | MPN del módulo |

## Nodo ambiental (AMB-V1, TECH-005)

Spec: `prototipo/docs/NODO_AMBIENTAL.md`. Histórico DHT22/MQ-135 **superseded**.

| Bloque | AMB-V1 | Riesgo residual |
|---|---|---|
| Entrada 12 V | F1 3 A T + Schottky + C1 25 V + SMAJ15A | I de etiqueta de fans no medida |
| LM2596 5 V | VIN ESP32; **sin** riel 6 V | trimpot del módulo |
| LDO 3,3 V sensores | AMS1117-3.3 dedicado (SCD41) | ripple 30 mV vs Wi-Fi |
| ESP32 DevKit | VIN=5 V; 3V3 MCU ≠ sensores | firmware no escrito |
| IRLZ44N + 1N5408 ×3 | 12 V, máx. 2 ON, no PWM | Vgs 3,3 V no datasheet-5 V |
| SHT30 + SCD41 | I²C 0x44 / 0x62, pull-up 4,7 kΩ | addr del breakout |
| P2 BME680 / BH1750 | DNP OK | no montar BME280+BME680 |

No está en el Proteus baseline. IEC: `hardware/esquematicos/ambiental/`.
