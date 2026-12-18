# Justificación del circuito (puente hardware ↔ informe)

Cobre acuático vigente: **PT_ACUATICO rev 1.0** (V2.2 bucks + WROOM + A02YYUW TECH-009). Baseline: `prototipo/docs/BASELINE_PROTEUS.md` (no editar).  
Cálculos: `hardware/calculos/auditoria-v2.1-cierre.md` + `hardware/calculos/lm2596-discreto-v2.2.md`.  
Cobre ambiental: **PT_AMBIENTAL rev 1.0** (AMB-V1) — ver tabla al final.

| Bloque | Requisito | Topología V2.1 | Alternativas descartadas | Cálculo | Parte | Cómo se valida |
|---|---|---|---|---|---|---|
| Entrada | 12 V protegida | F1 5 A T + SS54 + C1 2200 µF/25 V + SMAJ15A | 10 A; P6KE68A; sin Schottky | I pico ≈ 2.4 A; Vclamp TVS < 40 V | SMAJ15A | polaridad inversa; Vin |
| Buck 6 V | Bombas | LM2596T-ADJ + L 33 µH + 1N5822 + R15/R16 | 7806; módulo 4 pines en PCB | 2×1 A / η 0.8; 6,05 V | LM2596T-ADJ | Vout @ 2 bombas |
| Buck 5 V | Sensores + VIN | Igual, R17/R18 → 5,03 V | 5 V USB al MCU; 7805 | 0.6 A | LM2596T-ADJ | VIN ESP32 |
| MCU | Control local | ESP32-WROOM-32E, 3,3 V LDO | DevKit VIN=5 V; 5 V al pin 3V3 | 379 mA pico TX | WROOM-32E-N4 | 3V3 @ Wi-Fi |
| Bombas | 6 V inductiva | IRLZ44N low-side + 100 Ω + 100 kΩ + 1N5408 | relé; PWM | Id ≤ 1 A; máx. 2 ON | IRLZ44N | VDS(on), nivel |
| Válvula | 12 V | Igual, riel 12 V | relé | Id ≤ 0.8 A | IRLZ44N | estado hidráulico |
| Nivel | UART 3,3 V estanco | A02YYUW UART2 GPIO16/17 | HC-SR04 + divisor 10 k/20 k (V2.1) | TX TTL a `3V3`; no choca UART0 | SEN0311 (lote PV) | AE-04 timeout / trama |
| Temperatura | 1-Wire | DS18B20 3.3 V + 4.7 kΩ | pull-up a 5 V | — | DS18B20 | CRC |
| Turbidez | ADC ≤ 3.1 V | 10 k/15 k + 10 µF | 5 V directo; 100 µF | Vmax 3.00 V; fc 2.7 Hz | módulo 5 V | GPIO36 < 3.1 V |

NFC y UPS: no están en este cobre.

---

# Nodo ambiental AMB-V1 (TECH-005)

Cobre **nuevo** (no el baseline Proteus). Cálculos: `hardware/calculos/nodo-ambiental-v1.md`. Datasheets: `hardware/datasheets/README.md`.

| Bloque | Requisito | Topología AMB-V1 | Alternativas descartadas | Cálculo | Parte | Cómo se valida |
|---|---|---|---|---|---|---|
| Entrada | 12 V protegida | F1 **3 A T** + SS54 + C1 2200 µF/25 V + SMAJ15A | 5 A acuático; P6KE68A | I pico ≈ 1,3 A (2 fans); inrush ~3 A | SMAJ15A | polaridad inversa; Vin |
| Buck 5 V | VIN ESP32 | LM2596 5,00 V | 7805; USB al MCU | 0,57 A / 3 A = 19 % | LM2596 | VIN @ Wi-Fi |
| LDO sensores | 3,3 V limpio | AMS1117-3.3 desde 5 V | 3V3 del DevKit; SCD41 a 5 V | I pico 205 mA; VIH@5 V = 3,25 V (sin margen) | AMS1117-3.3 | ripple < 30 mVpp (AMB-02) |
| MCU | Control local | ESP32 DevKit, VIN=5 V, USB 5 V NC, 3V3 MCU ≠ sensores | Raspberry Pi | — | ESP32 | sin USB |
| FAN1/FAN2/HEAT | 12 V inductiva | IRLZ44N low-side + 100 Ω + 100 kΩ + 1N5408 | relé; 220 V; PWM | Id ≤ 0,50 A/fan; máx. 2 ON | IRLZ44N | VDS(on) < 0,15 V |
| T + HR | I²C 3,3 V | SHT30 ADDR=GND → 0x44 + C 100 nF | DHT22; pull-up a 5 V | VDD 2,15–5,5 V; ±0,2 °C / ±2 %HR | SHT30-DIS | CRC, timeout (AMB-03/04) |
| CO₂ | I²C 3,3 V | SCD41 0x62; VDD=VDDH; C 10 µF+100 nF | MH-Z19B genérico; MQ; 5 V I²C | 205 mA pico; ASC OFF 0x2416 | SCD41 | CRC, ASC=0 (AMB-09) |
| VOC / lux | I²C 3,3 V | BME680 0x76 y/o BH1750 0x23 (P2) | MQ-135; BME280+BME680 juntos | VDD máx. 3,6 V | P2 DNP OK | scan I²C |
| Pull-ups | Fast/Standard I²C | 4,7 kΩ a 3,3 V SENS | 4,7 kΩ a 5 V | Rp 0,97 k–12 kΩ @ 100 kHz | 4,7 kΩ | flancos / scan |

Plan B SHT30 = BME280 **3,3 V** (VDD máx. 3,6 V). Plan B SCD41 = MH-Z19C original (UART 5 V: **no dibujado**; exigiría divisor o UART 3,3 V del lote).

NFC y UPS: no están en este cobre.
