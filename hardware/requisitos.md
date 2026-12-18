# Requisitos de hardware

Derivados del baseline v3. Medibles. Lo no confirmado en Proteus queda marcado.

## Funcionales

| ID | Requisito | Dato / tolerancia | Verificación |
|---|---|---|---|
| HF-01 | Control local autónomo del recinto | Sigue operando sin Internet/app/API | Ensayo de pérdida de red |
| HF-02 | Nodo acuático: nivel, temperatura, turbidez | Sensores del Proteus | Lecturas vs banco |
| HF-03 | Tres bombas + válvula con driver MOSFET | GPIO25/26/27 + GPIO14 | Corriente y efecto hidráulico |
| HF-04 | Autodiagnóstico de módulos reemplazables | timeout, rango, congelado, OC/abierto | Fallos inyectados |
| HF-05 | NFC trigger + datos BLE/Wi-Fi | NFC no transporta telemetría | Flujo app |
| HF-06 | Referencia climática por API, no control directo | Consigna limitada localmente | Modo CLIMA_EN_VIVO |
| HF-07 | Respaldo energético cargas críticas | Estados MAINS/ON_BATTERY/… | Corte de 12 V (diseño; no cobre) |
| HF-08 | ANN/MLP de pronóstico T **no** sustituye el lazo | Inferencia NaN o ausente → histéresis intacta | SYS-01; `IA_BORDE.md` |

## Eléctricos (V2.1 a dibujar — no el rótulo 10 A del baseline)

| ID | Magnitud | Mín | Típ | Máx | Unidad | Estado |
|---|---|---|---|---|---|---|
| HE-01 | Vin | | 12 | | V | diseño |
| HE-02 | Fusible F1 | | 5 | | A T | V2.1; baseline era 10 A |
| HE-03 | Riel bombas | | 6 | | V | LM2596; máx. 2 bombas ON |
| HE-04 | Riel sensores 5 V | | 5 | | V | LM2596 |
| HE-05 | Lógica ESP32 | | 3.3 | | V | DevKit, VIN=5 V |

## Interfaces (V2.1)

| ID | Interfaz | Dirección | Notas |
|---|---|---|---|
| HI-01 | A02YYUW (nivel) | GPIO16 / GPIO17 UART2 | VCC=`3V3`; RX MCU=16, TX MCU=17. HC-SR04 GPIO5/18 superseded (TECH-009) |
| HI-02 | DS18B20 | GPIO4 | 3.3 V, 4.7 kΩ |
| HI-03 | Turbidez | GPIO36 | R13=10 k, R14=15 k, C9=10 µF |
| HI-04 | PUMP1..3 | GPIO25..27 | IRLZ44N + 1N5408, 6 V, I≤1 A |
| HI-05 | VALVE | GPIO14 | IRLZ44N + 1N5408, 12 V |
| HI-06 | Debug | UART ESP32 | `PENDIENTE_VERIFICACION` |

## Eléctricos (AMB-V1 — nodo ambiental)

| ID | Magnitud | Mín | Típ | Máx | Unidad | Estado |
|---|---|---|---|---|---|---|
| HE-A01 | Vin | | 12 | | V | diseño |
| HE-A02 | Fusible F1 | | 3 | | A T | no copiar 5 A |
| HE-A03 | Riel actuadores | | 12 | | V | fans / PTC |
| HE-A04 | Riel VIN | | 5,00 | | V | LM2596 |
| HE-A05 | Riel sensores | | 3,30 | | V | U4, no 3V3 DevKit |

## Interfaces (AMB-V1)

| ID | Interfaz | Dirección | Notas |
|---|---|---|---|
| HI-A01 | I²C SDA/SCL | GPIO21/22 **propuestos** | 4,7 kΩ a 3,3 V SENS |
| HI-A02 | SHT30 | 0x44 | ADDR=GND |
| HI-A03 | SCD41 | 0x62 | ASC OFF en firmware |
| HI-A04 | FAN1..2 / HEAT | GPIO25/26/27 **propuestos** | IRLZ44N + 1N5408, 12 V |

## Funcional extra ambiental

| ID | Requisito | Verificación |
|---|---|---|
| HF-A01 | Timeout I²C → módulo ERROR | AMB-04 |
| HF-A02 | Wi-Fi caído, lazo sigue | AMB-07 |
| HF-A03 | API no mueve GPIO | AMB-08 |
| HF-A04 | ANN no mueve GPIO | SYS-01 / IMP-10 |
