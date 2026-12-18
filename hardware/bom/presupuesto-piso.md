# Presupuesto de piso — HIPI02

Cotización de **precio más bajo verificado** para hacerse una idea de inversión del prototipo (nodo acuático V2.1 + nodo ambiental propuesto). No es una orden de compra.

- Fecha de búsqueda: **24 ago 2026**
- Dólar observado (Banco Central, serie BDE): **≈ $918 / USD** (último valor visto 918,17). Usar solo para convertir AliExpress / DFRobot.
- Precios Chile: **IVA incluido** cuando la tienda lo declara.
- Verificar al pagar: stock, envío y clones. Lo no visto en ficha se marca `PENDIENTE_VERIFICACION`.
- Lista de piezas: `hardware/bom/checklist-compra.md`.

No incluye: LiFePO4/UPS, NFC, pH, Raspberry Pi, relés, 78xx, DHT22, MQ-135.

---

## Cómo leer la tabla

| Columna | Significado |
|---|---|
| **Piso Chile** | El más barato encontrado en tienda local con ficha. Listo para boleta esta semana. |
| **Piso import** | AliExpress / DFRobot en USD × 918. **Sin envío internacional** (sumar $5.000–$20.000 al pedido). Espera 2–6 semanas. |
| **Usar** | Qué conviene para *este* título, no el más barato absoluto. |

IRFZ44N (**no** es IRLZ44N): Afel $500. $R_{\mathrm{DS}}$ especificado a **10 V**, no a 3,3 V. No sustituye.

---

## 1. Kits y banco

| Ítem | Cant. | Piso Chile | Fuente | Piso import | Usar |
|---|---|---|---|---|---|
| Kit resistencias ~600 uds (30 valores) | 1 | **$5.990** | Mechatronicstore | ~USD 3 ≈ $2.800 | Chile. Incluye 100 Ω, 4k7, 10k, 15k, 20k, 100k. |
| Kit cerámicos 600 uds | 1 | $18.990 | Mechatronicstore | ~USD 4 ≈ $3.700 | **No el kit Chile.** Pedí una bolsa de 100 nF o el kit Ali. El proto usa unos pocos 100 nF. |
| Kit electrolíticos (10 / 100 / 470 µF) | 1 | `PENDIENTE` (~$4.000–$7.000) | — | ~USD 4 ≈ $3.700 | Ali o surtido Victronics. El 2200 µF va aparte. |
| 2200 µF / 25 V radial | 2 | **$380**/ud → **$760** | Victronics | ~USD 0,40/ud | Chile. Barato y llega ya. |
| 1N5408 (pack 10) | 1 pack | **$890** | Victronics (10 u) | ~USD 1 | Chile. Mechatronicstore $500 **c/u** es 5× más caro. |
| Schottky SS54 / 1N5822 (Drev, D8, D9) | 3 | #25 1N5822 x20 | Cubre en cantidad. Huella aceptada (TECH-015): 1N5822 axial 3 A / 40 V (PCB mixta; SS54 era SMD 5 A). Idoneidad de corriente: PENDIENTE_VERIFICACION. |
| SMAJ15A (D1) | 1 | #23 P6KE15A x50 | **Huella aceptada (TECH-015):** P6KE15A axial (600 W); el plan decía SMAJ15A SMD (400 W). Tensión de trabajo equivalente (15 V nominal). PCB mixta axial/SMD; sin cambio de footprints. |
| IRLZ44N TO-220 | 10 | **$1.000**/ud (agotado) / $2.500+IVA | FS Electronics / ja-bots | pack 10 ~USD 5 ≈ $4.600 | **Ali pack de 10** si FS sigue agotado. No comprar IRFZ44N. |
| Cables Dupont mixto ~65 uds | 1 | **$2.900** | HUBOT | ~USD 2 | Chile. |
| Protoboard 830 puntos | 2 | **$3.790**/ud → **$7.580** | Mechatronicstore | ~USD 2/ud | Chile. |
| Fusible 5 A T pack 10 + portafusible | 1 | `PENDIENTE` (~$2.000–$4.000) | — | ~USD 2 | Ali o ferretería eléctrica. |
| Pines 2,54 + bornas 2/3 pines | 1 pack | `PENDIENTE` (~$1.500–$3.000) | — | ~USD 2 | Indistinto. |
| Estaño + cinta + termocontraíble | 1 | `PENDIENTE` (~$3.000–$8.000) | — | — | Lo que ya tengas cuenta. |

**Subtotal kits Chile (sin kit cerámico de $19k, MOSFET Ali, diodos TVS/Schottky Ali):** ≈ **$25.000–$35.000** + envíos.  
**Si comprás el kit cerámico Chile y 10× IRLZ44N locales a $2.500:** se infla a **$55.000–$75.000**. No lo hagas.

---

## 2. Potencia y MCU — acuático V2.1

| Ítem | Cant. | Piso Chile | Fuente | Piso import | Usar |
|---|---|---|---|---|---|
| ESP32 DevKit USB-C | 2 | **$7.490**/ud → **$14.980** | Global Electrónica (30 pines) | ~USD 4/ud ≈ $3.700 | Chile. HUBOT 38 pines $8.960; EC Robotics $9.990. |
| Fuente conmutada 12 V 30 A 360 W | 1 | posee Pablo; valor de referencia, no comprado: US$ 21,42 (mediana de 9,49 / 21,42 / 24,28) | AliExpress (Alitools.io) | - | Ver §9 "Valores de referencia". No es compra de CLP. |
| Programador USB-UART | 0 | fuera del proyecto (TECH-014) | - | - | Pablo no lo usará; no va en el BOM. |
| LM2596 ajustable | 5 | **$1.790**/ud → **$8.950** | HUBOT LM2596HVS | ~USD 0,80/ud | Chile. Ardumotica con display $4.400 (más caro, innecesario). |
| Jack / borna entrada 12 V | 1 | `PENDIENTE` (~$500–$1.500) | — | — | Ferretería / HUBOT. |

Ajustar cada buck **sin carga de bomba** a 6,00 V y 5,00 V. Prohibido 7805/7806 en el riel de bombas.

---

## 3. Sensores acuáticos

| Ítem | Cant. | Piso Chile | Fuente | Piso import | Usar |
|---|---|---|---|---|---|
| **A02YYUW** UART estanco (SEN0311) | 1 | no hay ficha local | — | **USD 15,90** DFRobot ≈ **$14.600** + envío | **Importar.** Zona ciega ~3 cm; sirve en cubeta. Precio DFRobot: verificar en checkout. |
| JSN-SR04T / AJ-SR04M-2 | 1 | **$10.490** | Mechatronicstore (SR04M-2) | ~USD 4 ≈ $3.700 | **No** para cubeta (zona ciega ~20 cm). Solo estanque con >25 cm de aire. |
| HC-SR04 (seco / spare) | 1 | **$1.900** | triacs.cl (búsqueda previa) | ~USD 0,80 | Chile. Banco, no trabajo en agua. |
| Flotador reed | 1 (checklist V2.1 calidad) | posee Pablo; valor de referencia, no comprado: US$ 3,07 (reed 10 W) | No se usa: queda fuera del BOM. |
| DS18B20 sonda estanca | 2 | #27 x2, cable 100 cm | Cubre. |
| Turbidez analógica 5 V (TSW-20) | 1 | **$8.200** | HUBOT | ~USD 4 ≈ $3.700 | Chile si querés boleta. Ali si esperás. MPN `PENDIENTE`. No reportar NTU absolutos. |

---

## 4. Actuadores acuáticos (límites V2.1)

Bombas **6 V**, \(I \le 1\,\mathrm{A}\) c/u, máx. 2 ON. Válvula **12 V**, \(I \le 0{,}8\,\mathrm{A}\).

| Ítem | Cant. | Piso Chile | Fuente | Nota |
|---|---|---|---|---|
| Mini bomba sumergible **3–6 V** | 3 | **$1.990**/ud → **$5.970** | HUBOT 80–120 L/h | \(I = 130\)–\(220\,\mathrm{mA}\). Cabe holgado. Dualtronica ~$10.000 es el mismo rol más caro. **No** bombas 12 V en el riel de 6 V. |
| Electroválvula 12 V ≈ 0,8 A (VALVE) | 1 | posee Pablo; valor de referencia, no comprado: US$ 6,88 | En uso. Corriente y tensión reales: PENDIENTE_VERIFICACION (sin ficha). |

---

## 5. Nodo ambiental (no está en Proteus)

| Ítem | Cant. | Piso Chile | Piso import | Usar |
|---|---|---|---|---|
| SHT30 **sonda metálica** | 1 | **$29.990** Mechatronicstore | — | **No.** Carísimo para un recinto seco. |
| SHT30 **breakout** I²C | 1 | no cotizado local | **USD 6,90** DFRobot SEN0330 ≈ **$6.330** | **Plan A.** Ficha DFRobot 27 ago 2026; dólar $918 (24 ago). Sin flete. Ali genérico USD 4–6 sigue como piso más barato, con más riesgo de clon. |
| BME280 módulo 3,3 V | 1 | **$8.690** Mechatronicstore | ~USD 3 | **Plan B Chile** si no querés esperar el SHT30. Reemplaza DHT22. No sumar al SHT30. |
| SCD41 (CO₂ NDIR) | 1 | sin ficha local | ~USD 18–28 genuino ≈ $16.500–$25.700 | Ali **Sensirion**. Clones a USD 6–10: no. Techo de distribuidor: Adafruit 5190 **USD 49,95** ≈ $45.850 (no usar como piso). Plan B: MH-Z19**C original** Winsen, no genérico B. |
| BME680 módulo | 1 | chip RS caro; módulo local `PENDIENTE` | ~USD 6–8 ≈ $5.500–$7.300 | Ali. Opcional. Informe: IAQ/VOC, no ppm. |
| BH1750 | 1 | `PENDIENTE` (~$3.000–$5.000) | ~USD 1,50 | Opcional. |
| Ventilador 12 V 80–120 mm | 2 | **$4.890**/ud → **$9.780** (120 mm VN551) | ~USD 3/ud | Mechatronicstore, 27 ago 2026. Alt. 80 mm VN-351 Tech **$2.990**/ud. Spec AMB-V1: dos unidades. |
| ESP32 extra | 1 | **$7.490** | ~USD 4 | Solo si armás ambiental en paralelo. |

**No comprar:** DHT22 (MCI ~$3.690, Victronics $6.870), DHT11, MQ-135.

---

## 6. Tres escenarios de inversión (idea, no OC)

Redondeo a miles. Envíos Chile $3.000–$12.000 según tienda (gratis desde ~$19.990 en Mechatronicstore). AliExpress: sumar flete y posible aduana.

### A — Chile esta semana (boleta)

Nivel con **JSN** (malo en cubeta) o sin ultrasónico de trabajo hasta que llegue el A02.

| Bloque | Piso |
|---|---|
| Kits “smart” (sin cerámico de $19k; MOSFET/TVS Ali o spare) | $30.000–$40.000 |
| Potencia + 2× ESP32 + 5× LM2596 | $33.000 |
| Sensores acuáticos (JSN + HC-SR04 + flotador + 2× DS18 + turbidez; total de 24 ago no recalculado) | $33.600 |
| 3 bombas + válvula | $12.800 |
| **Acuático listo para banco** | **≈ $110.000–$125.000** |
| Ambiental Chile (BME280 + 3.er ESP32 + 2 ventiladores; **sin CO₂**) | **+ $25.000–$30.000** |
| **Plataforma dual sin SCD41 / A02YYUW** | **≈ $140.000–$160.000** |

### B — Recomendado (Chile + 3 piezas importadas)

Lo mismo que A, pero:

- A02YYUW en vez de JSN: **+$4.000–$15.000** netos (sale JSN, entra DFRobot + flete).
- SCD41 genuino: **+$17.000–$26.000**.
- SHT30 breakout en vez de BME280: suele **bajar** $3.000–$5.000 si Ali llega.

| Alcance | Piso |
|---|---|
| Acuático calidad (A02 + kits) | **≈ $125.000–$150.000** |
| + ambiental (SHT30 Ali o BME280 Chile + SCD41) | **≈ $165.000–$200.000** |
| + BME680 opcional | **+ $6.000–$8.000** |

### C — Piso AliExpress (espera 3–6 semanas, clones)

Misma lista acuática, casi todo China. Orden de magnitud **USD 70–95** en piezas (~$64.000–$87.000) **antes** de envío. Con flete Choice a Chile: **≈ $80.000–$110.000** el acuático. Riesgo: A02 clon, SCD41 falso, MOSFET reciclado.

Para el título: **B**. A te deja sin el ultrasónico que justifica el upgrade. C te puede dejar sin piezas a mitad de ES3.

---

## 7. Qué *no* suma (todavía)

| Qué | Por qué no está en el piso |
|---|---|
| LiFePO4 + BMS | Medir consumo primero. |
| PN532 / NFC | ES4, no V2.1. Ficha Chile: Mechatronicstore **$4.490** (módulo V3, 27 ago 2026). Cotizado y **fuera** del piso de $170.000. |
| Sonda pH / OD | Papers de zoo la piden; el cobre V2.1 no. Una sonda pH de banco suele ser **$40.000–$80.000+** sola. |
| Fuente 12 V 30 A | Pico del nodo ~ 2,4 A (la fuente de 30 A sobra en capacidad). Con 30 A disponibles el fusible va en cada rama (TECH-014). |

---

## 8. Cifra para ES1 (clase ±30 %)

Fase conceptual: inversión de prototipo de laboratorio, no CAPEX de recinto.

| Lectura | Monto |
|---|---|
| Piso realista (escenario B, un acuático + ambiental sin pH ni batería) | **$170.000** |
| Banda López ±30 % | **$120.000 – $220.000** |
| Si el docente pide “holgado dos nodos + spares + SCD41 + A02” | **hasta ~$250.000** |

La cifra que más mueve el total no es el ESP32: es **SCD41 + A02YYUW + kit cerámico innecesario + MOSFET comprado de a uno en Chile**.

---

## Fuentes (24 ago 2026)

- Global Electrónica — ESP32 DevKit V1 USB-C $7.490
- HUBOT — LM2596HVS $1.790; turbidez TSW-20 $8.200; bomba 3–6 V $1.990; P52 $2.700; ESP32 38p $8.960; fuente 12 V 5 A $9.900 (agotada); 12 V 8 A $11.900
- Victronics — DS18B20 estanco $1.710; 2200 µF/25 V $380; 1N5408 pack 10 $890
- Mechatronicstore — kit R $5.990; protoboard $3.790; electroválvula 12 V 0,6 A $6.850; JSN/SR04M-2 $10.490; BME280 $8.690; SHT30 metálico $29.990; 1N5408 $500 c/u; ventilador VN551 120 mm 12 V **$4.890** (27 ago 2026); VN-351 80 mm 12 V **$2.990**; PN532 V3 **$4.490** (fuera del piso)
- PcPlay — fuente 12 V 5 A $8.500
- Altasec — fuente 12 V 5 A $7.116 + IVA
- FS Electronics — IRLZ44N $1.000 (agotado)
- DFRobot — A02YYUW / SEN0311 USD 15,90 (verificar); SHT30 breakout SEN0330 **USD 6,90** (27 ago 2026)
- Adafruit — SCD-41 5190 USD 49,95 (techo de distribuidor, no piso)
- Banco Central — dólar observado ≈ $918


---

## 9. Compras reales 2026-10-05 (AliExpress, CLP)

Fuente: pantallazos de Pablo transcritos el 2026-10-11 (`Pedidos_AliExpress_2026-10-05_transcritos.md`). 27 pedidos visibles (18 de la primera tanda y 9 de la segunda, todos del 2026-10-05), estado **Esperando entrega**. «Ítem» = precio del artículo; «Total pedido» = lo que muestra la app por pedido (incluye envío/impuestos; **no se desglosa, no se infiere**). Cantidad vacía = no consta en la transcripción. Esta sección **no reemplaza** los pisos de las secciones 1–8 (24 ago 2026).

| # | Tienda | Artículo | Cant. | Ítem CLP | Total pedido CLP |
|---|---|---|---|---|---|
| 1 | LXQY | Electrolítico 25 V 2200 µF | 10 | 3.072 | 3.656 |
| 2 | IC components | ESP32-WROOM-32E-N4 | 5 | 12.700 | 20.029 |
| 3 | THX | AMS1117 3,3 V (variante: PENDIENTE_VERIFICACION) | 20 | 594 | 6.833 |
| 4 | YTDMEN | Kit resistencias SMD 660 pzs, variante 0603 | 1 kit | 2.190 | 2.606 |
| 5 | Elecset Tech Store | Kit fusibles de vidrio 5x20 mm lento (con tabla de corrientes; amperajes: PENDIENTE_VERIFICACION) + kit surtido resistencias SMD 0402/0603/0805/1206/2512, variante 1206 x4425 pcs | 2 + 1 | 5.100 c/u; 21.200 | 45.301 |
| 6 | Circuit Repair | Kit condensadores 1206, 38 valores x25 | 1 kit | 20.900 | 24.871 |
| 7 | Jingzhou Global | LM2596T-ADJ TO220-5 | 10 | 8.500 | 17.997 |
| 8 | LLXX | SHT30 sonda impermeable | 1 | 4.658 | 13.179 |
| 9 | Simple Robot | Placa de prueba/grabación ESP32 (uso para cargar firmware a los WROOM-32E: PENDIENTE_VERIFICACION) | [PENDIENTE: dato] | 4.648 | 5.535 |
| 10 | Javino | Bomba sin escobillas 2,5–6 V 120 L/H anfibia | 5 | 7.400 | 8.807 |
| 11 | Shop1104922672 | Terminales de crimpado | 400 | 2.690 | 3.201 |
| 12 | cdxtechnology | A02YYUW UART impermeable | 1 | 19.800 | 30.095 |
| 13 | Good Good Cheap | Tántalo D25V106 10 µF | 10 | 7.500 | 8.927 |
| 14 | Ali_CanHui | Portafusible 5x20 | 50 | 1.732 | 2.058 |
| 15 | Shenzhen Jingzhou | IRLZ44N | 10 | 15.000 | 23.280 |
| 16 | Computer Accessories | Ventilador 12 cm 12 V | 2 | 5.200 c/u | 12.375 |
| 17 | Luyanmaoyi | Pulsadores 6x6x5 | 50 | 1.690 | 2.011 |
| 18 | DIYBOX | Kit 200 condensadores, 13 tipos, 0,47–1000 µF | 1 kit | 9.400 | 16.742 |
| 19 | Shop1105406148 | Sensor de turbidez TS-300B 5 V | 1 | 10.000 | 22.174 |
| 20 | Good Good Cheap Electronics | Tántalo D25V226 22 µF x10 | 1 | 7.600 | 9.047 |
| 21 | SUNMINDS Electronic | SCD41 placa morada | 1 | 18.400 | 25.922 |
| 22 | Love Chip Store | Resistencias SMD 0805 1 % 1/8 W: 100 uds 3,92 kΩ + 100 uds 3,09 kΩ | 1 + 1 | 689 c/u | 8.024 |
| 23 | DIY Sample Book Store | TVS P6KE15A x50 | 1 | 2.734 | 7.905 |
| 24 | GVMRZ Store | Diodos 1N5408 x100 | 1 | 5.300 | 6.307 |
| 25 | GVMRZ Store | Diodos 1N5822 x20 | 1 | 2.885 | 3.434 |
| 26 | DQLZV Official Store | Inductores CDRH127 33 µH x15 | 1 | 3.588 | 4.271 |
| 27 | CYXC DIY Electronic Store | DS18B20 cable 100 cm | 2 | 1.775 c/u | 4.225 |
| | | **Suma de totales visibles (verificada): pedidos 1–18 = 247.503; pedidos 19–27 = 91.309** | | | **338.812** |

La suma de 27 pedidos (338.812 CLP) incluye el pedido 5 (45.301). Según Pablo, los 27 pedidos son todo lo comprado al 2026-10-11 (la versión con 18 pedidos y 247.503 CLP quedó superada). Detalle de pedidos antes ilegibles:

- **Pedido 5 (Elecset Tech Store):** total 45.301 = subtotal 31.400 (10.200 fusibles + 21.200 kit) + envío 6.669 + impuestos 7.232. Aduana completada; entrega estimada 24-oct-2026.
- **Pedido 22 (Love Chip Store):** total 8.024 = subtotal 1.378 (2 × 689) + envío e impuestos 6.646. Entrega estimada 25-oct-2026.

La columna «Ítem CLP» es precio unitario; no se calcula suma de ítems contra totales porque los totales incluyen envío e impuestos.

### Cotejo contra el BOM del proyecto (BOM.csv V2.2, checklist-compra.md)

| Pieza BOM (ref) | Necesario (BOM) | Pedido real | Estado / discrepancia |
|---|---|---|---|
| ESP32-WROOM-32E-N4 (ESP1) | 1 por nodo = 2; checklist: +1 spare | #2 x5 | Cubre. Sobran 3 (o 2 con spare). Es módulo SMD, no DevKit: la carga de firmware no usa programador USB-UART (TECH-014). |
| Programador USB-UART | 0 | Pablo decidió no usarlo (TECH-014); fuera del proyecto y del BOM | Pedido #9 «placa de prueba/grabación ESP32» (cantidad no consta) probablemente sirve para cargar el firmware a los WROOM-32E: PENDIENTE_VERIFICACION (no afirmado). |
| AMS1117-3.3 (U4) | 1 por nodo | #3 x20 | Cubre. Variante (SOT-223 / tensión fija 3,3 V): PENDIENTE_VERIFICACION. Sobran 18. |
| LM2596T-ADJ (U2, U3) | 2 acuático (+2 ambiental si aplica) | #7 x10 | Cubre. Corresponde a la opción B (CI discreto). |
| Inductor 33 µH ≥ 3,5 A (L2, L3) | 2 | #26 CDRH127 33 µH x15 | Cantidad cubre (sobran 13). **Corriente de saturación/RMS del CDRH127 y su valor frente a ≥ 3,5 A: PENDIENTE_VERIFICACION (sin ficha; ver TECH-007 y TECH-013).** |
| Schottky SS54 / 1N5822 (Drev, D8, D9) | 3 | #25 1N5822 x20 | Cubre en cantidad. Huella aceptada (TECH-015): 1N5822 axial (PCB mixta axial/SMD). Idoneidad de corriente frente a SS54 5 A: PENDIENTE_VERIFICACION. |
| SMAJ15A (D1) | 1 | #23 P6KE15A x50 | Huella aceptada (TECH-015): P6KE15A axial (600 W) en D1 (PCB mixta; el plan decía SMAJ15A SMD 400 W). Cubre en cantidad. |
| 1N5408 (D2–D5) | 4 | #24 x100 | Cubre; sobran 96. |
| IRLZ44N (Q1–Q4) | 4 | #15 x10 | Cubre. Sobran 6. |
| Electrolítico 2200 µF/25 V (C1) | 1 (checklist: 2) | #1 x10 | Cubre; exceso x8. |
| Electrolíticos C2, C5, C6 (470/220 µF 25 V), C4, C8 (100/220 µF 16 V) | 5 | #18 kit 13 tipos 0,47–1000 µF | Valores y tensiones del kit no listados: PENDIENTE_VERIFICACION. |
| 22 µF (C14, C15) | 2 | #20 tántalo D25V226 22 µF x10 | Cubre. Tántalo 25 V: verificar polaridad y que el BOM lo acepte (como el 10 µF). |
| 10 µF/16 V (C9) | 1 | #13 tántalo 10 µF x10 | Cubre (BOM admite cerámico o electro). Tántalo 25 V: verificar polaridad y que el BOM lo acepte. |
| Cerámicos 100 nF, 1 µF, 3,3 nF, 4,7 nF (C3, C7, C10–C13, C16, C_EN) | ~10 | #6 kit 1206 38 valores | Valores del kit no verificados contra la lista. PENDIENTE_VERIFICACION. |
| Resistencias (R1-R18; 100 Ω, 100 k, 10 k, 4,7 k, 20 k, 15 k, 1 % 1,00 k/3,92 k/3,09 k) | 21 | #5 kit surtido 1206 x4425 (huella del plan); #22 0805 1 % 3,92 k y 3,09 k x100 c/u (R2 de FB); #4 kit 0603 sin uso previsto | Huellas aceptadas (TECH-015): 1206 + 0805 en FB; PCB axial/SMD mixta sin cambio de footprints. BOM.csv aún declara axial (doc vs cobre; no se edita aquí). Valores y tolerancia del kit #5 (p. ej. 1,00 k 1 %): PENDIENTE_VERIFICACION. |
| Fusible 5 A T (F1) + portafusible | 1 + 1 | #5 kit fusibles vidrio 5x20 lento x2; #14 portafusible x50 | Portafusible cubierto (exceso x49). Amperajes del kit #5: PENDIENTE_VERIFICACION. Con fuente de 30 A: fusible por rama (ver «Protección con fuente de 30 A»). |
| DS18B20 sonda estanca | 2 | #27 DS18B20 con cable de 100 cm x2 | Cubre. Que la sonda sea estanca: PENDIENTE_VERIFICACION. |
| A02YYUW | 1 | #12 x1 | Cubre. Cantidad = 1 (TECH-015). |
| HC-SR04 (U_US, BANCO) | 1 | posee Pablo; valor de referencia AliExpress, no comprado: [PENDIENTE: precio] | Sustituido por A02YYUW según TECH-009. No requiere compra. |
| Módulo turbidez 5 V (U_TURB) | 1 | #19 TS-300B 5 V x1 | Cubre en modelo. Salida analógica: verificar 0–3,3 V tras divisor 10k/15k hacia GPIO36 (TECH-012, TECH-013): PENDIENTE_VERIFICACION. |
| Bombas 6 V (PUMP1–3) | 3 (máx. 2 ON); checklist: +1 opcional | #10 x5 | Cubre. Exceso 2. Corriente ≤ 1 A a 6 V no verificada contra ficha: PENDIENTE_VERIFICACION. |
| Electroválvula 12 V ≈ 0,8 A (VALVE) | 1 | posee Pablo; valor de referencia, no comprado: US$ 6,88 (solenoide 12 V DC 1/2" NC) | En uso. Corriente 0,8 A del BOM: PENDIENTE_VERIFICACION con la pieza de Pablo. |
| Flotador reed | 1 (checklist V2.1 calidad) | posee Pablo; valor de referencia, no comprado: US$ 3,07 (reed 10 W) | No se usa: queda fuera del BOM. |
| SHT30 (ambiental, plan A: breakout) | 1 | #8 sonda impermeable | **Discrepancia:** el plan A era breakout I²C; se compró sonda. La sonda metálica se descartó en 24 ago por precio. Interfaz I²C 0x44 y compatibilidad con el firmware: PENDIENTE_VERIFICACION.  Cantidad pedido #8 = 1 (TECH-015). |
| SCD41 | 1 (AMB) | #21 SCD41 placa morada x1 | Comprado. **Sin código en el firmware** (I²C 0x62 solo previsto): no hay lectura implementada. |
| Ventilador 12 V 80–120 mm (AMB) | 2 | #16 x2 de 12 cm | Cubre. Corriente: PENDIENTE_VERIFICACION. |
| Fuente conmutada 12 V 30 A 360 W | 1 | posee Pablo; valor de referencia, no comprado: US$ 21,42 | Reemplaza la fuente 12 V 5 A del plan (TECH-014). Selector 220 V de la fuente: PENDIENTE_VERIFICACION. |
| Protoboard, Dupont, bornas, kit cerámico previo | varios | posee Pablo; valor de referencia AliExpress, no comprado: [PENDIENTE: precio] | Fuera de los 27 pedidos. |
| (sin línea en BOM) pulsadores 6x6x5 x50, terminales crimpado x400, placa #9 | — | #17, #11, #9 | Extras no previstos en BOM.csv. Decidir si entran al BOM. |

### Discrepancias principales

1. Resistencias (TECH-015): huellas aceptadas 1206 (kit #5) + 0805 en R16/R18 FB; kit 0603 (#4) sin uso. BOM.csv aún declara axial (doc vs cobre; no se edita aquí).
2. Exceso de ESP32 (5 vs 2–3), AMS1117 (20 vs 2), LM2596T (10 vs 2–4), IRLZ44N (10 vs 4), portafusibles (50 vs 1), electrolíticos 2200 µF (10 vs 1–2), bombas (5 vs 3).
3. Sensor SHT30 comprado como sonda; plan A era breakout.
4. Programador USB-UART: fuera del proyecto (TECH-014). Fuente: conmutada 12 V 30 A (no 5 A), de Pablo. Electroválvula, flotador (no se usa) y el resto de lo no pedido: los posee Pablo, valor de referencia sin comprar. Segunda tanda ya comprada: turbidez TS-300B, tántalo 22 µF, SCD41, TVS P6KE15A, 1N5408, 1N5822, inductores 33 µH y DS18B20 x2.
5. Pedido 5 (45.301 CLP, el mayor): fusibles 5x20 lentos x2 y kit de resistencias 1206; amperajes y valores del kit: PENDIENTE_VERIFICACION.
6. Variante del AMS1117 sin verificar.
7. SCD41 comprado (#21) pero **sin código en el firmware**; no hay lectura implementada.
8. TVS (TECH-015): P6KE15A axial aceptada; el plan decía SMAJ15A SMD — sin cambio de footprints (PCB mixta).
9. Inductores CDRH127 33 µH (#26): Isat frente al buck LM2596 discreto (TECH-007) sin ficha: PENDIENTE_VERIFICACION. Schottky 1N5822 axial aceptada (TECH-015); corriente frente a SS54 5 A: PENDIENTE_VERIFICACION.
10. Turbidez TS-300B 5 V (#19): verificar que su salida analógica quede en 0–3,3 V tras el divisor 10k/15k (TECH-012).
11. Corrientes de bombas (#10) y ventiladores (#16) sin ficha: PENDIENTE_VERIFICACION.

### Huellas de resistencias y diodos: plan vs compra

| Elemento | BOM.csv | Plan (PCB/prototipo) | Comprado | Estado (TECH-015) |
|---|---|---|---|---|
| Resistencias | axial | 1206 | kit 1206 x4425 (#5); 0805 3,92 k y 3,09 k (#22); kit 0603 (#4) sin uso | Aceptadas: 1206 + 0805 en FB. Sin cambio de footprints. BOM.csv aún axial (doc). |
| TVS D1 | SMAJ15A SMD | SMAJ15A SMD | P6KE15A axial 600 W | Aceptada: axial en D1. |
| Schottky | SS54 SMD | SS54 / 1N5822 | 1N5822 axial 3 A | Aceptada: 1N5822 axial; corriente PENDIENTE_VERIFICACION. |
| Rectificador | 1N5408 axial | 1N5408 | 1N5408 axial | Ninguno. |
| Inductor 33 µH | ≥ 3,5 A | ≥ 3,5 A | CDRH127 | Verificar Isat/Irms con ficha. |
| Tántalo 10 µF / 22 µF | — | — | D25V106, D25V226 (25 V) | Verificar polaridad y huella. |

### Divisores de tensión (TECH-015)

Revisión de diseño por Cursor (2026-10-12): los divisores de tensión del esquema resultan **correctos** en el cálculo de diseño. No es medición de banco. Verificación eléctrica real: **PENDIENTE** (hasta componentes y placa).

No se calcula costo del BOM real ni diferencia contra el piso de 24 ago: los totales por pedido mezclan envío/impuestos y varias piezas son de Pablo sin compra (valor de referencia aparte).

### Valores de referencia de piezas que posee Pablo (no compradas)

Valor de referencia, no comprado. Precios en USD de Alitools.io (revisión 2026-10-11), sin envío, IVA ni aduana, sin conversión a CLP; pueden estar desactualizados. Fuera del total comprado de CLP 338.812.

| Pieza | Valor de referencia (USD) | Muestra (mediana) | Nota |
|---|---|---|---|
| Electroválvula solenoide 12 V DC 1/2" NC | 6,88 | 1,77 / 6,88 / 15,36 | En uso. |
| Flotador de nivel reed 10 W | 3,07 | 1,06 / 1,22 / 3,07 / 4,45 / 7,31 | No se usa. |
| Fuente conmutada 12 V 30 A 360 W | 21,42 | 9,49 / 21,42 / 24,28 | Una ficha es solo AC 200-240 V; en Chile la red es 220 V: verificar el selector de la fuente de Pablo (PENDIENTE_VERIFICACION). |
| Protoboard, Dupont, bornas, kit cerámico previo, HC-SR04 | [PENDIENTE: precio] | - | Otro agente busca estos valores. |

### Protección con fuente de 30 A

El dimensionamiento de F1 no cambia: usa el pico de diseño ~2,4 A en 12 V ya calculado (F1 5 A T, holgura ~2). Cambia el riesgo de cortocircuito: la fuente puede entregar hasta 30 A, muy por encima del fusible y de los cables/pistas.

- Fusible lento 5x20 en cada rama (entrada, bombas, válvula, buck): valor por rama sin calcular, PENDIENTE_VERIFICACION.
- Corriente de cortocircuito disponible (hasta 30 A) frente al poder de corte del fusible de vidrio 5x20: PENDIENTE_VERIFICACION.
- Calibre de cables y ancho de pista frente a 30 A de falla aguas arriba del fusible: PENDIENTE_VERIFICACION.
- Fusible de vidrio 5x20: clasificación típica en 250 VAC; su clasificación en DC a 12 V: PENDIENTE_VERIFICACION (ficha del kit #5).

### Evaluación de huella 0805 (pedido 22)

- Valores: 3,92 kΩ y 3,09 kΩ coinciden con R16 (FB 6 V, R2 TI) y R18 (FB 5 V) de `BOM.csv` y con `hardware/calculos/lm2596-discreto-v2.2.md` (6,05 V y 5,03 V con R1 = 1,00 kΩ). No se revisaron los PDF de D:\PT ni el Proteus (no accesibles / no se editan): coincidencia con el esquema PENDIENTE_VERIFICACION.
- R1 = 1,00 kΩ (R15, R17) no está en el pedido 22; saldría del kit 1206 (#5), con valor y tolerancia sin verificar. Mezclar 1206 y 0805 en un mismo divisor es eléctricamente válido.
- Potencia: corriente de FB 1,23 V / 1 kΩ = 1,23 mA; en R2 3,92 kΩ disipa ~6 mW frente a 125 mW (1/8 W). Sin problema térmico.
- Montaje: 0805 no entra en protoboard sin adaptador; en PCB manual es soldable con punta fina y pinzas (más fácil que 0603, algo más difícil que 1206).
- Impacto en diseño (TECH-015): R16 y R18 en 0805 aceptadas; la PCB combina axial y SMD sin cambio de footprints. Proteus no se edita.
