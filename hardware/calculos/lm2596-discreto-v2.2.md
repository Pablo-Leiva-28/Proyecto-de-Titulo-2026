# Cálculo: LM2596 discreto en placa (V2.2)

Requisito: rieles **6,00 V** (bombas, ≤ 2,0 A útiles) y **5,00 V** (VIN ESP32 + sensores, ≤ 0,60 A) desde `VCC_12V`, **sin** módulo de 4 pines. El CI, el inductor, el Schottky de conmutación y el divisor de realimentación viven en el mismo esquema / PCB.

Hipótesis: Vin nominal 12 V DC regulada (tras Drev ≈ 11,6 V). f_sw = 150 kHz. Fuente: TI **LM2596** datasheet **SNVS124G** (marzo 2023). No se copian “typical” de blogs ni de módulos azules genéricos.

## Qué cambia respecto de V2.1

| V2.1 (módulo) | V2.2 (integrado) |
|---|---|
| Caja 4 pines IN+/IN−/OUT+/OUT− | `LM2596T-ADJ` 5 pines + L + Schottky + R1/R2 |
| Trimpot del módulo | Divisor 1 % fijo |
| L y diodo **dentro** del módulo (no duplicar) | L y diodo **dibujados**; el 1N5408 de las bombas **no** es este diodo |

El resto del nodo (entrada 12 V, actuadores, sensores, ESP32) **no cambia**.

## CI y pines (TO-220, vista frontal, tab atrás)

| Pin | Nombre | Función | Cableado nuestro |
|---|---|---|---|
| 1 | VIN | Alimentación del switch | `VCC_12V` + Cin local |
| 2 | Output (SW) | Nodo de conmutación | cátodo del Schottky **y** un extremo del inductor |
| 3 | GND | Masa | `GND` (tab del TO-220 = GND) |
| 4 | Feedback | Realimentación | tap R1/R2 (después del inductor, **nunca** en el pin 2) |
| 5 | ON/OFF | Apagado si > ~1,3 V | **a GND** (siempre ON). También puede flotar; GND es más seguro |

No existe LM2596 fijo a 6 V. Los fijos de fábrica son 3,3 / 5,0 / 12 V y ADJ. Los dos convertidores usan **ADJ** (un solo MPN). Alternativa válida para el riel 5 V: `LM2596T-5.0` con FB unido a `VCC_5V` y sin divisor — no dibujada para no mezclar dos símbolos.

## Ecuación de salida (ADJ)

\[
V_{\mathrm{OUT}} = V_{\mathrm{REF}}\left(1+\frac{R_2}{R_1}\right),\quad V_{\mathrm{REF}}=1{,}23\,\mathrm{V}
\]

\(R_1\) entre FB y GND (240 Ω … 1,5 kΩ). \(R_2\) entre VOUT y FB. Metal-film **1 %**. TI: \(R_1\) típ. 1 kΩ.

| Riel | \(R_1\) | \(R_2\) | \(V_{\mathrm{OUT}}\) calculada |
|---|---|---|---|
| 6,00 V | 1,00 kΩ | 3,92 kΩ | 1,23 × (1 + 3,92) = **6,05 V** |
| 5,00 V | 1,00 kΩ | 3,09 kΩ | 1,23 × (1 + 3,09) = **5,03 V** |

Margen vs ±4 % de línea/carga del ADJ: cabe. No usar 5 % si se puede evitar (el 5 V alimenta el AMS1117 del DevKit).

## Inductor

E × T (ec. 8 del datasheet), \(V_{\mathrm{SAT}}=1{,}16\,\mathrm{V}\), \(V_D=0{,}5\,\mathrm{V}\), \(V_{\mathrm{IN}}=12\,\mathrm{V}\):

- 6 V: ≈ **18,5 V·µs**
- 5 V: ≈ **18,9 V·µs**

A 3 A y ~34 V·µs TI elige 47 µH (L39). Nuestras cargas son 2,0 A y 0,60 A a ~19 V·µs: **33 µH** con \(I_{\mathrm{sat}}\ge 3{,}5\,\mathrm{A}\) (código L40, p. ej. Coilcraft DO5022P-333 o equivalente THT 33 µH / 4 A). El 5 V irá en discontinuo a carga ligera; TI lo admite.

Prohibido: inductor de señal (100 mA) o núcleo abierto pegado a la pista de FB (EMI → oscilación). Preferir toroide o bobina apantallada.

## Diodo de rueda libre del buck (catch)

No es el 1N5408 de las bombas. TI: Schottky o ultra-rápido; **1N5400/1N400x demasiado lentos**.

- \(I_D \ge 1{,}3\,I_{\mathrm{load}}\) → 6 V: ≥ 2,6 A; 5 V: ≥ 0,8 A
- \(V_R \ge 1{,}25\,V_{\mathrm{IN,max}}\) → ≥ ~15 V; usamos **40 V**
- Cortocircuito de salida: el diodo ve el current-limit del CI (~3 A). Preferible **1N5825 (5 A / 40 V)** en el riel 6 V. **1N5822 (3 A / 40 V)** vale en 5 V y es aceptable en 6 V si no se ensaya cortocircuito largo.

Cátodo → pin 2 (SW). Ánodo → GND. Lo más cerca posible del CI.

## Condensadores

| Ref | Dónde | Valor | Por qué (SNVS124G) |
|---|---|---|---|
| C2 | VIN U2 (6 V) | **470 µF / 25 V** electro low-ESR | Cin; \(I_{\mathrm{RMS}}\gtrsim I_{\mathrm{load}}/2\); \(V_{\mathrm{rat}}\approx 1{,}5 V_{\mathrm{IN}}\) → 25 V. El 100 µF de V2.1 queda corto a 2 A |
| C6 | VIN U3 (5 V) | **220 µF / 25 V** electro (o 470 µF mismo lote que C2) | 0,60 A → I_RMS ~ 0,3 A |
| C_hf IN | VIN de cada CI | **100 nF** cerámico | desacople HF; no sustituye al electro |
| C4+C5 | `VCC_6V` | 100 µF + **470 µF / 25 V** | Tabla 9-6 a 6 V: 470 µF/25 V. Suma < 820 µF (máx. TI) |
| C8 | `VCC_5V` | **220 µF / 16 V** (sube desde 100 µF) | Cout 82–820 µF; 100 µF es el borde bajo |
| C3, C7 | salidas | 100 nF cerámico | se mantienen |
| C_FF6 | paralelo a R2 del 6 V | **3,3 nF** C0G/X7R | Tabla 9-6, fila 6 V. No Z5U |
| C_FF5 | paralelo a R2 del 5 V | **4,7 nF** C0G/X7R | interpolación 4 V (10 nF) y 6 V (3,3 nF); `PENDIENTE_VERIFICACION` en banco si hay ring |

No Cout de solo cerámico de ESR ~0 (puede oscilar el lazo). No Cout > 820 µF.

## Térmico

Pérdida bruta \(\approx (1-\eta)P_{\mathrm{out}}\). η diseño 0,80 (igual V2.1, no es garantía):

- 6 V × 2 A = 12 W → **~2,4 W** en U2 → TO-220 **con disipador** (RθJA ~50 °C/W sin disipador → ΔT ~120 K, no sirve)
- 5 V × 0,6 A = 3 W → **~0,6 W** en U3 → disipador pequeño o cobre; medir temperatura de encapsulado

## Layout (cuando haya PCB; en protoboard no)

El lazo SW–Schottky–GND–Cin debe ser **el más corto**. FB lejos del inductor abierto. Esto **no se prototipa bien en protoboard**: pistas largas = ring y disparos de EMI al ADC. V2.2 es para **esquema + PCB** (o placa perforada soldada con pistas cortas). En protoboard el módulo V2.1 sigue siendo la vía de banco.

## Polaridad (ánodo / cátodo) en el buck

| Pieza | Ánodo | Cátodo |
|---|---|---|
| Catch Schottky | GND | pin 2 (SW) |
| Electrolíticos Cin/Cout | VCC de ese riel | GND |

El inductor no tiene polaridad.

## Qué medir (pass/fail)

1. Sin bombas: `VCC_6V` = 6,05 V ± 0,24 V (±4 %). `VCC_5V` = 5,03 V ± 0,20 V.
2. Dos bombas ON: `VCC_6V` no baja de 5,7 V; encapsulado U2 < 90 °C con disipador.
3. ESP32 arranca por VIN (USB desconectado).
4. Osciloscopio en Cout: ripple < ~2 % (≈ 120 mVpp @ 6 V) con punta corta a GND del Cout.

MPN exacto del inductor y ESR de los electrolíticos de tienda local = `PENDIENTE_VERIFICACION`.
