# Auditoría de sensores — upgrade de calidad (sin industrial)

Fecha: 2026-08-24  
Objetivo: mismo alcance de variables, **mejor señal y menos mentiras** que DHT22 / HC-SR04 / MQ-135 / ADC del ESP32.  
No se cambia el `.pdsprj` baseline. El cobre V2.1 sigue válido; lo que cambie de interfaz se anota aquí y se dibuja en una revisión copiada (V2.2) si se compra.

Precios: orden de magnitud relativo, no CLP. Confirmar en el vendedor. Specs de datasheet o ficha de fabricante; lo no abierto se marca `PENDIENTE_VERIFICACION`.

## Criterio de selección

1. Que el **diagnóstico** del título pueda implementarse (timeout, CRC, fuera de rango, congelado). Un analogito sucio no da CRC.
2. **3,3 V nativo** o UART/I²C. Evitar otro divisor 5 V → ADC.
3. Costo del orden del sensor de semestres pasados, o a lo sumo ~2×. No Atlas / pH de laboratorio.
4. Que se pueda **citar un datasheet**, no un tutorial.

---

## 1. Nivel de agua — HC-SR04

| | HC-SR04 (histórico / V2.1) | JSN-SR04T | A02YYUW |
|---|---|---|---|
| Uso | Aire seco, cubeta | Estanque, salpicadura | Cubeta o estanque |
| Sonda | PCB abierta | IP67, cable ~2,5 m | IP67 |
| Zona ciega | ~2 cm | **~20–25 cm** | **~3 cm** |
| Alcance típ. | 2–400 cm | ~20–450 cm | ~3–450 cm |
| Tensión | 5 V; eco necesita divisor | 5 V (v3 a veces 3,3 V) | 3,3–5 V UART |
| Interfaz | TRIG/ECHO | Igual (fácil de migrar) | UART 9600 |
| Costo vs HC | 1× | ~2–3× | ~3–4× |

**Problema real del HC-SR04 en agua:** no es estanco. Condensación y salpicadura lo matan. El eco a 5 V es el bug que ya corrigió V2.1 con el divisor.

**Trampa del JSN-SR04T:** en una cubeta de ensayo la zona ciega de 20 cm **no deja medir**. Solo tiene sentido si el sensor va en techo de estanque con >25 cm de aire.

**Recomendación de compra**

- Ensayo en cubeta / proto de título: **A02YYUW** (1 ud). UART, 3,3 V, zona ciega chica, estanco. Mejor calidad que el HC-SR04 **y** usable en banco.
- Si el recinto demostrativo es un estanque hondo: **JSN-SR04T v3.0** (1 ud) y el mismo divisor 10 k/20 k hasta confirmar lógica 3,3 V (`PENDIENTE_VERIFICACION` del lote).
- En ambos casos, **1 interruptor de flotador** (digital, barato). No mide cm; sí da fail-safe (vacío / lleno) para el diagnóstico. Eso no lo tenía el semestre pasado.

No comprar VL53L0X/ToF para nivel de agua: óptico, salpicadura y sol lo engañan.

**Firmware:** \(d = t \cdot v/2\); \(v\) del sonido depende de T. Con el DS18B20 del agua no basta (es T del líquido, no del aire del hueco). Compensar solo si hay T de aire cerca del transductor; si no, declarar incertidumbre.

---

## 2. Temperatura del agua — DS18B20

| | DS18B20 sonda | PT100 + MAX31865 |
|---|---|---|
| Exactitud típ. | ±0,5 °C (−10…85 °C) | mejor, más caro |
| Bus | 1-Wire + CRC | SPI |
| Costo | 1× (el adecuado) | 5–10× |
| Diagnóstico | CRC, timeout, desconectado | bueno, más HW |

**Recomendación: quedarse con DS18B20.** Es de los pocos sensores “de hobby” que ya son digitales, con CRC, y el cobre V2.1 lo tiene. El salto de calidad no está en cambiar el chip: está en **comprar sonda estanca decente** (no el TO-92 desnudo) y **2 o 3 unidades** (una en agua, spare, opcional una en aire junto al ultrasónico).

No PT100 en este presupuesto. No DHT22 en el agua.

---

## 3. Turbidez — módulo 5 V + ADC ESP32

El cuello de botella **no es solo el módulo barato**: es el **ADC del ESP32** (no lineal, ruidoso, ~9–10 bits efectivos en la práctica). El proto histórico tenía **ADS1115**; V2.1 lo sacó y mandó la turbidez a GPIO36.

| Camino | Qué gana | Costo |
|---|---|---|
| Módulo genérico + GPIO36 (V2.1) | Barato; ya calculado a 3,00 V | 1× |
| Módulo genérico + **ADS1115** (I²C, 16 bit, PGA) | El upgrade que más se nota en gráficos | ~el precio de un HC-SR04 |
| Sonda NTU industrial / Atlas | Tesina de metrología, no HIPI02 | 10–20× |

**Recomendación:** 1 módulo de turbidez analógico 5 V (como V2.1) **más 1 ADS1115**. Seguir atenuando a ≤ 3,0 V (o usar PGA del ADS y no pasar de su Vin). No comprar un segundo módulo “más caro” de la misma óptica china: no hay datasheet NTU defendible.

MPN del módulo: `PENDIENTE_VERIFICACION`. No reportar NTU absolutos; reportar **unidades relativas + ensayo de tres estados** (agua clara / sucia / bloqueado).

TDS Gravity (histórico): útil como **segunda** variable de agua, barato, también al ADS1115. pH: **no** (calibración, vida de sonda, costo).

---

## 4. Aire T/HR — DHT22 (ambiental propuesto)

| | DHT22 | BME280 | SHT30 |
|---|---|---|---|
| HR típ. | ±2–5 % (en alta HR deriva) | ±3 % | **±2 %** (datasheet Sensirion) |
| T típ. | ±0,5 °C | ~±1 °C | **±0,2 °C** |
| Bus | bit-bang 1 hilo, lento (~2 s) | I²C | I²C |
| Extra | — | presión | — |
| 3,3 V | sí, caprichoso | nativo | nativo |
| Costo | 1× | ~1,5–2× | ~2–3× |

**Recomendación: SHT30 (módulo I²C), no DHT22.** Misma función, bus serio, datasheet citables, menos fallos en humedad alta (el recinto que querés controlar). Si el SHT30 no aparece en Chile a precio razonable, **BME280** es el plan B (ganás presión para el motor climático).

No DHT11.

---

## 5. CO₂ — MH-Z19B

El MH-Z19B **sí es NDIR** (CO₂ de verdad). El problema es **clon** (PCB negro que lee bajo) y 5 V / UART.

| | MH-Z19B | SCD40 | SCD41 |
|---|---|---|---|
| Principio | NDIR | fotoacústico NDIR | igual |
| Rango spec | 0–5000 ppm (variante) | 400–2000 ppm | **400–5000 ppm** |
| Exactitud (hoja) | ±(50 ppm + 5 %) | ±(50 ppm + 5 %) | similar |
| Tensión | 4,5–5,5 V | 3,3 V | 3,3 V |
| Bus | UART | I²C | I²C |
| Clones | muchos | pocos | pocos |
| Extra | — | T/HR internos | T/HR + single-shot |

**Recomendación: SCD41** si el precio en el carrito es del mismo orden (~1,5–2×). Un bus I²C con el SHT30, 3,3 V, menos clones. Si el SCD41 está caro ese día: **MH-Z19C original** (Winsen), no el genérico más barato.

ABC (autocalibración a 400 ppm): en recinto cerrado **apagarla** y calibrar a aire libre una vez. Si no, el firmware “aprende” que el recinto sucio es el cero. `PENDIENTE_VERIFICACION` del comando exacto al comprar el módulo.

MQ-135 **no mide CO₂**. No usarlo como sustituto.

---

## 6. “Calidad de aire” — MQ-135

El MQ-135 es analógico, con calentador, sin selectividad, sin ppm defendibles. En una oral se cae.

| | MQ-135 | BME680 | SGP40 |
|---|---|---|---|
| Salida honesta | resistencia / ADC crudo | IAQ 0–500 (BSEC) | VOC index 0–500 |
| Bus | analog 5 V | I²C | I²C |
| T/HR | no | sí | no (quiere HR externa) |
| Costo | 1× | ~2× | ~2× |

**Recomendación: no comprar MQ-135.** Comprar **BME680** (un chip: T, HR, P, gas) **o** SGP40 si ya tenés SHT30 para compensar humedad. En el informe se dice **índice VOC/IAQ**, no “ppm de NH₃”.

Si el presupuesto aprieta: **omitir** calidad de aire y dejar SHT30 + SCD41. Dos sensores buenos > tres mediocres.

---

## 7. Luz (variable futura)

**BH1750** I²C, ~el precio de un DHT22. Suficiente. VEML7700 es un poco mejor y más caro; no hace falta.

---

## Carrito de calidad (reemplaza la sección sensores del checklist)

**Acuático (un nodo de título, mejor que semestres pasados)**

| Comprar | Cant. | En vez de |
|---|---|---|
| A02YYUW (UART, estanco) | 1 | HC-SR04 como sensor de trabajo |
| HC-SR04 | 1 | solo spare / comparar en banco seco |
| Flotador NC/NO + imán | 1 | (no existía) fail-safe |
| DS18B20 **sonda estanca** | 2 | igual, no bajar calidad |
| Módulo turbidez 5 V | 1 | igual |
| ADS1115 | 1 | ADC del ESP32 |

**Ambiental (si se compra ahora)**

| Comprar | Cant. | En vez de |
|---|---|---|
| SHT30 I²C (o BME280 si no hay SHT) | 1 | DHT22 |
| SCD41 I²C (o MH-Z19C original) | 1 | MH-Z19B genérico |
| BME680 **o nada** | 0–1 | MQ-135 |
| BH1750 | 0–1 | opcional |

**No comprar:** DHT11, MQ-135, VL53L0X para agua, pH, Atlas, PT100.

---

## Impacto en el cobre

| Cambio | ¿Rompe V2.1? |
|---|---|
| DS18B20 estanco | No |
| ADS1115 en I²C | Sí: hay que dibujarlo (V2.2). GPIOs I²C del DevKit. Turbidez deja GPIO36 o queda de respaldo |
| A02YYUW UART | Sí: UART en vez de GPIO5/18. Liberás el divisor del eco |
| JSN-SR04T TRIG/ECHO | Casi no: mismo driver, confirmar 3,3 V |
| Flotador | Un GPIO con pull-up. Cambio chico |
| SHT30 / SCD41 / BME680 | Solo nodo ambiental (aún sin Proteus) |

Hasta que no esté el A02YYUW o el ADS1115 en la mesa, **no editar** el baseline Proteus.

## Cómo se demuestra “mejor calidad” en la defensa

1. Tres estados de turbidez en el ADS1115 vs el mismo módulo en GPIO36 (ruido, LSB).
2. Eco con salpicadura: HC-SR04 vs A02YYUW (timeout / congelado).
3. CRC del DS18B20 y timeout del I²C (SHT/SCD) como diagnóstico de módulo.
4. Nunca una tabla de “ppm MQ-135”.
