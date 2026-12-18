# Guía A4 — alimentación con piezas reales (paso a paso)

Proyecto: `PROYECTO_PABLO_V2_A4.pdsprj` en `prototipo\`. **No** pisar el baseline.  
Hoja: **A4 apaisado**, nombre `ALIMENTACION`. Un solo net `GND`.

No hay caja-módulo en el padre. El LM2596 se dibuja **aquí**, con el CI TO-220, la bobina, el Schottky y el divisor. Cada pieza debe tener **encapsulado de PCB** (orificios), no un símbolo solo de simulación.

Números ya auditados (I pico 12 V ≈ 2,4 A; F1 5 A T; C1 25 V; TVS 15 V). No inventar otros.

---

## Qué es “real” vs “simulado” en Pick Devices

| Usar | Rechazar |
|---|---|
| Tiene **Package / PCB** (TO-220, DO-201, radial, bornas, SMA) | Solo simulación: `GENERATOR`, `DC VOLTMETER`, `ANIMATE`, lámpara, motor de demo |
| Nombre de pieza vendible (`1N5822`, `LM2596T-ADJ`, `SMAJ15A`) | Caja de 4 pines `IN+` `OUT+` / `LM2596-UZYK` |
| Electrolítico con **+** y tensión **≥** la pedida | Cerámico 0805 donde va un electro de 2200 µF |
| Schottky o TVS según la función | 1N400x / 1N5408 en el 12 V; `P6KE68A`; 78xx |
| Sponsored de SnapEDA **solo** si el tipo y el encapsulado coinciden | USB, ferrite bead, pulsador 120 V, ESD, “module” genérico |

En cada captura mira: **VALUE**, **categoría** (Schottky ≠ TVS ≠ Zener 68 V) y **Package**. Si no hay Package, no sirve para PCB.

---

## Orden (no saltes)

| Paso | Qué entra | Aún no |
|---|---|---|
| **1** | Borna 12 V, fusible 5 A T, Schottky de polaridad, TVS 15 V, 2200 µF/25 V | bucks |
| **2** | LM2596T-ADJ 6 V + L + catch + divisor + Cin/Cout | el de 5 V |
| **3** | Copia 5 V (otros R y C) | AMS1117 |
| **4** | Rótulos `VCC_12V` `VCC_6V` `VCC_5V` `GND` | actuadores |

Ahora solo el **paso 1**. Mándame captura de Pick Devices **antes** de cablear.

---

## Paso 1 — entrada 12 V (protección)

Cadena (izquierda → derecha):

```
Borna +  →  fusible 5 A T  →  ánodo Schottky  →  cátodo = VCC_12V
Borna −  →  GND
En VCC_12V a GND:  TVS 15 V  +  electrolítico 2200 µF / 25 V
```

Pico de diseño ≈ **2,4 A** en 12 V (2 bombas + válvula + riel 5 V). Fuente de banco: **12 V DC regulada**, no 14,4 V de auto.

### 1a. Borna — busca `TERMINAL`, `TBLOCK`, `CONNECTOR`

| Debe | Rechaza |
|---|---|
| 2 pines, tornillo / bornas | Header fino de 2,54 mm como única entrada de 12 V |
| Corriente **≥ 5 A** (mejor 10 A) | Conector de señal / USB / jack 3,5 mm |
| Package de PCB (5,08 mm típ.) | Símbolo sin huella |

Pin +: al fusible. Pin −: **GND**.

### 1b. Fusible — busca `FUSE`

| Debe | Rechaza |
|---|---|
| **5 A** y **T** (slow / time-lag) si el VALUE lo permite | **10 A** (baseline viejo: no protege el buck) |
| Portafusible THT o fusible con Package | Fusible “virtual” sin encapsulado |
| En **serie** en el + | En el GND o en paralelo |

Este nodo es **acuático**: 5 A T. El ambiental usa 3 A T; no lo copies aquí.

### 1c. Schottky de polaridad (Drev) — busca `SCHOTTKY` `1N5822` `SS54`

Va **en serie**. Si inviertes la fuente, bloquea. No es el diodo de dentro del buck (ese va después).

| Debe | Rechaza |
|---|---|
| Schottky **≥ 3 A**, **≥ 40 V** | `1N4007` (1 A, lento), `1N5408` (rectificador, no Schottky) |
| `1N5822` (3 A/40 V, DO-201) o `SS54` (5 A/40 V, SMA) | Zener, TVS, LED |
| Ánodo ← fusible; cátodo (franja) → `VCC_12V` | Al revés (no hay 12 V en el riel) |

`1N5822` cubre 2,4 A. Si aparece `1N5825` (5 A/40 V), también vale y deja más margen.

### 1d. TVS — busca `TVS` `SMAJ15` `1SMB15` `P6KE15`

Va **en paralelo** entre `VCC_12V` y GND. No va en serie.

| Debe | Rechaza |
|---|---|
| **15 V** de trabajo: `SMAJ15A`, `1SMB15AT3`, `P6KE15A` | **`P6KE68A`** (68 V: el transitorio mata el LM2596 antes) |
| Símbolo TVS (puntas enfrentadas) o bidireccional 15 V | Schottky; Zener 5,1 V / 12 V “de señal” |
| Cátodo → `VCC_12V`, ánodo → GND (unidireccional) | Polaridad invertida |

Si no hay TVS 15 V: Zener de **potencia 15 V** (no 0,5 W de señal) es plan B. Anótalo. No uses 68 V.

### 1e. Bulk — busca `CAP-ELEC` `2200u`

| Debe | Rechaza |
|---|---|
| Electrolítico (símbolo con **+**) **2200 µF** | Cerámico, 100 nF, 470 µF “por ahora” |
| Tensión **25 V** (no 16 V: el 12 V + rizado se come el margen) | 10 V / 16 V |
| Radial THT grande | 0805 / 1206 (no es ese condensador) |
| **+** a `VCC_12V`, **−** (raya) a GND | Al revés (revienta) |

---

## Cómo mandar la captura

Una búsqueda por vez, en este orden:

1. Borna 2 pines  
2. Fusible  
3. Schottky (`1N5822` / `SS54`)  
4. TVS (`SMAJ15` / `P6KE15`)  
5. Electrolítico `2200u`

En la foto debe verse la **lista de Pick Devices** (nombre, VALUE, Package si sale). Yo marco cuál clic y cuál no. **No coloques** hasta que te diga el de esa lista.

Cuando el paso 1 esté cableado y ERC limpio, pasamos al LM2596T-ADJ de **6 V** (TO-220 5 pines, bobina 33 µH ≥ 3,5 A). Ahí otra vez: captura → elijo → cableas.

---

## Paso 2 — buck 6 V (reemplaza el módulo)

Se dibuja **en la misma hoja** `ALIMENTACION`, a la derecha de `VCC_12V`. No hay rectángulo de 3 pines. Es el circuito que ya validamos, con piezas que tengan Package.

VIN del CI = el nudo **`VCC_12V`** que ya tienes. VOUT = nudo nuevo **`VCC_6V`**.

### Piezas (6 V) — busca y espera captura

| Buscar | VALUE / Package | Cuántos | Rechaza |
|---|---|---|---|
| `LM2596` | **LM2596T-ADJ**, 5 pines, **TO-220** | 1 | `IN+`/`OUT+`, `LM2596S-12`, 78xx |
| `INDUCTOR` `33u` | **33 µH**, THT, **I ≥ 3,5 A** | 1 | 1210/1812, ferrite bead, DRC en mH |
| `1N5822` | el mismo **DO-201AD** del paso 1 | 1 extra | 1N5408, 1N4007 |
| `CAP-ELEC` `470u` | **470 µF / 25 V** radial | **2** | 16 V; 220 µF (eso es del 5 V) |
| `CAP-ELEC` `100u` | **100 µF** / ≥ 16 V radial | 1 | — |
| `CAP` `100n` | **100 nF** cerámico (0805 o THT) | **2** | electrolítico 100 nF |
| `CAP` `3.3n` / `3n3` | **3,3 nF** cerámico | 1 | 3,3 µF |
| `RES` `1k` | **1,0 kΩ** (1 % si sale) | 1 | 1 MΩ |
| `RES` `3.92k` | **3,92 kΩ** 1 % | 1 | 3,9 kΩ 5 % si hay 3,92 k |

Pines del CI (usa el **texto** del símbolo): **VIN**, **OUTPUT**, **GND**, **FEEDBACK**, **ON-OFF**.

### Cableado 6 V (valores, no nombres míos)

1. **ON-OFF** → **GND**. **GND** del CI → el mismo **GND**.
2. **VIN** del CI → `VCC_12V`. Junto a ese pin: **470 µF / 25 V** (+ a VIN) y **100 nF** a GND.
3. **1N5822**: ánodo a GND, cátodo (franja) a **OUTPUT**.
4. **33 µH**: un extremo a **OUTPUT**, el otro es **`VCC_6V`**.
5. En `VCC_6V` a GND: **100 nF** + **100 µF** (+) + el **segundo 470 µF / 25 V** (+).
6. **3,92 kΩ**: `VCC_6V` → **FEEDBACK**. **1,0 kΩ**: FEEDBACK → GND. **3,3 nF** // a la 3,92 kΩ.
7. Rótulo **`VCC_6V`** en la salida (después de la bobina).

FEEDBACK no va a OUTPUT. El 6,05 V aparece **después** de la 33 µH.

### Unir al paso 1 (un solo circuito, sin módulo)

En la misma hoja `ALIMENTACION`, a la derecha de la cadena borna → fusible → 1N5822 → TVS → 2200 µF:

1. **Borra** el rectángulo `LM2596-UZYK` (`IN+` / `IN−` / `OUT+` / `OUT−`).
2. **Borra** los condensadores que colgaban de ese módulo (el 100 µF de entrada y el 100 nF + 100 µF + 470 µF de salida). Ya están dentro del discreto. Si los dejas, Cout supera ~820 µF (límite TI).
3. Doble clic en el círculo **VIN** del discreto → Name = **`VCC_12V`** (el mismo del cátodo del 1N5822 de polaridad). Type **INPUT** o DEFAULT.
4. Doble clic en **VOUT** → Name = **`VCC_6V`**. Type **OUTPUT**.
5. **GND** se queda `GND`. **FB** se queda DEFAULT (no lo nombres como riel).
6. No hace falta un cable largo: Proteus une todos los nudos con el mismo nombre.

Queda: `VCC_12V` alimenta el pin VIN del LM2596T-ADJ; `VCC_6V` sale después de la bobina hacia las bombas.

Orden de capturas: primero el CI, después la bobina, después el resto (el 1N5822 ya lo tienes en librería).

---

## Paso 3 — buck 5 V (copia, no otro módulo)

Duplica el bloque de 6 V en la misma hoja. VIN sigue en `VCC_12V`. Cambia solo:

| En 6 V | En 5 V |
|---|---|
| **3,92 kΩ** | **3,09 kΩ** |
| **3,3 nF** | **4,7 nF** |
| Cin electro **470 µF** | **220 µF / 25 V** (o el mismo 470 µF) |
| VOUT: 100 nF + 100 µF + 470 µF | **100 nF + 220 µF / 16 V** (sin 100 µF ni 470 µF) |
| rótulo `VCC_6V` | rótulo **`VCC_5V`** |

El CI, la **33 µH**, el **1N5822** y la **1,0 kΩ** se quedan iguales.

El AMS1117-3.3 no va aquí: sale de `VCC_5V` en la hoja **CONTROL**.
