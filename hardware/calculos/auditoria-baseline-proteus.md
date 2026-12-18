# Auditoría eléctrica — baseline Proteus

Fecha: 2026-08-20  
Fuente: `prototipo/PROYECTO_PABLO_BASELINE.pdsprj` + capturas en `prototipo/evidence/proteus_captures/`  
Método: inspección visual de hojas + extracción de etiquetas de `ROOT.DSN`. **No hay medidas de banco ni firmware.**  
Estado: no modificar el `.pdsprj` baseline; cualquier corrección va a una revisión nueva.

## Veredicto

La **arquitectura de potencia y de drivers low-side es defendible** como prototipo de banco (12 V protegido a groso modo, dos bucks, MOSFET + flyback, sensores separados). **Tal como está dibujado, el nodo acuático no se puede dar por funcional**: el eco del HC-SR04 queda bajo el umbral lógico del ESP32, la turbidez 5 V entra al ADC de 3.3 V, el TVS no cubre el riel 12 V y el DevKit no tiene VIN/GND en el esquema.

No hay evidencia de que el firmware original exista. Congelar este circuito como prototipo de título sería prematuro.

## Cálculos

### 1. Divisor Echo HC-SR04 (crítico)

R9 = 20 kΩ serie, R10 = 10 kΩ a GND (confirmado: un `20k` y un `10k` en el DSN).

\[
V_{GPIO18} = 5\,\mathrm{V} \cdot \frac{10}{20+10} = 1{,}67\,\mathrm{V}
\]

VIH típico ESP32 (3.3 V): \(0{,}75 \times 3{,}3 = 2{,}48\,\mathrm{V}\).

Margen: \(1{,}67 - 2{,}48 = -0{,}81\,\mathrm{V}\) → **el pulso Echo puede no leerse nunca como HIGH**.

Corrección (sin cambiar 5 V del módulo): invertir a 10 kΩ serie / 20 kΩ a GND → \(5 \times 20/30 = 3{,}33\,\mathrm{V}\). Verificar con osciloscopio en GPIO18.

### 2. Turbidez → GPIO36 (crítico)

Filtro RC: R12 = 1 kΩ, C9 = 100 µF.

\[
f_c = \frac{1}{2\pi \cdot 1\,\mathrm{k}\Omega \cdot 100\,\mu\mathrm{F}} \approx 1{,}6\,\mathrm{Hz}
\]

El corte es razonable para turbidez (lenta). **No hay divisor 5 V → 3.3 V.** Si el módulo entrega > 3.3 V (típico 0–4.5 V en analog), el pin ADC (máx. ~3.3–3.6 V) queda fuera de especificación.

El prototipo histórico usaba ADS1115; este esquema lo elimina. Regresión de rango y de precisión.

### 3. TVS P6KE68A (crítico como protección)

P6KE68A: \(V_{RWM} \approx 58\,\mathrm{V}\), \(V_{BR} \approx 64{,}6\)–\(71{,}4\,\mathrm{V}\).  
LM2596: Vin abs. máx. típ. **40 V**.  
El TVS no conduce en transitorios que ya destruyen el buck. Para 12 V: P6KE15A / SMAJ15A / 18 A, más diodo o MOSFET de polaridad inversa (ausente).

### 4. Gate IRLZ44N a 3.3 V (advertencia)

\(I_{G,pico} \approx 3{,}3\,\mathrm{V} / 100\,\Omega = 33\,\mathrm{mA}\) (GPIO ESP32, pulso corto: aceptable).  
Rds(on) del IRLZ44N está **especificado a VGS = 5 V**, no a 3.3 V. Para bombas de ~1 A suele funcionar (curva típica), pero no está garantizado. Medir VDS(on) y temperatura de Q1–Q4 a plena carga.

### 5. Fusible 10 A (advertencia)

Histórico: 2 A. 10 A a 12 V = 120 W: no protege pistas, módulos LM2596 (~3 A) ni cable fino. Calibrar tras medir I pico (bombas + válvula + bucks).

### 6. C1 2200 µF / 16 V en 12 V

Margen 16/12 ≈ 33 % (límite inferior de la regla 20–50 %). Preferible 25 V. Inrush al conectar 12 V: `PENDIENTE_VERIFICACION`.

## Lo que sí está bien

- Intención de masa estrella (`GND ESTRELLA`).
- Rieles 6 V (bombas) y 5 V (sensores) separados; válvula en 12 V.
- Low-side IRLZ44N + Rg 100 Ω + Rpd 100 kΩ + 1N5408 en las cuatro cargas.
- DS18B20 alimentado a 3.3 V con pull-up 4.7 kΩ a 3.3 V (1-Wire correcto).
- GPIO36 (solo entrada) para ADC.

## Ausente frente a objetivos del título

NFC, BLE/Wi-Fi (solo el silicon del ESP32), UPS/batería, shunt de corriente, TDS/pH/ADS1115, nodo ambiental. No son errores del dibujo acuático; **no están en este copper**.

## Ensayos mínimos antes de V2

| ID | Medida | Pass/fail tentativo |
|---|---|---|
| AE-01 | VGPIO18 con eco HC-SR04 | pulso > 2.5 V |
| AE-02 | V señal turbidez en GPIO36 | nunca > 3.1 V |
| AE-03 | VIN ESP32 vs VCC 5 V | DevKit alimentado sin USB |
| AE-04 | I 6 V con 1/2/3 bombas ON | < derating LM2596 |
| AE-05 | VDS(on) IRLZ44N @ 3.3 V gate | MOSFET frío, VDS baja |
| AE-06 | Polaridad inversa 12 V | no destruir bucks (hoy: fallará) |
