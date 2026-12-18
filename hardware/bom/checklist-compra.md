# Checklist de compra — HIPI02

Marcá con `[x]` cuando el componente esté **en tu poder**.  
Fuente acuática: BOM V2.1 (`hardware/bom/BOM.csv`). El nodo ambiental **no está en el Proteus**; spec vigente `prototipo/docs/NODO_AMBIENTAL.md` (TECH-004). Histórico DHT22/MQ-135 en `HARDWARE.md` está superseded.  
Precios de piso (24 ago 2026): `hardware/bom/presupuesto-piso.md`.

**Cómo comprar**

- Resistencias, condensadores, diodos, cables, bornas: **surtido / pack**. Sale más barato y no te quedás corto en el banco.
- Sensores, bombas, ESP32, CO₂: **1 o 2 unidades**. No packs de 10.
- No comprar todavía Lo que está en la última sección (batería, NFC, pH): el título lo pide, el cobre no lo tiene, y varias piezas dependen de una medida.

Leyenda de prioridad:

| Tag | Significado |
|---|---|
| **V2.1** | Hace falta para el nodo acuático de este semestre |
| **AMB** | Propuesto para el nodo ambiental (alcance extendido) |
| **BANCO** | Laboratorio, no va soldado al esquema |
| **NO** | No comprar aún |

---

## 0. Pedido mínimo vs holgado

- **Mínimo (un nodo acuático en protoboard):** sección 2 + 3 + 4 + fuente 12 V + protoboard + cables.
- **Holgado (dos nodos + spares):** mínimo + sección 5 + un ESP32 extra + MOSFETs/diodos extra.

---

## 1. Kits (comprar surtido, no de a uno)

- [ ] Kit resistencias 1/4 W (que incluya **100 Ω, 4,7 kΩ, 10 kΩ, 15 kΩ, 20 kΩ, 100 kΩ**). Un kit de ~600 piezas alcanza para los dos nodos y el banco.
- [ ] Kit condensadores cerámicos (que incluya **100 nF** a montones).
- [ ] Kit electrolíticos (que cubra **10 µF, 100 µF, 470 µF**; el **2200 µF / 25 V** suele faltar: compralo aparte, ítem 2).
- [ ] Pack **1N5408** (10 uds). V2.1 usa 4; el resto es spare + ambiental.
- [ ] Pack Schottky **SS54 o 1N5822** (10 uds, ≥ 3 A). V2.1 usa 1.
- [ ] Pack **SMAJ15A** (o P6KE15A) TVS 15 V (5–10 uds). **No** P6KE68A.
- [ ] Pack **IRLZ44N** (10 uds, TO-220). V2.1 usa 4. Si a 3,3 V no conmutan bien, no insistas: el datasheet garantiza \(R_{\mathrm{DS}}\) a **5 V**.
- [ ] *(opcional backup)* 5 MOSFET **logic-level** con \(R_{\mathrm{DS(on)}}\) especificado a 2,5–4,5 V (p. ej. IRLB8721 / equivalente). Solo si el IRLZ44N queda caliente en banco.
- [ ] Cables Dupont **M-M, M-F, F-F** (pack mixto ~40 cm y ~20 cm).
- [ ] Tiras de pines macho 2,54 mm + bornas tornillo 2 y 3 pines (pack).
- [ ] Fusibles **5 A lentos (T)** (pack de 10) + 1 o 2 portafusibles para riel 12 V. No uses 10 A como protección del nodo. Con fuente de 30 A: un fusible lento 5x20 por rama (TECH-014); clasificación DC a 12 V: PENDIENTE_VERIFICACION.
- [ ] Protoboard 830 puntos **×2** (acuático + ambiental o spare).
- [ ] Cinta aisladora, termocontraíble mixto, estaño.

---

## 2. Potencia y control — nodo acuático (V2.1)

- [x] Fuente conmutada **12 V 30 A**: la posee Pablo, no se compra (TECH-014). Protección por rama. No uses cargador de auto 14,4 V.
- [ ] **Opción A (protoboard / banco rápido):** módulo **LM2596** ajustable **×5** (pack). En acuático van 2: uno a **6,0 V** y uno a **5,0 V**.
- [ ] **Opción B (PCB / esquema V2.2):** `LM2596T-ADJ` TO-220 **×2**, inductor **33 µH ≥ 3,5 A** **×2**, Schottky **1N5822** extra **×2** (además del Drev), resistencias **1 %** 1,00 kΩ ×2, 3,92 kΩ ×1, 3,09 kΩ ×1, cerámicos 3,3 nF y 4,7 nF, disipador TO-220 en el de 6 V. No mezclar A y B en el mismo convertidor. **Prohibido 7806/7805**.
- [ ] **ESP32 DevKit** (USB-C o Micro-USB, el que sea) **×2**. Uno acuático, uno spare. Un tercero si vas a ambiental en paralelo.
- [ ] Cable USB del DevKit **×2**.
- [ ] Condensador **2200 µF / 25 V** radial **×2** (el kit a veces no trae 25 V).
- [ ] Jack o borna de entrada 12 V.

No hace falta comprar Raspberry Pi, relés, XL6009 ni 1N4007 para V2.1: eso es historia del proto, no este cobre.

---

## 3. Sensores acuáticos (pocas unidades) — **calidad 2026**

Auditoría: `hardware/calculos/auditoria-sensores-upgrade.md`. No repetir el carrito de semestres pasados (HC-SR04 de trabajo + ADC del ESP32 + MQ-135).

| Ítem | Cant. | Tag | En vez de | Nota |
|---|---|---|---|---|
| [ ] **A02YYUW** ultrasónico UART estanco | **1** | V2.1 calidad | HC-SR04 de trabajo | Zona ciega ~3 cm; sirve en cubeta. UART 3,3 V. |
| [ ] HC-SR04 | **1** | BANCO | — | Solo comparar en seco / spare. |
| [ ] Interruptor **flotador** | **1** | V2.1 calidad | (no había) | Fail-safe lleno/vacío, no sustituye los cm. |
| [ ] DS18B20 **sonda estanca** | **2** | V2.1 | igual | No lo cambies; es de lo poco ya decente. CRC. |
| [ ] Módulo **turbidez** analógico 5 V | **1** | V2.1 | igual | MPN `PENDIENTE`. No reportar NTU absolutos. |
| [ ] *(opcional)* TDS Gravity analógico | 1 | extra | - | Sin canal ADC libre en el nodo: no entra al ADC del ESP32 sin decisión. No pH. |

JSN-SR04T **solo** si el estanque tiene >25 cm de aire sobre el agua (zona ciega grande). En cubeta no.

---

## 4. Actuadores acuáticos (V2.1)

Restricción dura: bombas **6 V**, \(I \le 1\,\mathrm{A}\) c/u; **máximo 2 ON** a la vez. Válvula **12 V**, \(I \le 0{,}8\,\mathrm{A}\).

- [ ] Bomba sumergible **6 V** **×3** (llenar / filtrar / vaciar). Si el vendedor solo tiene 12 V, **no** las pongas en el riel de 6 V.
- [ ] *(opcional)* 1 bomba 6 V extra (se queman).
- [ ] Electroválvula o solenoide **12 V** **×1**, corriente ≤ 0,8 A (confirmar en la etiqueta).
- [ ] Manguera / estanque de ensayo (lo que ya tengas sirve). Tres cubetas alcanzan para demostrar nivel.

---

## 5. Nodo ambiental — spec TECH-004, no en Proteus (AMB)

Fuente: `prototipo/docs/NODO_AMBIENTAL.md`. Misma idea de potencia que el acuático (12 V → buck 5 V → ESP32). Actuadores 12 V con el mismo driver MOSFET.

### Sensores ambientales (1 unidad, calidad — no DHT22/MQ-135)

- [ ] **SHT30** I²C ×1 (T + HR). Plan B: **BME280**. **No DHT22 ni DHT11.**
- [ ] **SCD41** I²C ×1 (CO₂ NDIR). Plan B: **MH-Z19C original** Winsen, no genérico. **No MQ para CO₂.**
- [ ] **BME680** ×1 **o nada**. Sustituye al MQ-135. En el informe: índice IAQ/VOC, no ppm.
- [ ] *(opcional)* **BH1750** I²C ×1 (luz).

Detalle y porqués: `hardware/calculos/auditoria-sensores-upgrade.md`.

### Actuadores ambientales (baratos, packs OK)

- [ ] Ventilador 12 V 80–120 mm **×2** (ventilación / extracción).
- [ ] *(opcional)* Resistencia PTC 12 V de baja potencia o lámpara cerámica chica para “calefacción” de banco. **No** un calefactor de 220 V en el proto.

### Electrónica extra si armás el ambiental ya

- [ ] ESP32 DevKit ×1 (o el tercero del ítem 2).
- [ ] LM2596 ×1 a 5 V (o del pack de 5).
- [ ] IRLZ44N + 1N5408 + 100 Ω + 100 kΩ ×3 (salen del pack de la sección 1).
- [ ] LDO **AMS1117-3.3** (módulo) ×1 — riel de sensores AMB-V1; no cuelgues el SCD41 del 3V3 del DevKit.
- [ ] Fusibles **3 A T** (pack) para el riel 12 V ambiental — no uses el 5 A del acuático. BOM: `hardware/bom/BOM-AMB-V1.csv`.

---

## 6. Banco y diagnóstico (BANCO)

- [ ] Multímetro (si no tenés).
- [ ] *(muy útil)* Pinza o tester que mida corriente en 12 V / 6 V (para el diagnóstico de bomba ON + 0 A).
- [ ] Caimanes y protoboard extra.
- [ ] *(opcional)* Osciloscopio USB o de banco para el eco del HC-SR04 (ensayo AE-01).
- [ ] Gafas / orden mínimo: 12 V y agua juntos.

---

## 7. No comprar todavía (NO)

| Qué | Por qué esperar |
|---|---|
| [ ] Batería LiFePO4 + BMS + UPS | El roadmap pide **medir consumo** antes. Histórico = `PENDIENTE_VERIFICACION`. |
| [ ] PN532 / NFC | NFC es trigger; alcance extendido (ES4), no V2.1. |
| [ ] Relés 5 V de 8 canales | V2.1 usa MOSFET low-side, no relé. |
| [ ] Raspberry Pi | No es la plataforma final. |
| [ ] Módulos 7805/7806 | Descartados en bombas (~12 W de calor). |
| [ ] TVS 68 V (P6KE68A) | No protege el LM2596 (Vin máx. ~40 V). |
| [ ] Sonda pH / TDS industrial | Caras; TDS Gravity opcional (sin canal ADC libre). pH no. |
| [ ] DHT22, DHT11, MQ-135, MH-Z19B genérico | Sustituidos por SHT30 / SCD41 / BME680. Ver auditoría de sensores. |
| [ ] Cámaras, TinyML, LoRa | Fuera de alcance. |

---

## 8. Lista corta para el carrito (copiar al vendedor)

**Packs:** kit R, kit C cerámico, kit C electro, Dupont mixto, 10× 1N5408, 10× SS54, 5× SMAJ15A, 10× IRLZ44N, 10× fusible 5 A T, 2× protoboard, 5× LM2596.

**Unidades:** 2× ESP32 DevKit, 1× fuente 12 V 30 A (la posee Pablo), 2× 2200 µF/25 V, **1× A02YYUW**, 1× HC-SR04 spare, 2× DS18B20 estanco, 1× turbidez 5 V, 3× bomba 6 V ≤1 A, 1× válvula 12 V ≤0,8 A.

**Si hay presupuesto para ambiental ahora:** 1× **SHT30** (o BME280), 1× **SCD41** (o MH-Z19C original), opcional 1× BME680. **No DHT22, no MQ-135.**

---

## 9. Al recibir (antes de energizar)

- [ ] Cada LM2596 **ajustado con tester** a 6,00 V y 5,00 V **sin carga de bomba**.
- [ ] Bombas: etiqueta **6 V**, no 12 V.
- [ ] Fusible **5 A T** en serie, no un alambre.
- [ ] ESP32: alimentar por **VIN = 5 V** del buck; USB del PC desconectado cuando hay 12 V (el esquema deja el pin 5 V USB en NC).
- [ ] Echo: divisor **10 k serie / 20 k a GND** (no al revés).
- [ ] DS18B20 pull-up a **3,3 V**, no a 5 V.

Cantidades de BOM V2.1 (referencia, un nodo): F1×1, Drev×1, SMAJ15A×1, C1×1, LM2596×2, ESP32×1, IRLZ44N×4, 1N5408×4, R 100 Ω×4, R 100 kΩ×4, R 10 kΩ×2, R 20 kΩ×1, R 15 kΩ×1, R 4,7 kΩ×1, C 10 µF×1, HC-SR04×1, DS18B20×1, turbidez×1, bombas×3, válvula×1.
