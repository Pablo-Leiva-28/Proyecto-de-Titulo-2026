# Guía Proteus — nodo acuático V2.1 / V2.2 (buck discreto)

Usa **esta lista** para Pick Devices. Luego el montaje por partes.  
Si SnapEDA te ofrece un *Sponsored link* que no coincide con el tipo (borna, LED, etc.), ignóralo.

Esquemas: `hardware/esquematicos/01-…04-*.png`  
Buck integrado (sin módulo 4 pines): `hardware/esquematicos/05-lm2596-discreto.png`  
Guía **solo LM2596:** `hardware/proteus/GUIA-LM2596-DISCRETO.md`  
No grabes encima de `PROYECTO_PABLO_BASELINE.pdsprj`.

---

## Cómo elegir en Pick Devices

Proteus mezcla **función eléctrica** y **encapsulado**. Para este prototipo:

| Lo que ves en la lista | Qué es | ¿Lo usamos? |
|---|---|---|
| **CAP-ELEC / ELECTROLYTIC / polarizado** (símbolo con + y raya) | Electrolítico through-hole | Sí, en C1, C2, C4, C5, C6, C8 |
| **CAP / CERAMIC / no polarizado** (dos placas, sin +) | Cerámico | Sí, en C3, C7 y de preferencia C9 |
| **SMD / 0805 / 1206 / SMA / SMB** | Montaje superficial | Válido **en el esquema** (mismo valor). En protoboard real preferimos through-hole |
| **THT / axial / radial / DO-201 / TO-220** | Agujero pasante | Preferido para prototipo físico |
| **Sponsored** que no sea el componente buscado | Basura de catálogo | Nunca |

**Regla de condensadores (no la mezcles):**

- **Electrolítico** = mucha capacidad (≥ 10 µF) en rieles de alimentación. **Tiene polaridad**: + al VCC, − a GND.
- **Cerámico** = desacople rápido (100 nF) y el filtro del ADC (C9). **No tiene polaridad**.
- No pongas un electrolítico de 2200 µF donde pide 100 nF, ni un cerámico de 100 nF donde pide 2200 µF.

**Regla de diodos:**

- **Schottky** (símbolo con “S” en el cátodo) = `Drev` (polaridad inversa) **y** D8/D9 catch del LM2596 (cátodo al pin SW).
- **TVS** (a menudo dos puntas enfrentadas o “TVS/SMB”) = solo el de 15 V en paralelo al 12 V.
- **Diodo rectificador** (1N5408 / DIODE 3 A) = flyback de bombas y válvula. **No** es el catch del buck.
- No uses un Schottky como TVS ni un TVS en serie como Drev.

Proteus numera solo (`D2`, `FU1`…). Da igual el número. Importa el **VALUE** y el **tipo**.

---

## Lista completa — qué buscar y qué tipo es

### Alimentación (ya empezaste: J1, fusible 5 A, 1N5822, TVS 15 V, C1)

| Ref | Qué es | Tipo en Proteus | VALUE | Buscar | Si no está, usa | Encapsulado | Polaridad |
|---|---|---|---|---|---|---|---|
| J1 | Borna de fuente 12 V | Conector 2 pines | FUENTE | `TERMINAL`, `CONNECTOR`, `TBLOCK` | Header 2 pines | bornas | Pin1 = +, pin2 = GND |
| F1 / FU1 | Fusible lento | **FUSE** | **5A** (T / slow si existe) | `FUSE` | Fuse genérico, edita a 5 | portafusible | En serie en el + |
| Drev | Protección polaridad | **Diodo Schottky** (no silicio normal) | `1N5822` (o SS54) | `SCHOTTKY`, `1N5822` | `DIODE` genérico **label 1N5822** | DO-201 o SMA | Ánodo ← fusible, cátodo → VCC_12V |
| D1 | TVS 15 V | **TVS / Transient suppressor** | `1SMB15AT3` / SMAJ15A / P6KE15A | `TVS`, `SMAJ15`, `1SMB15` | Zener **15 V** | SMA/SMB | Cátodo → VCC_12V, ánodo → GND |
| C1 | Bulk 12 V | **Electrolítico polarizado** | 2200 µF / **25 V** | `CAP-ELEC`, `ELECTROLYTIC` `2200u` | CAP polarized 2200u | radial grande | **+** a VCC_12V |
| C2 | Cin local buck 6 V | **Electrolítico polarizado** | **470 µF / 25 V** | `CAP-ELEC` `470u` | CAP polarized | radial | **+** a VCC_12V, junto al pin VIN de U2 |
| U2 | CI buck 6 V | **LM2596 5 pines** (no módulo 4 pines) | ADJ | `LM2596` | `LM2576` 5 pines, VALUE `LM2596-ADJ` | **TO-220** | Ver A4. **Prohibido 7806** |
| L2 | Inductor buck 6 V | **INDUCTOR** de potencia | **33 µH** | `INDUCTOR` `33u` | INDUCTOR VALUE=33u | bobina / toroide | entre SW y `VCC_6V`; I ≥ 3,5 A |
| D8 | Catch 6 V | **Schottky** (no 1N5408) | `1N5822` o `1N5825` | `SCHOTTKY` `1N5822` | mismo que Drev | DO-201 | cátodo → pin SW; ánodo → GND |
| R15 | FB inferior 6 V | **Resistencia 1 %** | **1,00 kΩ** | `RES` `1k` | RES | axial/0805 | FB → GND |
| R16 | FB superior 6 V | **Resistencia 1 %** | **3,92 kΩ** | `RES` `3.92k` | 3.9k 1 % | axial/0805 | `VCC_6V` → FB |
| C10 | CFF 6 V | **Cerámico** | **3,3 nF** | `CAP` `3.3n` | CAP 3300p | 0805 | paralelo a R16 |
| C3 | Desacople HF 6 V | **Cerámico no polarizado** | **100 nF** (0.1 µF) | `CAP` `100n` / `0.1u` ceramic | CAP genérico 100n | cerámico / 0805 | da igual el lado |
| C4 | Filtro 6 V | **Electrolítico polarizado** | 100 µF / 16 V | `CAP-ELEC` `100u` | CAP polarized | radial | **+** a VCC_6V |
| C5 | Bulk 6 V (bombas) | **Electrolítico polarizado** | **470 µF / 25 V** | `CAP-ELEC` `470u` | CAP polarized 470u | radial | **+** a VCC_6V |
| C6 | Cin local buck 5 V | **Electrolítico polarizado** | **220 µF / 25 V** | `CAP-ELEC` `220u` | 470 µF mismo lote que C2 | radial | **+** a VCC_12V, junto al pin VIN de U3 |
| U3 | CI buck 5 V | **LM2596 5 pines** | ADJ | `LM2596` | igual que U2 | **TO-220** | vía L3 → `VCC_5V`. **Prohibido 7805** |
| L3 | Inductor buck 5 V | **INDUCTOR** de potencia | **33 µH** | `INDUCTOR` `33u` | igual que L2 | bobina / toroide | entre SW y `VCC_5V` |
| D9 | Catch 5 V | **Schottky** | `1N5822` | `SCHOTTKY` | 1N5822 | DO-201 | cátodo → SW; ánodo → GND |
| R17 | FB inferior 5 V | **Resistencia 1 %** | **1,00 kΩ** | `RES` `1k` | RES | axial/0805 | FB → GND |
| R18 | FB superior 5 V | **Resistencia 1 %** | **3,09 kΩ** | `RES` `3.09k` | 3.01k 1 % | axial/0805 | `VCC_5V` → FB |
| C11 | CFF 5 V | **Cerámico** | **4,7 nF** | `CAP` `4.7n` | CAP 4700p | 0805 | paralelo a R18 |
| C7 | Desacople HF 5 V | **Cerámico no polarizado** | **100 nF** | `CAP` `100n` ceramic | CAP 100n | cerámico / 0805 | sin polaridad |
| C8 | Filtro 5 V | **Electrolítico polarizado** | **220 µF / 16 V** | `CAP-ELEC` `220u` | CAP polarized | radial | **+** a VCC_5V |

Añade también un **100 nF cerámico** en el pin VIN de U2 y de U3. No uses `2200u` donde pide 100 nF.

### Actuadores (×4 canales iguales)

| Ref | Qué es | Tipo | VALUE | Buscar | Si no está | Encapsulado | Notas |
|---|---|---|---|---|---|---|---|
| Q1…Q4 | MOSFET canal N logic-level | **NMOS / MOSFET-N** | IRLZ44N | `IRLZ44N` | `NMOS` label `IRLZ44N` | **TO-220** (no un BSS138 SMD de señal) | Source a GND. No IRF540 |
| R1, R3, R5, R7 | Gate | **Resistencia** | 100 Ω | `RES` `100` | RES genérica | axial o 0805 | el valor es lo que importa |
| R2, R4, R6, R8 | Pull-down | **Resistencia** | 100 kΩ | `RES` `100k` | RES 100k | axial o 0805 | GPIO a GND |
| D_fly (4×) | Rueda libre | **Diodo rectificador 3 A** | 1N5408 | `1N5408` | `DIODE` 3 A label `1N5408` | **DO-201** axial | No Schottky. Cátodo al VCC de esa carga |
| PUMP1…3 | Bomba | **Motor DC** | 6 V | `MOTOR` | MOTOR | — | Solo en `VCC_6V` |
| VALVE | Válvula | **Inductor / solenoide** | 12 V | `SOLENOID`, `INDUCTOR` | INDUCTOR | — | Solo en `VCC_12V` |

### Sensores y MCU

| Ref | Qué es | Tipo | VALUE | Buscar | Si no está | Encapsulado | Notas |
|---|---|---|---|---|---|---|---|
| U_US | Ultrasonido | **Módulo HC-SR04** | HC-SR04 | `HC-SR04` | conector 4 pines label `HC-SR04` | módulo | VCC = 5 V |
| R9 | Divisor eco serie | **Resistencia** | 10 kΩ | `RES` `10k` | RES | axial/0805 | ECHO → GPIO18 |
| R10 | Divisor eco a GND | **Resistencia** | **20 kΩ** | `RES` `20k` | RES | axial/0805 | no las inviertas |
| U_TEMP | Temperatura | **DS18B20** | DS18B20 | `DS18B20` | 1-WIRE TEMP | **TO-92** | VDD = 3.3 V |
| R11 | Pull-up 1-Wire | **Resistencia** | 4.7 kΩ | `RES` `4.7k` | RES 4k7 | axial/0805 | a **3V3**, no a 5 V |
| U_TURB | Turbidez | Sensor analógico 3 pines | TURB | sensor analog / `HEADER` 3 | Header 3 label `TURB` | módulo | AOUT 0–5 V |
| R13 | Divisor turbidez serie | **Resistencia** | 10 kΩ | `RES` `10k` | RES | axial/0805 | |
| R14 | Divisor a GND | **Resistencia** | **15 kΩ** | `RES` `15k` | RES | axial/0805 | |
| C9 | Filtro ADC | **Cerámico 10 µF** (si no hay, electrolítico 10 µF) | 10 µF / 16 V | `CAP` `10u` ceramic | `CAP-ELEC` 10u **polarizado**: + al nodo GPIO36 | 0805 o radial chico | paralelo a R14 |
| ESP1 | Controlador | **ESP32 DevKit** | ESP32 | `ESP32 DEV KIT` | `ESP32` | DevKit | VIN=`VCC_5V`; pin 5V USB = NC |
| R_EN | Pull-up EN | **Resistencia** | 10 kΩ | `RES` `10k` | — | axial/0805 | Solo si EN flota |

### Terminales de net (no son “componentes de tienda”)

Coloca **TERMINAL** o labels de net: `VCC_12V`, `VCC_6V`, `VCC_5V`, `3V3`, `GND`, y los GPIO.

---

## 0. Proyecto

Pedido docente (A4, 4 secciones): `hardware/proteus/GUIA-A4-ALIMENTACION.md`.  
Nombre: `PROYECTO_PABLO_V2_A4.pdsprj` en `prototipo\`. No pisar el baseline.

1. **File → New Project** → solo esquemático, **A4 apaisado**.
2. Hojas: `ALIMENTACION`, `ACTUADORES`, `SENSORES`, `CONTROL` + hijas `BUCK_6V` / `BUCK_5V`.
3. Un solo net `GND`. Los rieles se unen por nombre: `VCC_12V`, `VCC_6V`, `VCC_5V`.

---

## Parte A — Alimentación (`01-alimentacion.png`)

### A1–A3 (entrada)

Ya correcto si tienes: J1 → FU 5 A → Schottky 1N5822 en serie → TVS 15 V en paralelo → C1 **electrolítico** 2200 µF.

### A4. Buck 6 V — V2.2 discreto (sustituye el módulo de 4 pines)

Pantalla al lado: `hardware/esquematicos/05-lm2596-discreto.png`.  
**Borra** el símbolo `LM2596-UZYK` / caja IN+ IN− OUT+ OUT−. Ese es el módulo. El CI tiene **5 pines**.

1. Pick Devices → `LM2596`. Elige el que muestre pines **VIN, Output/SW, GND, FB, ON/OFF**. Si solo aparece el de 4 pines, busca `LM2576` (mismo dibujo de 5 pines) y pon VALUE `LM2596-ADJ`.
2. Pin 1 VIN → `VCC_12V`. Junto a ese pin: **C2 470 µF/25 V** (+) y un **100 nF cerámico** a GND.
3. Pin 3 GND → `GND`. Pin 5 ON/OFF → **GND** (siempre encendido).
4. Pin 2 SW → **cátodo** de D8 (Schottky 1N5822) y un extremo de **L2 33 µH**. Ánodo de D8 → GND.
5. El otro extremo de L2 → net `VCC_6V`.
6. Pin 4 FB → unión de **R16 3,92 kΩ** (viene de `VCC_6V`) y **R15 1,00 kΩ** (va a GND). **C10 3,3 nF** en paralelo con R16. Nunca conectes FB al pin 2.
7. En `VCC_6V`: **C3 100 nF**, **C4 100 µF (+)**, **C5 470 µF/25 V (+)**.

### A5. Buck 5 V — igual, otro divisor

4. U3: otro `LM2596-ADJ` de 5 pines. VIN=`VCC_12V` con **C6 220 µF/25 V** + 100 nF. ON/OFF y GND a `GND`.
5. SW → D9 Schottky (cátodo al SW) + **L3 33 µH** → `VCC_5V`.
6. FB: **R18 3,09 kΩ** desde `VCC_5V`, **R17 1,00 kΩ** a GND, **C11 4,7 nF** // R18.
7. En `VCC_5V`: **C7 100 nF** + **C8 220 µF/16 V (+)**.

### A7. Bloque jerárquico (caja IN/GND/OUT, cobre discreto)

No uses **Make Device** con encapsulado de 4 pines: eso vuelve a ser el módulo en la PCB.

La caja del esquema es una **hoja hija**. Dentro van CI, L, Schottky y divisor. En ARES salen footprints sueltos.

1. Proyecto chico (opcional): `File → New Project` → `BUCK_LM2596_6V` (solo esquemático). Ahí dibujas y haces ERC. Luego copias la hoja al proyecto original (**Ctrl+C / Ctrl+V** en otra hoja, o importar sheet).
2. En el proyecto original, Design Explorer → clic derecho → **Add Sheet** / hoja hija. Nombre: `BUCK_6V`.
3. Dentro dibuja V2.2 (`05-lm2596-discreto.png`): LM2596-ADJ 5 pines, L 33 µH, catch 1N5822, R15 1,00 kΩ, R16 3,92 kΩ, CFF 3,3 nF, Cin 470 µF+100 nF, Cout 100 nF+100 µF+470 µF. ON/OFF a GND. FB **después** del inductor.
4. En VIN, GND y VOUT de esa hoja coloca **Terminal → Input / Power / Output** (puertos de módulo), nombres `VIN`, `GND`, `VOUT`.
5. En la hoja padre aparece un rectángulo de 3 pines. Cablea como el módulo: `VIN`=`VCC_12V`, `GND`=`GND`, `VOUT`=`VCC_6V`.
6. Copia la hoja a `BUCK_5V`: R2 = **3,09 kΩ**, CFF 4,7 nF, Cin 220 µF, Cout 220 µF. Padre: `VOUT`=`VCC_5V`.

Dibujar primero en un .pdsprj aparte está bien; **importar** = copiar la hoja, no un símbolo de 4 pines de librería.


### A6. Antes de seguir

- Cerámicos: C3, C7, 100 nF en cada VIN, C10, C11. El resto de rieles son electrolíticos.
- Nada de 7806 en bombas. Nada de 1N5408 en el pin SW.

---

## Parte B — Actuadores (`02-actuadores.png`)

Un canal: MOSFET **TO-220** IRLZ44N (o NMOS genérico con ese nombre). Resistencias genéricas 100 Ω y 100 kΩ. Diodo **1N5408** (rectificador, no Schottky).

| Canal | GPIO | MOSFET | 100 Ω | 100 kΩ | 1N5408 | Carga | VCC |
|---|---|---|---|---|---|---|---|
| PUMP1 | GPIO25 | Q1 | R1 | R2 | D_P1 | MOTOR 6 V | `VCC_6V` |
| PUMP2 | GPIO26 | Q2 | R3 | R4 | D_P2 | MOTOR 6 V | `VCC_6V` |
| PUMP3 | GPIO27 | Q3 | R5 | R6 | D_P3 | MOTOR 6 V | `VCC_6V` |
| VALVE | GPIO14 | Q4 | R7 | R8 | D_V | INDUCTOR 12 V | `VCC_12V` |

Cableado de **un** canal:

1. Source → GND.
2. Drain → carga− y **ánodo** del 1N5408.
3. Carga+ y **cátodo** del 1N5408 → VCC de la tabla.
4. Gate → 100 Ω → GPIO.
5. Del GPIO → 100 kΩ → GND.

---

## Parte C — Sensores (`03-sensores.png`)

**HC-SR04:** VCC=`VCC_5V`. TRIG=`GPIO5` (sin pull-down). ECHO → **R9 10 kΩ** → GPIO18, y **R10 20 kΩ** a GND.

**DS18B20:** TO-92. VDD=`3V3`. DQ=`GPIO4`. **R11 4.7 kΩ** entre DQ y 3V3.

**Turbidez:** VCC=`VCC_5V`. AOUT → **R13 10 kΩ** → GPIO36. **R14 15 kΩ** y **C9 10 µF cerámico** (o electro 10 µF con + a GPIO36) a GND.

---

## Parte D — ESP32 DevKit (ya no: usa D-bis)

Si el profesor pide **chip en PCB**, no uses esta parte. Ve a **D-bis**. El DevKit solo sirve de referencia: **desconéctalo o bórralo** para no duplicar `GPIO_36` / `3V3`.

---

## Parte D-bis — ESP32-WROOM-32E en placa (V2.3)

Símbolo: `ESP32-WROOM-32E-N4` (el que ya tienes como U1).  
Datasheet: Espressif WROOM-32E v2.1. Cálculo: `hardware/calculos/esp32-wroom-v2.3.md`.

**Prohibido:** unir `VCC_5V` al pin **3V3** del WROOM. El módulo es 3,0–3,6 V.

En el DevKit, `V5` era **entrada** 5 V al regulador interno; `3.3V` era **salida** de ese regulador (alimentaba el chip **y** el DS18B20). El WROOM no tiene pin de 5 V: el equivalente de `V5` es el **IN del AMS1117**. El net `3V3` alimenta el chip (pin 2) y, del mismo riel, el sensor de temperatura. No son dos 3,3 V distintos.

### 1. GPIO36 (turbidez) — lo que te falta

En el DevKit, `SP` = GPIO36. En el WROOM es el pin **4 `SENSOR_VP`**.

1. El net `GPIO_36` ya sale del divisor 10 k / 15 k + 10 µF.
2. Llévalo al pin **4 SENSOR_VP** de U1.
3. No conectes `SENSOR_VN` (pin 5).
4. Quita el cable `GPIO_36` del DevKit (`SP`) si el DevKit sigue en la hoja.

El resto de GPIOs que ya cableaste coinciden con V2.1:

| Net | Pin WROOM | Función |
|---|---|---|
| GPIO_25 | IO25 (10) | PUMP1 |
| GPIO_26 | IO26 (11) | PUMP2 |
| GPIO_27 | IO27 (12) | PUMP3 |
| GPIO_14 | IO14 (13) | VALVE |
| GPIO_4 | IO4 (26) | DS18B20 |
| GPIO_5 | IO5 (29) | TRIG |
| GPIO_18 | IO18 (30) | ECHO |
| GPIO_36 | **SENSOR_VP (4)** | turbidez ADC |

### 2. Alimentación — el DevKit ya no entrega 3,3 V

Cuando quitas el DevKit, el net `3V3` **no tiene fuente**. Hay que poner un LDO.

1. Pick Devices: `AMS1117`, `LM1117`, `LM1117DT-3.3`. **No** 7833 ni 78L33 (dropout ~2 V; 5 V→3,3 V no regula).
2. Si solo hay REGULATOR de 3 pines: VALUE `AMS1117-3.3`. IN=`VCC_5V`, GND=`GND`, OUT=`3V3`.
3. En IN (`VCC_5V`): electrolítico **10 µF** (+) + cerámico **100 nF**.
4. En OUT (`3V3`): electrolítico o tántalo **22 µF** (+) (el AMS1117 se oscila con cerámico solo) + cerámico **100 nF**.
5. Junto al pin **2 3V3** del WROOM (otra vez, lo más cerca posible): **22 µF** (+) + **100 nF** a GND (Fig. 9 Espressif).
6. Pin 2 del WROOM → net `3V3`. Los GND que ya pusiste (1, 15, 38–47) están bien.
7. DS18B20 VDD y R11 siguen a `3V3`. HC-SR04 y turbidez VCC siguen a **`VCC_5V`**.

Polaridad LDO: IN = 5 V (después del buck), OUT = 3,3 V. El pad/tab del AMS1117 SOT-223 suele ser VOUT: no lo atornilles a GND.

### 3. Para que arranque (hazlo en el mismo bloque)

EN (pin 3) **no puede flotar** (datasheet).

1. **R_EN 10 kΩ**: EN → `3V3`.
2. **C_EN 1 µF** cerámico: EN → GND.
3. Pulsador **RESET** (`BUTTON` / `SWITCH` NA): un pin al **mismo nodo EN** (junto a R14 y C10), el otro a **GND**. En reposo abierto; al pulsar pone EN a 0 V.
4. **R_BOOT 10 kΩ**: IO0 (pin 25) → `3V3` (si IO0 flota, a veces entra en modo descarga).
5. Pulsador **BOOT**: un pin a **IO0**, el otro a **GND**. Para flashear: mantén BOOT, pulsa RESET, suelta RESET, suelta BOOT.
6. Header 4 pines de programación: `3V3`, `GND`, **TXD0 pin 35**, **RXD0 pin 34**. Cruza TX/RX con el USB-UART (TX del módulo → RX del adaptador).
7. IO12: déjalo **sin cable** (strapping; no lo subas a 3,3 V al encender).
8. NC con X roja: déjalos así.

### 4. Antes de ERC

- [ ] DevKit ESP1 borrado o sin nets (si no, dos chips en el mismo GPIO36).
- [ ] `SENSOR_VP` = `GPIO_36`.
- [ ] Pin 3V3 del WROOM **solo** a `3V3`, nunca a `VCC_5V`.
- [ ] U4 sale 3,3 V y alimenta pin 2.
- [ ] EN con 10 kΩ + 1 µF.
- [ ] IO0 con 10 kΩ a 3V3.


---

## Parte E — Guardar

ERC. Save As `PROYECTO_PABLO_V2.pdsprj` en `prototipo\`.

No dibujar ahora: NFC, UPS, shunt, TDS, pH.

---

## Checklist de tipos (rápido)

- [ ] C1, C2, C4, C5, C6, C8 = **electrolíticos** (con +)
- [ ] C3, C7 y los 100 nF de VIN de U2/U3 = **cerámicos 100 nF**
- [ ] C9 = **cerámico 10 µF** (o electro 10 µF si no hay)
- [ ] C10/C11 = **cerámicos nF** (CFF), no electrolíticos
- [ ] Drev = **Schottky** en serie en el 12 V
- [ ] D8/D9 catch = **Schottky** en el nodo SW (no 1N5408)
- [ ] TVS = **15 V en paralelo** (ya 1SMB15AT3)
- [ ] Flyback de bombas = **1N5408**, no el catch del buck
- [ ] U2/U3 = **5 pines**, no caja 4 pines
- [ ] L2/L3 = **33 µH de potencia**, no inductor de señal
- [ ] Q = **IRLZ44N / NMOS TO-220**, no MOSFET de señal SMD
- [ ] Resistencias = `RES` genéricas del valor pedido (SMD o axial da igual en el esquema)
