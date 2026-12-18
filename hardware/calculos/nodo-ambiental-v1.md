# Cálculo y cierre — nodo ambiental AMB-V1

Fecha: 2026-08-24  
Objetivo: un circuito teóricamente coherente (alimentación, I²C 3,3 V, drivers) **antes** de dibujar Proteus.  
Baseline acuático (`PROYECTO_PABLO_BASELINE.pdsprj`) **no se edita**. Cobre ambiental = revisión **nueva**.  
Spec: `prototipo/docs/NODO_AMBIENTAL.md` (TECH-004).  
Números de datasheet (no de tutorial). Enlaces: `hardware/datasheets/README.md`.

## Restricciones de diseño (si se violan, el circuito deja de ser correcto)

1. Fuente **12 V DC regulada**. No cargador de auto 14,4 V.
2. **No hay riel de 6 V.** Los actuadores van a 12 V. El único buck es **5,00 V**.
3. Sensores en **VCC_SENS_3V3** (LDO dedicado). **Prohibido** alimentar el SCD41 desde el 3V3 del DevKit (Wi-Fi).
4. Pull-ups I²C a **3,3 V del riel de sensores**, nunca a 5 V.
5. BME280 y BME680 **no** en el mismo bus a la misma dirección (ambos 0x76/0x77). Plan: SHT30 + BME680, o BME280 **en vez de** SHT30.
6. GPIO de actuadores en **ON/OFF**, no PWM (1N5408 es lento).
7. Máximo **2 actuadores ON** a la vez (ventilador + extractor, o uno + PTC).
8. Ventiladores **12 V**, \(I_{\mathrm{nom}} \le 0{,}50\,\mathrm{A}\) cada uno hasta medir la etiqueta.
9. No 78xx, no relé, no 220 V, no TVS 68 V.

## Fuentes de datasheet usadas

| Parte | Documento | Qué se tomó |
|---|---|---|
| SHT30-DIS | Sensirion *Datasheet SHT3x-DIS* v7 (2022-12) | VDD 2,15–5,5 V; ±0,2 °C / ±2 %HR típ.; ADDR 0x44/0x45; 100 nF; Rp ej. 10 kΩ; diodos ESD a VDD; IDD med. 0,60 mA típ. / 1,5 mA máx. |
| SCD41 | Sensirion *SCD4x Datasheet* v1.7 (2025-04) | VDD 2,4–5,5 V; I pico 205 mA @ 3,3 V; I media 15 mA típ. / 18 mA máx. (periódico); ripple **30 mVpp**; VIH 0,65×VDD; addr **0x62**; LDO separado **recomendado**; ASC ON por defecto; SCL ≤ 400 kHz |
| BME280 (plan B) | Bosch BST-BME280-DS002 | VDD 1,71–**3,6 V** (nunca 5 V); addr 0x76/0x77 |
| BME680 (P2) | Bosch BST-BME680-DS001 | VDD 1,71–**3,6 V**; addr 0x76 (SDO=GND) / 0x77 (SDO=VDDIO); gas hasta ~12 mA |
| BH1750FVI (P2) | ROHM BH1750FVI | VCC 2,4–**3,6 V**; addr 0x23 (ADDR=L) / 0x5C (ADDR=H); Icc 190 µA máx. |
| IRLZ44N | Infineon / IR | VGS(th) 1,0–2,0 V; RDS(on) **garantizado a VGS=4 V y 5 V, no a 3,3 V** |
| LM2596 | TI SNVS124G | Vin 4,5–40 V; Iout 3 A; Cout típ. 82–820 µF; no Cout > 820 µF |
| SMAJ15A | Littelfuse (familia SMAJ) | VRWM 15 V; Vclamp típ. < 25 V ≪ 40 V Vin máx. LM2596 |

MPN exacto del **módulo** comprado (breakout con LDO propio o no) = `PENDIENTE_VERIFICACION` al recibir. Este cálculo asume chip/módulo **sin** LDO interno, peor caso.

---

## 1. Por qué un LDO 3,3 V dedicado (no el 3V3 del DevKit)

El SCD41 (Table 4, v1.7):

- Pico: **175 mA típ. / 205 mA máx.** a VDD = 3,3 V.
- Ripple de alimentación **sin la carga del sensor**: **≤ 30 mVpp**.
- Texto Sensirion: *“Operating the sensor with a separate LDO is recommended.”*

Si el SCD41 comparte el AMS1117 del DevKit con el radio Wi-Fi del ESP32, el TX (cientos de mA) mueve el 3,3 V más de 30 mV. Eso viola el datasheet.

Tampoco se alimenta el SCD41 a **5 V** en este cobre:

\[
V_{\mathrm{IH,min}} = 0{,}65 \times 5{,}0 = 3{,}25\,\mathrm{V}
\]

El HIGH I²C del ESP32 es ~3,3 V: margen **50 mV**. Inaceptable. A 3,3 V:

\[
V_{\mathrm{IH,min}} = 0{,}65 \times 3{,}3 = 2{,}15\,\mathrm{V}
\]

El ESP32 cumple con holgura.

**U4 = AMS1117-3.3** (o módulo equivalente) desde VCC_5V → VCC_SENS_3V3.  
Iout necesaria ≥ 205 mA (SCD41) + 12 mA (BME680 gas) + 1,5 mA (SHT30) + 0,2 mA (BH1750) ≈ **220 mA**. AMS1117 está especificado a 800 mA o 1 A según fabricante; derating ~28 %.

Disipación U4, peor caso continuo (I media SCD41 18 mA + extras despreciables, no el pico):

\[
P = (5{,}0-3{,}3)\times 0{,}220 = 0{,}37\,\mathrm{W}
\]

(en el pico de 205 mA durante la medida). Encapsulado SOT-223 con cobre: aceptable. **Medir temperatura de U4 en banco** (`PENDIENTE_VERIFICACION`).

Si el módulo SCD41 **ya trae LDO**, no apilar otro 3,3 V encima de 3,3 V: alimentar el VIN del módulo según su ficha (`PENDIENTE` del lote). El riel VCC_SENS_3V3 sigue existiendo para SHT30 / BME / BH1750 / pull-ups.

### Condensadores SCD41

Pico 205 mA. Para no caer 30 mV en 1 ms (orden de magnitud del pulso de IR):

\[
C \ge \frac{I\,\Delta t}{\Delta V} = \frac{0{,}205 \times 0{,}001}{0{,}030} \approx 6{,}8\,\mu\mathrm{F}
\]

**C13 = 10 µF cerámico + C14 = 100 nF** pegados a VDD del SCD41.  
Salida U4: **C11 = 22 µF** (AMS1117 exige Cout estable; no cerámico solo) + **C12 = 100 nF**.  
SHT30: **C15 = 100 nF** junto a VDD (datasheet §3.1).

---

## 2. Presupuesto 12 V

η buck 5 V ≈ 0,80 (módulo LM2596 típico, no garantía).

| Carga | Condición de diseño | I en su riel | I referida a 12 V |
|---|---|---|---|
| FAN1 12 V × 0,50 A | P0, I máx. de diseño (etiqueta no medida) | 0,50 A | 0,50 A |
| FAN2 12 V × 0,50 A | P1, solo si 2.º actuador ON | 0,50 A | 0,50 A |
| PTC 12 V | P2; **no** junto a 2 ventiladores | ≤ 1,0 A `PENDIENTE` | — |
| Riel 5 V | ESP32 0,35 A + U4 0,22 A = 0,57 A | 0,57 A @ 5 V | \(0{,}57\times 5/(12\times 0{,}80)=0{,}30\,\mathrm{A}\) |
| **Pico permitido** | 2 ventiladores + lógica | | **≈ 1,30 A** |
| Pico si 1 FAN + PTC 1 A | | | **≈ 1,80 A** |

Corriente de ventilador de diseño 0,50 A/ud: cubre 80 mm típicos 0,08–0,30 A (Evercool EC8015, NTE 77-8015D12) y 120 mm de banco hasta ~0,5 A. **No es la corriente del lote.** Al recibir: leer etiqueta → si I_nom > 0,50 A, no conectar dos en paralelo al presupuesto de F1.

Inrush de ventilador DC: 2–3× In durante < 1 s. Dos ventiladores: hasta ~3 A breve. Fusible **lento (T)**.

### Fusible F1

| Candidato | Contra 1,30 A continuo | Contra inrush ~3 A | Veredicto |
|---|---|---|---|
| 2 A T | holgura 1,5×; puede abrir con 2 fans al arrancar | justo | no |
| **3 A T** | holgura 2,3× | típ. aguanta inrush T | **AMB-V1** |
| 5 A T (acuático) | sobrado; no protege el cable del nodo chico | — | no copiar |

**F1 = 3 A T.** No 5 A del acuático (bombas). No 10 A del baseline Proteus.

LM2596 5 V: 0,57 A / 3 A = **19 %**. Holgado.

---

## 3. MOSFET IRLZ44N a 3,3 V (mismo que acuático)

Ig pico = 3,3 V / 100 Ω = **33 mA** (pulso de carga de Ciss; GPIO OK).  
Rpd 100 kΩ: en reset el MOSFET queda OFF.

RDS(on) del datasheet: 0,022 Ω @ 10 V; 0,025 Ω @ 5 V; 0,035 Ω @ **4,0 V**. **No hay cifra a 3,3 V.** Misma salvedad que V2.1.

Con Id ≤ 0,50 A, aunque RDS efectiva fuera 0,10 Ω (peor que el dato a 4 V):

\[
P = I^{2}R = 0{,}25 \times 0{,}10 = 25\,\mathrm{mW}
\]

Encapsulado frío. Criterio de banco (igual que acuático): **VDS(on) < 0,15 V** con ventilador ON. Si no, IRLB8721 u otro NMOS con RDS especificado a 2,5–4,5 V.

Flyback **1N5408** (3 A): cátodo a VCC_12V, ánodo a drain. Válido para ON/OFF. **PWM prohibido** en AMB-V1 (trr del 1N5408 ~2 µs).

---

## 4. Bus I²C 3,3 V

### Mapa de direcciones (7 bit)

| Dispositivo | Dirección | Cómo se fija | Conflicto |
|---|---|---|---|
| SHT30 | **0x44** (default) | ADDR a GND; no flotar | 0x45 si ADDR=VDD |
| SCD41 | **0x62** | fija | ninguno en este BOM |
| BME680 | **0x76** | SDO a GND (no flotar) | **0x76/0x77 = BME280** |
| BH1750 | **0x23** | ADDR a GND | 0x5C si ADDR=VCC |
| BME280 (plan B) | 0x76 | SDO a GND | no montar junto a BME680 sin cambiar SDO |

Población prevista HIPI02: SHT30 + SCD41 + (opcional) BME680 + (opcional) BH1750. **Sin colisión.**

Al comprar: `i2cscan` y anotar addr real del lote (`PENDIENTE_VERIFICACION`: algunos breakout traen pull-up en ADDR).

### Niveles

SHT30: VIH = 0,7×VDD = 2,31 V @ 3,3 V. ESP32 HIGH ~3,3 V cumple.  
SHT30 SDA/SCL tienen **diodos a VDD**: pull-up a 5 V con VDD=3,3 V **polariza el diodo** y puede destruir el chip. Pull-ups **solo** a VCC_SENS_3V3.

SCD41: VIL = 0,3×VDD = 0,99 V; VOL GPIO ESP32 típ. < 0,4 V. Cumple.

BH1750 y BME680: VDD máx. **3,6 V**. 5 V los mata. Van al LDO 3,3 V.

### Pull-ups (NXP UM10204 + Sensirion Rp ej. 10 kΩ)

Bus ~4 esclavos, 100 kHz (Standard-mode; SCD41 admite hasta 400 kHz).  
IOL = 3 mA, VOL = 0,4 V, VDD = 3,3 V:

\[
R_{p,\min} = \frac{3{,}3-0{,}4}{0{,}003} \approx 967\,\Omega
\]

Cb estimada 50–150 pF (cables Dupont). Para tr ≤ 1 µs @ 100 kHz:

\[
R_{p,\max} \approx \frac{1\,\mu\mathrm{s}}{0{,}847 \times C_b} \quad (C_b=100\,\mathrm{pF} \Rightarrow R_{p,\max}\approx 12\,\mathrm{k}\Omega)
\]

**Rpu = 4,7 kΩ** a VCC_SENS_3V3 (SDA y SCL): centro de la ventana. TECH-004 ya lo pedía.

Si **cada** módulo trae 10 kΩ onboard, 4 en paralelo + 4,7 kΩ ≈ 1,5 kΩ equivalente: sigue > 967 Ω. Si el scan es inestable o los flancos muy lentos: quitar pull-ups de módulos o dejar solo el par externo. Anotar en banco.

Velocidad firmware: **100 kHz** de entrada (no 400 kHz hasta ver el lote).

---

## 5. Entrada 12 V (misma familia que V2.1, valores distintos)

| Ref | Valor | Motivo |
|---|---|---|
| F1 | **3 A T** | §2 |
| Drev | SS54 (o 1N5822) | polaridad inversa; Vf≈0,4 V → ~11,6 V en VCC_12V; Vin mín. LM2596 4,5 V cumple |
| C1 | 2200 µF / **25 V** | bulk; no 16 V |
| D1 | **SMAJ15A** | VRWM 15 V > 12×1,1; Vclamp ≪ 40 V. P6KE68A prohibido |
| LM3 | LM2596 → **5,00 V** | VIN DevKit; ajustar con tester sin carga de ventilador |
| C6 | 100 µF / 25 V | Cin módulo |
| C7, C8 | 100 nF + 100 µF / 16 V | Cout; 100 µF está en el rango TI 82–820 µF |

No segundo LM2596 de 6 V.

ESP32: VIN = VCC_5V. Pin **5 V USB = NC** (evita backfeed). 3V3 del DevKit **no** alimenta el bus de sensores.

---

## 6. Pinout propuesto (no congelado)

Hasta silkscreen del DevKit del lote + ERC: **PENDIENTE_VERIFICACION**.

No usar GPIO0 / GPIO2 / GPIO12 / GPIO15 como salidas de actuador (strapping). GPIO5 tampoco (strapping, y en acuático era TRIG).

| Función | GPIO propuesto | Nota |
|---|---|---|
| I²C SDA | **21** | default Arduino-ESP32 DevKitC |
| I²C SCL | **22** | idem |
| FAN1 ventilación | **25** | misma familia que PUMP1 acuático |
| FAN2 extracción | **26** | P1 |
| HEAT PTC | **27** | P2; no montar Q3 si no hay PTC |
| EN | interno DevKit | R_EN 10 kΩ solo si el modelo no la trae |

---

## 7. Firmware eléctrico (no umbrales °C)

No inventar consignas. Sí imponer lo que el datasheet exige:

1. SCD41: **ASC OFF** en recinto cerrado: comando `set_automatic_self_calibration_enabled` **0x2416**, word = 0, luego `persist_settings`. Calibrar FRC a aire libre. (TECH-004 ya lo marcaba; el código hex sale del DS v1.7 §3.8.2.)
2. CRC de cada word SCD41; NACK/timeout → módulo ERROR.
3. SHT30: CRC; ADDR no flotar; heater OFF salvo ensayo de plausibilidad.
4. Arranque: actuadores **OFF** hasta primera lectura P0 válida.
5. Wi-Fi caído: lazo local sigue.

Umbrales T/HR/ppm: `PENDIENTE_VERIFICACION` (PDF Shamshiri + banco).

---

## 8. PENDIENTE_VERIFICACION (no inventado)

- Corriente de etiqueta de cada ventilador y del PTC
- Si el breakout SCD41/SHT30 ya trae LDO y pull-ups
- Addr I²C real del lote
- VDS(on) IRLZ44N a 3,3 V con el ventilador real
- Ripple en VDD del SCD41 (< 30 mVpp) con Wi-Fi TX
- Temperatura de U4
- Modelo Proteus del DevKit (VIN, 3V3)

## Veredicto

**AMB-V1 es teóricamente correcto** si se respetan las restricciones 1–9 y se usa el LDO de sensores.  
No es freeze de título: faltan AE-AMB-01… en banco y el `.pdsprj` nuevo.  
NFC, UPS y segundo nodo **no** están en este cobre.
