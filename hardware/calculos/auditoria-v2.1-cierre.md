# Auditoría de cierre — nodo acuático V2.1

Fecha: 2026-08-21  
Objetivo: un solo circuito, sin contradicciones entre BOM, esquema IEC e instructivo Proteus.  
Baseline Proteus (`PROYECTO_PABLO_BASELINE.pdsprj`) **no se edita**.

## Contradicciones que había (y cómo se cierran)

| Ítem | Baseline | IEC V2-TECH-001 | BOM antiguo | V2.1 (único válido) |
|---|---|---|---|---|
| F1 | 10 A | 3 A T | 10 A | **5 A T** |
| Echo | 20 k / 10 k → 1.67 V | 10 k / 20 k | 20 k / 10 k | **R9=10 k, R10=20 k** |
| Turbidez | 5 V + RC a GPIO36 | 10 k / 20 k + 1 k + 100 µF | 1 k + 100 µF | **R13=10 k, R14=15 k, C9=10 µF** |
| TVS | P6KE68A | SMAJ15A | P6KE68A | **SMAJ15A** |
| Polaridad | no | SS54 | no | **Drev Schottky ≥ 3 A** |
| C1 | 2200 µF / 16 V | 25 V | 16 V implícito | **2200 µF / 25 V** |
| ESP32 VIN/GND | no dibujados | VIN=5 V | no | **VIN=VCC_5V, GND=GND, pin 5V USB = NC** |
| 3 bombas a la vez | no restringido | no restringido | — | **firmware: máx. 2 bombas ON** |

F1 pasa de 3 A a 5 A: un fusible 3 A T puede abrir con el arranque de motores (2–5× In). Con I pico de diseño ≈ 2.4 A en 12 V, 5 A T tiene margen y sigue protegiendo el LM2596 (3 A) mejor que 10 A.

## Restricciones de diseño (si se violan, el circuito deja de ser correcto)

1. Bombas **de 6 V**, I nominal **≤ 1.0 A** cada una. No conectar bombas de 12 V al riel de 6 V.
2. Válvula **de 12 V**, I **≤ 0.8 A**.
3. **Nunca 3 bombas ON** a la vez (el LM2596 de 6 V se dimensiona a 2.0 A útiles).
4. GPIO de actuadores en **ON/OFF**, no PWM (1N5408 es lento).
5. Fuente de **12 V DC regulada** (no red de 14.4 V de auto).
6. No usar 78xx como sustituto del LM2596 en el riel de bombas (pérdida térmica: (12−6)×2 A ≈ 12 W).

## Cálculos (V2.1)

### Presupuesto 12 V (η buck ≈ 0.80)

| Carga | Condición | P | I en 12 V |
|---|---|---|---|
| 2 bombas × 6 V × 1.0 A | peor caso permitido | 12 W / 0.80 | 1.25 A |
| Válvula 12 V × 0.8 A | puede coincidir | 9.6 W | 0.80 A |
| 5 V × 0.60 A (ESP32 Wi-Fi + sensores) | | 3 W / 0.85 | 0.35 A |
| **Pico** | | | **≈ 2.4 A** |

F1 = 5 A T. Holgura ≈ 2. Inrush de motor: característica T (lento).

LM2596 6 V: 2.0 A / 3 A módulo = 67 % (derating).  
LM2596 5 V: 0.6 A / 3 A = 20 %.

### Echo (GPIO18, digital)

\[
V = 5 \times \frac{20}{10+20} = 3{,}33\,\mathrm{V}
\]

VIH ESP32 ≈ 2.48 V. Margen HIGH +0.85 V.  
Vabs máx. pin ≈ 3.6 V. 3.33 V cabe.  
TRIG (GPIO5) a 3.3 V: el HC-SR04 acepta TTL (VIH típ. 2 V). **No poner pull-down en GPIO5** (strapping).

### Turbidez (GPIO36, ADC)

\[
V_{max} = 5 \times \frac{15}{10+15} = 3{,}00\,\mathrm{V}
\]

Cabe en ADC 11 dB (≈ 0–3.1 V) con margen.  
Rth = 10 kΩ ∥ 15 kΩ = 6 kΩ. C9 = 10 µF a GND:

\[
f_c \approx \frac{1}{2\pi \cdot 6\,\mathrm{k}\Omega \cdot 10\,\mu\mathrm{F}} \approx 2{,}7\,\mathrm{Hz}
\]

Suficiente para turbidez. 100 µF electrolítico en el ADC se descarta (fuga y retardo innecesarios).

### MOSFET IRLZ44N a 3.3 V

Ig pico = 3.3 V / 100 Ω = 33 mA (pulso, GPIO OK).  
Rds(on) del datasheet es a **VGS = 5 V**. A 3.3 V no está garantizado; con Id ≤ 1 A la curva típica suele bastar.  
Criterio de banco: VDS(on) < 0.15 V y encapsulado frío. Si no, sustituir por NMOS logic-level con Rds especificado a 2.5–4.5 V.

### TVS SMAJ15A

VRWM = 15 V > 12 V × 1.1.  
Vclamp típ. < 25 V ≪ 40 V (Vin máx. LM2596).  
P6KE68A queda prohibido en V2.1.

### Polaridad inversa

Schottky en serie en el +. Vf ≈ 0.4 V → 11.6 V en VCC_12V.  
Vin mín. LM2596 para 6 V out ≈ 8 V. Cumple.

### DS18B20

VDD = 3.3 V (no 5 V). Pull-up 4.7 kΩ a **3.3 V** (no a 5 V: dañaría GPIO4).

### ESP32

VIN = VCC_5V (AMS1117 del DevKit). Pin **5V (USB) sin conectar** (evita backfeed).  
3V3 del DevKit alimenta solo DS18B20 y R11. No inyectar 3.3 V externo en ese pin.

## PENDIENTE_VERIFICACION (no inventado)

- Corriente real de cada bomba y de la válvula
- MPN exacto del sensor de turbidez (se asume AOUT 0–5 V)
- Que el modelo Proteus del ESP32 DevKit tenga VIN y EN internamente

## Veredicto

El circuito **V2.1 es teóricamente correcto** si se respetan las restricciones 1–6.  
No es un freeze de título: falta medir AE-01…AE-06 en banco.  
NFC, UPS, shunt y nodo ambiental **no forman parte de este cobre**.
