# Guía Proteus — nodo ambiental AMB-V1

Usa **esta lista** para Pick Devices. Luego el montaje por partes.  
Si SnapEDA te ofrece un *Sponsored link* que no coincide con el tipo, ignóralo.

Esquemas de referencia (pantalla al lado): `hardware/esquematicos/ambiental/01-…04-*.png`  
BOM: `hardware/bom/BOM-AMB-V1.csv`  
Cálculo: `hardware/calculos/nodo-ambiental-v1.md`

**No abras ni grabes encima de** `prototipo/PROYECTO_PABLO_BASELINE.pdsprj` (eso es el acuático).

---

## Antes de tocar un componente

Esto **no** es el nodo acuático. Si copias el V2 a ciegas, el circuito queda mal:

| Ítem | Acuático V2.1 | **AMB-V1 (este proyecto)** |
|---|---|---|
| Archivo | `PROYECTO_PABLO_V2.pdsprj` | `PROYECTO_PABLO_AMB_V1.pdsprj` |
| F1 | 5 A T | **3 A T** |
| Riel 6 V | sí (bombas) | **no existe** |
| Buck | LM2596 6 V **y** 5 V | **solo** LM2596 **5,00 V** |
| 3,3 V sensores | 3V3 del DevKit (DS18B20) | **U4 AMS1117-3.3** aparte |
| Sensores | HC-SR04, DS18B20, turbidez | SHT30, SCD41, I²C |
| Actuadores | bombas 6 V + válvula | ventiladores **12 V** |
| GPIO | 5, 18, 4, 36, 25–27, 14 | **21, 22, 25, 26, 27** (propuesta) |

No dibujar: DHT22, MQ-135, MH-Z19B, relé, 220 V, TVS 68 V, 7805, NFC, UPS.

---

## Cómo elegir en Pick Devices

Proteus mezcla **función eléctrica** y **encapsulado**. Para este prototipo:

| Lo que ves en la lista | Qué es | ¿Lo usamos? |
|---|---|---|
| **CAP-ELEC / ELECTROLYTIC / polarizado** (símbolo con +) | Electrolítico through-hole | Sí: C1, C6, C8, C11 |
| **CAP / CERAMIC / no polarizado** (dos placas, sin +) | Cerámico | Sí: C7, C10 (si 10 µF cerámico), C12, C13, C14, C15 |
| **SMD / 0805 / 1206 / SMA** | Montaje superficial | Válido **en el esquema**. En protoboard real preferimos through-hole |
| **THT / axial / radial / DO-201 / TO-220** | Agujero pasante | Preferido para prototipo físico |
| **Sponsored** que no sea el componente | Basura de catálogo | Nunca |

**Regla de condensadores:**

- **Electrolítico** = mucha capacidad en rieles. **Tiene polaridad**: + al VCC, − a GND.
- **Cerámico** = desacople (100 nF) y C13 10 µF del SCD41. **Sin polaridad**.
- C11 (22 µF salida AMS1117) = electrolítico o tántalo, **no** un cerámico solo (el LDO se puede oscilar).

**Regla de diodos:**

- **Schottky** = solo `Drev` (**SS54**; si no está, **1N5822**), en **serie** en el +.
- **TVS 15 V** = solo D1 (**SMAJ15A**), en **paralelo** al 12 V. No P6KE68A.
- **Rectificador 3 A (1N5408)** = flyback de cada ventilador. No Schottky.

Proteus numera `D2`, `FU1`… Da igual el número. Importa el **VALUE** y el **tipo**.

---

## 0. Proyecto (haz esto primero)

1. Proteus → **File → New Project**.
2. Nombre: `PROYECTO_PABLO_AMB_V1`.
3. Carpeta: `C:\Users\pablo\projects\proyecto-titulo\prototipo\`.
4. Solo esquemático (no PCB todavía). Hoja **A3 apaisado** (o A4 si A3 no cabe; entonces usa **varias hojas** con nets).
5. Un solo net `GND` (GND estrella: todos los GND al mismo net, no islas).
6. Crea nets / labels: `VCC_12V`, `VCC_5V`, `VCC_SENS_3V3`, `3V3_MCU`, `GND`, `SDA`, `SCL`, `GPIO21`, `GPIO22`, `GPIO25`, `GPIO26`, `GPIO27`.

Si Proteus pide “default template”: Schematic Capture, no PCB Layout.

Abre al lado (Windows lado a lado): `hardware/esquematicos/ambiental/01-alimentacion.png`.

---

## Lista completa — qué buscar y qué tipo es

### Parte A — Alimentación

| Ref | Qué es | Tipo en Proteus | VALUE | Buscar | Si no está, usa | Encapsulado | Polaridad / pines |
|---|---|---|---|---|---|---|---|
| J1 | Borna fuente 12 V | Conector 2 pines | FUENTE | `TERMINAL`, `CONNECTOR`, `TBLOCK` | Header 2 pines | bornas | Pin1 = +, pin2 = GND |
| F1 | Fusible lento | **FUSE** | **3A** (T / slow si existe) | `FUSE` | Fuse genérico, edita VALUE=3 | portafusible | En serie en el + |
| Drev | Polaridad inversa | **Schottky** | `SS54` o `1N5822` | `SCHOTTKY`, `1N5822`, `SS54` | `DIODE` label `1N5822` | DO-201 o SMA | Ánodo ← fusible, cátodo → `VCC_12V` |
| D1 | TVS 15 V | **TVS** | `SMAJ15A` / `1SMB15AT3` / P6KE15A | `TVS`, `SMAJ15`, `1SMB15` | Zener **15 V** | SMA | Cátodo → `VCC_12V`, ánodo → GND |
| C1 | Bulk 12 V | **Electrolítico** | 2200 µF / **25 V** | `CAP-ELEC` `2200u` | CAP polarized 2200u | radial grande | **+** a `VCC_12V` |
| C6 | Cin buck 5 V | **Electrolítico** | 100 µF / 25 V | `CAP-ELEC` `100u` | CAP polarized | radial | **+** a `VCC_12V`, junto a LM3 IN |
| LM3 | Buck 5 V | **Módulo DC-DC / LM2596** | 5 V | `LM2596` | `REGULATOR` 3 pines, label `LM2596-5V` | módulo | IN=`VCC_12V`, GND=`GND`, OUT=`VCC_5V`. **Prohibido 7805** |
| C7 | Desacople HF 5 V | **Cerámico** | **100 nF** | `CAP` `100n` ceramic | CAP 100n | cerámico | sin polaridad |
| C8 | Filtro 5 V | **Electrolítico** | 100 µF / 16 V | `CAP-ELEC` `100u` | CAP polarized | radial | **+** a `VCC_5V` |
| C10 | Cin LDO | Cerámico 10 µF (o electro) | 10 µF / 16 V | `CAP` `10u` | `CAP-ELEC` 10u | 0805 o radial | si electro: **+** a `VCC_5V` |
| U4 | LDO sensores | **AMS1117-3.3** / regulador 3.3 V | 3.3 V | `AMS1117`, `LM1117`, `LD1117`, `1117` | `REGULATOR` 3 pines, **editá el nombre** a `AMS1117-3.3` | SOT-223 / módulo 3 pines | IN=`VCC_5V`, GND=`GND`, OUT=`VCC_SENS_3V3`. **No uses 7833 ni 78L33** (ver nota abajo) |
| C11 | Cout LDO | **Electrolítico o tántalo** | **22 µF** / 16 V | `CAP-ELEC` `22u` | CAP polarized 22u | radial chico | **+** a `VCC_SENS_3V3` |
| C12 | HF LDO | **Cerámico** | 100 nF | `CAP` `100n` | CAP 100n | cerámico | en `VCC_SENS_3V3` |

**U4 en Pick Devices — no es un 78xx.** El 7833 (1 A) y el 78L33 (100 mA) son familia 7805: dropout típ. ~2 V. Este riel entra a **5,00 V**; 5 − 3,3 = 1,7 V, **no alcanza** para un 78xx. El AMS1117 es LDO (dropout ~1,1 V) y sí regula 5 V → 3,3 V. El 78L33 además no cubre el pico 205 mA del SCD41.

Si Proteus no tiene `AMS1117` / `LM1117`: pon un **REGULATOR** de 3 pines (el símbolo genérico, no el 7833), cambia el texto a `AMS1117-3.3`, cableá VI=`VCC_5V`, GND=`GND`, VO=`VCC_SENS_3V3`. En el protoboard real compras el módulo AMS1117-3.3; el pinout físico (GND–OUT–IN) no es el del 78xx (IN–GND–OUT).

No hay LM2 ni `VCC_6V`. Si lo estás dibujando, estás en el proyecto equivocado.

### Parte B — Actuadores (×3 canales iguales, todos a 12 V)

| Ref | Qué es | Tipo | VALUE | Buscar | Si no está | Encapsulado | Notas |
|---|---|---|---|---|---|---|---|
| Q1 Q2 Q3 | MOSFET N logic-level | **NMOS** | IRLZ44N | `IRLZ44N` | `NMOS` label `IRLZ44N` | **TO-220** (no BSS138) | Source a GND. No IRFZ44N |
| R1 R3 R5 | Gate | **RES** | 100 Ω | `RES` `100` | RES genérica | axial/0805 | GPIO → gate |
| R2 R4 R6 | Pull-down | **RES** | **100 kΩ** | `RES` `100k` | RES 100k | axial/0805 | GPIO a GND |
| D2 D3 D4 | Flyback | **Diodo 3 A** | 1N5408 | `1N5408` | `DIODE` 3 A label `1N5408` | **DO-201** | No Schottky. Cátodo a `VCC_12V` |
| FAN1 | Ventilación | **MOTOR DC** | 12 V | `MOTOR` | MOTOR | — | Solo `VCC_12V` |
| FAN2 | Extracción (P1) | **MOTOR DC** | 12 V | `MOTOR` | MOTOR | — | DNP si no lo vas a montar aún |
| HEAT | PTC (P2) | **MOTOR** o `INDUCTOR` | 12 V | `MOTOR` / `INDUCTOR` | INDUCTOR label `PTC` | — | Q3 DNP si no hay PTC |

### Parte C — Sensores I²C

Ninguno de estos chips suele estar como “SHT30” en Proteus. Usa **HEADER / CONNECTOR** de 4 pines y pon el label. Lo importante es el **net**, no el 3D.

| Ref | Qué es | Tipo | VALUE / label | Buscar | Si no está | Pines a cablear |
|---|---|---|---|---|---|---|
| Rpu1 | Pull-up SDA | **RES** | 4.7 kΩ | `RES` `4.7k` | RES 4k7 | `SDA` → `VCC_SENS_3V3` |
| Rpu2 | Pull-up SCL | **RES** | 4.7 kΩ | `RES` `4.7k` | RES 4k7 | `SCL` → `VCC_SENS_3V3` |
| U_SHT | SHT30 | Header 4–6 pines | `SHT30` | `HEADER`, `CONNECTOR` | Header 4 label `SHT30` | VDD=`VCC_SENS_3V3`, VSS=GND, ADDR=**GND**, SDA, SCL |
| C15 | Desacople SHT | **Cerámico** | 100 nF | `CAP` `100n` | CAP 100n | VDD SHT a GND |
| U_SCD | SCD41 | Header 4–5 pines | `SCD41` | `HEADER` | Header 4 label `SCD41` | VDD **y** VDDH = `VCC_SENS_3V3`, GND, SDA, SCL |
| C13 | Bulk SCD | **Cerámico 10 µF** | 10 µF | `CAP` `10u` ceramic | `CAP-ELEC` 10u + al VDD | VDD SCD a GND |
| C14 | HF SCD | **Cerámico** | 100 nF | `CAP` `100n` | CAP 100n | VDD SCD a GND |
| U_BME | BME680 P2 | Header 4 | `BME680` | `HEADER` | Header 4; **no montar** si no hay presupuesto | VDD=3V3 SENS, GND, SDO=**GND**, SDA, SCL |
| C16 | Desacople BME | Cerámico 100 nF | 100 nF | `CAP` `100n` | — | solo si montas U_BME |
| U_BH | BH1750 P2 | Header 4 | `BH1750` | `HEADER` | Header 4 | VCC=3V3 SENS, GND, ADDR=**GND**, SDA, SCL |
| C17 | Desacople BH | Cerámico 100 nF | 100 nF | `CAP` `100n` | — | solo si montas U_BH |

**Prohibido** alimentar U_SHT / U_SCD / U_BME / U_BH desde `3V3_MCU` o desde `VCC_5V`.

### Parte D — ESP32

| Ref | Qué es | Tipo | VALUE | Buscar | Si no está | Notas |
|---|---|---|---|---|---|---|
| ESP1 | DevKit | **ESP32 DEV KIT** | ESP32 | `ESP32 DEV KIT`, `ESP32` | ESP32 genérico | VIN=`VCC_5V`. Pin **5V USB = NC**. 3V3 → net `3V3_MCU` **sin** unirlo a sensores |
| R_EN | Pull-up EN | **RES** | 10 kΩ | `RES` `10k` | — | Solo si EN flota en tu modelo |

GPIO (propuesta; label en el esquema, silkscreen del lote = `PENDIENTE_VERIFICACION`):

| GPIO | Net / destino |
|---|---|
| 21 | `SDA` |
| 22 | `SCL` |
| 25 | R1 → Q1 FAN1 |
| 26 | R3 → Q2 FAN2 |
| 27 | R5 → Q3 HEAT (si montas Q3) |

No uses GPIO0, 2, 12, 15 como salidas de ventilador (strapping).

---

## Parte A — montaje alimentación (`01-alimentacion.png`)

Hazlo en este orden. No pases a B hasta el checklist A.  
El nombre entre paréntesis es el que buscas en Pick Devices / el VALUE del símbolo.

### A1. Entrada 12 V

1. J1 (borna 2 pines / `TBLOCK` o `TERMINAL`, label `FUENTE`): pin + y pin GND.
2. Del + → F1 (fusible lento **3 A T**; VALUE=`3A`, no 5).
3. F1 → **ánodo** del Schottky Drev (**SS54**; si no está, **1N5822**).
4. **Cátodo** del SS54 → label `VCC_12V`.
5. J1 GND → `GND`.

### A2. Protección en `VCC_12V`

6. C1 (electrolítico **2200 µF / 25 V**, `CAP-ELEC`): + a `VCC_12V`, − a GND.
7. D1 TVS (**SMAJ15A**; si no está, `1SMB15AT3` o P6KE15A, nunca P6KE68A): cátodo a `VCC_12V`, ánodo a GND.
8. Desde `VCC_12V` saldrá más tarde el + de los ventiladores (Parte B).

### A3. Buck 5 V (el único)

9. C6 (electrolítico **100 µF / 25 V**, `CAP-ELEC`): + a `VCC_12V`, − a GND, pegado al IN de LM3.
10. LM3 (módulo **LM2596** a 5,00 V; label `LM2596-5V` o `LM2596-ADJ`): IN=`VCC_12V`, GND=`GND`, OUT=`VCC_5V`. No 7805.
11. En `VCC_5V`: C7 (cerámico **100 nF**, `CAP` / X7R) + C8 (electrolítico **100 µF / 16 V**, `CAP-ELEC`, + al 5 V).

### A4. LDO de sensores (no te lo saltes)

12. C10 (**10 µF / 16 V**, cerámico `CAP` o electrolítico `CAP-ELEC`): de `VCC_5V` a GND, junto al IN de U4.
13. U4 (LDO **AMS1117-3.3**; en Proteus **LM1117DT-3.3** / `LM1117DT-3,3`, no el `-1,8` ni el 7833): IN=`VCC_5V`, GND=`GND`, OUT=`VCC_SENS_3V3`.
14. En `VCC_SENS_3V3`: C11 (electrolítico **22 µF / 16 V**, `CAP-ELEC`, +) + C12 (cerámico **100 nF**, `CAP`).

### A5. Antes de seguir

- [ ] F1 es fusible **3 A T**, no 5 A
- [ ] No hay ningún regulador a 6 V
- [ ] Drev es **SS54** (o 1N5822) **en serie**; D1 es **SMAJ15A** **en paralelo**
- [ ] C1 es electrolítico 2200 µF **25 V**
- [ ] C7 y C12 son cerámicos **100 nF**
- [ ] C11 es electrolítico **22 µF**, no 100 nF
- [ ] U4 es **LM1117 / AMS1117 a 3,3 V**, no 7833
- [ ] Existen tres nets distintos: `VCC_12V`, `VCC_5V`, `VCC_SENS_3V3`

---

## Parte B — actuadores (`02-actuadores.png`)

Un canal (repite para FAN1, FAN2; HEAT opcional):

1. Source del MOSFET Q (**IRLZ44N**, TO-220; no IRFZ44N ni BSS138) → `GND`.
2. Drain → lado − del motor **y ánodo** del diodo flyback (**1N5408**; no Schottky).
3. Lado + del motor **y cátodo** del 1N5408 → `VCC_12V`.
4. Gate → resistencia de gate (**100 Ω**, `RES` VALUE=`100`) → GPIO (25 / 26 / 27).
5. Del mismo GPIO → resistencia pull-down (**100 kΩ**, `RES` VALUE=`100k`) → `GND`.

| Canal | GPIO | MOSFET (IRLZ44N) | Gate 100 Ω | Pull-down 100 kΩ | Flyback 1N5408 | Carga |
|---|---|---|---|---|---|---|
| FAN1 vent. | GPIO25 | Q1 | R1 | R2 | D2 | MOTOR 12 V (`MOTOR`) |
| FAN2 extr. | GPIO26 | Q2 | R3 | R4 | D3 | MOTOR 12 V (`MOTOR`) |
| HEAT PTC | GPIO27 | Q3 | R5 | R6 | D4 | PTC 12 V (`MOTOR` o `INDUCTOR` label `PTC`) |

Si no dibujas PTC: omite Q3/R5/R6/D4/HEAT. Mínimo defendible = **solo FAN1**.

---

## Parte C — sensores I²C (headers de 4 pines)

En Proteus **no busques** “SHT30” ni “SCD41”. Pon un **HEADER de 4 pines** (`HEADER`, `CONN-SIL4`, `CONNECTOR` 1×4) por sensor y pon el label.

**Numeración del esquema (igual en todos).** Pin 1 = el que Proteus marca con el cuadrado / pin 1 del footprint.

| Pin del header | Net | A dónde va |
|---|---|---|
| **1** | `VCC_SENS_3V3` | 3,3 V del LM1117 (U4). **Nunca 5 V.** |
| **2** | `GND` | GND estrella |
| **3** | `SDA` | GPIO21 del ESP32 |
| **4** | `SCL` | GPIO22 del ESP32 |

Eso **no** es el silkscreen del módulo de tienda. Al auditar el lote se reetiqueta pin 1–4 si el fabricante los ordenó distinto.

Pines que el chip tiene y el header de 4 **no muestra** (se asumen cableados en el breakout; se verifican al comprar):

| Módulo | Fuera del header de 4 | Qué hacer al auditar |
|---|---|---|
| SHT30-DIS-B | ADDR a GND (0x44); nRST flotando | Si el módulo trae pad ADDR, a GND |
| SCD41 | VDD unido a VDDH | Si salen dos pads de alimentación, unirlos a 3,3 V |
| BME680 P2 | SDO a GND (0x76) | Si hay SDO, a GND |
| BH1750FVI P2 | ADDR a GND (0x23) | Si hay ADDR, a GND |

### C1. Pull-ups del bus (una sola vez, no por sensor)

1. Rpu1 (**4,7 kΩ**, `RES` `4.7k`): pin **3** (`SDA`) → `VCC_SENS_3V3`
2. Rpu2 (**4,7 kΩ**, `RES` `4.7k`): pin **4** (`SCL`) → `VCC_SENS_3V3`

Los dos headers comparten los mismos nets `SDA` y `SCL`.

### C2. U_SHT — label `SHT30` (HEADER 4)

| Pin | Conexión |
|---|---|
| 1 | `VCC_SENS_3V3` + C15 cerámico **100 nF** a GND (junto al pin 1) |
| 2 | `GND` |
| 3 | `SDA` |
| 4 | `SCL` |

### C3. U_SCD — label `SCD41` (HEADER 4)

| Pin | Conexión |
|---|---|
| 1 | `VCC_SENS_3V3` + C13 cerámico **10 µF** y C14 cerámico **100 nF** a GND (junto al pin 1) |
| 2 | `GND` |
| 3 | `SDA` (mismo net que el SHT30) |
| 4 | `SCL` (mismo net que el SHT30) |

### C4. P2 opcional (mismo header de 4 pines)

- `BME680`: pines 1–4 iguales. C16 100 nF en pin 1.
- `BH1750`: pines 1–4 iguales. C17 100 nF en pin 1.

No montes BME280 y BME680 a la vez (misma dirección 0x76).

---

## Parte D — ESP32 (`04-esp32.png`)

Tipo: **ESP32 DevKit** (`ESP32 DEV KIT`, chip ESP32-WROOM-32). No Arduino.

1. VIN → `VCC_5V`.
2. GND → `GND`.
3. Pin **5V** (USB) → **nada** (NC).
4. Pin 3V3 → net `3V3_MCU`. **No** puentes a `VCC_SENS_3V3`.
5. GPIO21 → `SDA`. GPIO22 → `SCL`.
6. GPIO25/26/27 → R1/R3/R5 (**100 Ω**) de la Parte B.
7. EN: R_EN (resistencia **10 kΩ**, `RES` VALUE=`10k`) a `3V3_MCU` solo si el símbolo no trae pull-up.

---

## Parte E — ERC y guardar

1. Tools → Electrical Rule Check (o Design Rule).
2. Caza: GND flotante, pines de alimentación sin net, TVS al revés, flyback al revés.
3. **File → Save** como `PROYECTO_PABLO_AMB_V1.pdsprj` en `prototipo\`.

No simules el SCD41: Proteus no lo modela. El esquema es de **documentación y ERC**, igual que el acuático V2.1.

---

## Checklist de tipos (rápido)

- [ ] C1, C6, C8, C11 = **electrolíticos** (con +): 2200 µF/25 V, 100 µF/25 V, 100 µF/16 V, 22 µF/16 V
- [ ] C7, C12, C14, C15 = cerámicos **100 nF** (`CAP`)
- [ ] C13 = cerámico **10 µF** junto al SCD41
- [ ] F1 = fusible **3 A T**, no 5 A
- [ ] Drev = Schottky **SS54** (o 1N5822) **en serie**
- [ ] D1 = TVS **SMAJ15A** **en paralelo** (no P6KE68A)
- [ ] Flyback = **1N5408**, cátodo a 12 V
- [ ] Q = **IRLZ44N** TO-220, no MOSFET de señal
- [ ] U4 = **LM1117DT-3.3** / AMS1117-3.3, no 7833
- [ ] Pull-downs de gate = **100 kΩ**, no 10 kΩ
- [ ] Pull-ups I²C = **4,7 kΩ a VCC_SENS_3V3**, no a 5 V
- [ ] U_SHT = **SHT30-DIS-B**, ADDR = GND; U_SCD = **SCD41**, VDD = VDDH
- [ ] ESP1 = **ESP32 DevKit**: VIN=5 V, USB 5 V = NC, 3V3 MCU ≠ sensores
- [ ] Cero componentes 6 V, DHT22, MQ-135, relé

Cuando el ERC pase, el siguiente paso de banco es AMB-01 (`hardware/pruebas/AMB-01-rieles.md`), no firmware.
