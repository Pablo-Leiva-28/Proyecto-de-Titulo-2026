# Registro de decisiones técnicas

Formato obligatorio:

## TECH-XXX --- Título

-   Fecha:
-   Problema:
-   Estado anterior:
-   Decisión:
-   Motivo técnico:
-   Archivos afectados:
-   Hardware afectado:
-   Prueba asociada:
-   Resultado:
-   JUSTIFICACION_ACADEMICA_PENDIENTE: true/false

Este archivo es el puente con el agente académico. El agente de
prototipo no debe buscar papers; sólo debe registrar qué decisiones
necesitan justificación.

## TECH-009 --- Nivel acuático A02YYUW UART2 (GPIO16/17)

- Fecha: 2026-09-14
- Problema: `PINOUT.md` y TECH-003/008 seguían HC-SR04 TRIG/ECHO en GPIO5/18. El cobre `D:\PT\PT_ACUATICO.pdsprj` rev 1.0 (hoja C, 14-09-2026) ya dibuja A02YYUW UART a 3,3 V.
- Estado anterior: V2.1/V2.3 = HC-SR04 a `VCC_5V`, GPIO5/18, divisor 10 kΩ/20 kΩ → 3,33 V. Recomendación de compra en `hardware/calculos/auditoria-sensores-upgrade.md` (UART 9600, estanco, zona ciega ~3 cm). Baseline Proteus **no se edita**.
- Decisión: el pinout **vigente** del nodo acuático PT_ACUATICO rev 1.0 es **A02YYUW** (SEN0311 o equivalente del lote) en **UART2**: GPIO16 = RX MCU (sensor TX), GPIO17 = TX MCU (sensor RX). VCC = `3V3` (no `VCC_5V`). Header 4 pines 3V3–GND–GPIO17–GPIO16 = VCC–GND–RX–TX de la wiki DFRobot SEN0311. UART0 (TXD0/RXD0) sigue siendo programación. GPIO5 y GPIO18 quedan NC. HC-SR04 queda spare de banco seco, no en este cobre. Firmware: no abrir UART0 hacia el sensor.
- Motivo técnico: el HC-SR04 no es estanco; el eco a 5 V exigía divisor (TECH-001/003). El A02YYUW habla UART TTL a 3,3–5 V; alimentado a `3V3` el TX cabe en IO16/17 del WROOM-32E-N4 (sin PSRAM: esos pines están libres). WROOM v2.1 Table 3: IO16 pin 27, IO17 pin 28; RXD0/TXD0 pines 34/35.
- Archivos afectados: este registro; `prototipo/docs/PINOUT.md`; `prototipo/CHANGELOG.md`; `hardware/requisitos.md` HI-01; `hardware/pruebas/plan-pruebas.md` AE-04; `hardware/pruebas/AE-04-nivel-a02yyuw.md`; `hardware/justificacion-circuito.md`.
- Hardware afectado: solo la interfaz de **nivel**. Bucks, turbidez, DS18B20, bombas, válvula, nodo ambiental: sin cambio.
- Prueba asociada: AE-04 (`hardware/pruebas/AE-04-nivel-a02yyuw.md`). No ejecutada.
- Resultado: pinout documental alineado con el `.pdsprj` del 14-sep. Orden 1–4 del **lote** (clon A02YYT u otro cable) = `PENDIENTE_VERIFICACION`. Umbrales cm: no se fijan.
- JUSTIFICACION_ACADEMICA_PENDIENTE: true (ultrasonido UART estanco vs HC-SR04 + divisor; no buscar papers aquí).

## TECH-001 --- Auditoría del baseline Proteus (sin cambio de cobre)

- Fecha: 2026-08-20
- Problema: evaluar si el circuito recuperado es correcto y funcional antes de V2.
- Estado anterior: `PROYECTO_PABLO_BASELINE.pdsprj` congelado; firmware no recuperado.
- Decisión: no editar el baseline. Hallazgos críticos (divisor HC-SR04, ADC turbidez, TVS 68 V, VIN ESP32) se corrigen solo en una revisión copiada. Ver `hardware/calculos/auditoria-baseline-proteus.md`.
- Motivo técnico: dos interfaces de sensor no cumplen niveles del ESP32; la protección 12 V no cubre Vin máx. del LM2596; el DevKit no tiene alimentación de 5 V/GND en el esquema.
- Archivos afectados: este registro; `hardware/calculos/auditoria-baseline-proteus.md`; `hardware/justificacion-circuito.md`.
- Hardware afectado: alimentación, HC-SR04, turbidez, ESP32, TVS, IRLZ44N.
- Prueba asociada: AE-01 a AE-06 (aún no ejecutadas).
- Resultado: prototipo **no congelable**. Arquitectura de drivers aceptable; funcionalidad acuática **no demostrada** sobre el dibujo.
- JUSTIFICACION_ACADEMICA_PENDIENTE: true (divisor 5 V→3.3 V, TVS en DC 12 V, MOSFET logic-level a 3.3 V, ADC ESP32).

## TECH-002 --- Esquema IEC del nodo acuático (V2)

- Fecha: 2026-08-21
- Problema: el Proteus no es un esquema de memoria con simbología IEC; hacía falta un dibujo defendible.
- Estado anterior: solo capturas Proteus + auditoría TECH-001.
- Decisión: generar hojas IEC 60617 en `hardware/esquematicos/` (leyenda, alimentación, actuadores, sensores, ESP32). Incluye correcciones V2 (divisor 10k/20k, atenuación turbidez, SMAJ15A, VIN ESP32, Schottky inversa, F1 3 A propuesto). No se editó el `.pdsprj` baseline.
- Motivo técnico: memoria y fabricación necesitan símbolos IEC, nets y referencias, no recortes de simulador.
- Archivos afectados: `hardware/esquematicos/*`, `generar_esquema.py`.
- Hardware afectado: documentación del nodo acuático (sin cambio de cobre físico).
- Prueba asociada: revisión visual de polaridad flyback, divisor Echo y VIN.
- Resultado: cinco hojas SVG/PNG regenerables.
- JUSTIFICACION_ACADEMICA_PENDIENTE: false (es documentación de diseño; las topologías siguen pendientes de papers vía TECH-001).

## TECH-003 --- V2.1 cerrado para dibujar en Proteus

- Fecha: 2026-08-21
- Problema: BOM, esquema IEC y fusible 3 A vs 10 A se contradecían; 3 A no cubre inrush; turbidez 10 k/20 k dejaba 3.33 V en el ADC.
- Estado anterior: V2-TECH-001 documental.
- Decisión: congelar V2.1 (F1 5 A T; eco 10 k/20 k; turbidez 10 k/15 k + 10 µF; sin 78xx; máx. 2 bombas ON). Instructivo en `hardware/proteus/GUIA-MONTAJE-PROTEUS.md`. No editar el baseline.
- Motivo técnico: un solo juego de valores teóricamente coherente antes de dibujar en Proteus.
- Archivos afectados: auditoría-v2.1, BOM, esquemáticos, guía Proteus, netlist, justificacion-circuito.
- Hardware afectado: documentación V2.1 (cobre físico aún no).
- Prueba asociada: ERC en Proteus + AE-01…AE-06 en banco después.
- Resultado: listo para montar esquemático nuevo `PROYECTO_PABLO_V2.pdsprj`.
- JUSTIFICACION_ACADEMICA_PENDIENTE: true (mismos temas TECH-001: TVS, MOSFET 3.3 V, ADC ESP32).

## TECH-004 --- Especificación del nodo ambiental (no dibujar en el baseline)

- Fecha: 2026-08-24
- Problema: el nodo ambiental estaba como lista histórica (DHT22, MH-Z19B, MQ-135) sin alcance defendible ni instrucciones para `hardware-electronica`.
- Estado anterior: `PROJECT_STATE.md` §2/§4 y `HARDWARE.md` “terrestre definido”; no hay cobre ambiental en Proteus.
- Decisión: congelar la especificación en `prototipo/docs/NODO_AMBIENTAL.md`. P0 = SHT30 (plan B BME280) + ventilación 12 V low-side + lazo local. P1 = SCD41. P2 = BME680 y/o BH1750. Misma arquitectura de potencia que V2.1 (ESP32, 12 V, LM2596 5 V, IRLZ44N, no relé, no 220 V). DHT22 / MQ-135 / MH-Z19B genérico **superseded**. No editar `PROYECTO_PABLO_BASELINE.pdsprj`; el ambiental va en revisión nueva. Pinout y umbrales °C/%HR/ppm = `PENDIENTE_VERIFICACION`.
- Motivo técnico: T+HR (y VPD derivado) son las variables de recinto en la literatura fichada; bus I²C permite diagnóstico de módulo; Mamani 2017 se toma como contraste (no actuar 220 V desde la web); Collado 2021 no se copia como estación de campo.
- Archivos afectados: `prototipo/docs/NODO_AMBIENTAL.md`; este registro; `PROJECT_STATE.md`; `HARDWARE.md`; `CONTEXTO.md`; `AGENTS.md`; `CHANGELOG.md`; arranque de `hardware-electronica`.
- Hardware afectado: **ningún cobre aún**. Solo especificación.
- Prueba asociada: cuando se dibuje: timeout I²C, ventilador ON + 0 A, Wi-Fi down, API no mueve GPIO.
- Resultado: el otro agente puede desarrollar el nodo sin reabrir sensores históricos.
- JUSTIFICACION_ACADEMICA_PENDIENTE: false (mapeo a clusters A/C/D/G ya en el spec; rangos Shamshiri siguen pendientes de PDF).

## TECH-005 --- Circuito documental AMB-V1 (nodo ambiental)

- Fecha: 2026-08-24
- Problema: TECH-004 especificó el nodo pero no había cobre calculado ni esquema; copiar el acuático (F1 5 A, riel 6 V, sensores a 5 V) habría violado datasheets.
- Estado anterior: spec en `NODO_AMBIENTAL.md`; 0 hojas IEC ambientales.
- Decisión: congelar **AMB-V1** documental: F1 3 A T; un solo buck 5 V; LDO 3,3 V **dedicado** a sensores (SCD41 205 mA pico, ripple 30 mV, VIH a 5 V = 3,25 V); I²C 0x44+0x62, pull-ups 4,7 kΩ a 3,3 V; drivers IRLZ44N 12 V idénticos al acuático; GPIO 21/22/25/26/27 **propuestos**. No editar el `.pdsprj` baseline. Nombre Proteus futuro: `PROYECTO_PABLO_AMB_V1.pdsprj`.
- Motivo técnico: números de Sensirion SHT3x-DIS v7, SCD4x v1.7, Bosch BME280/680, ROHM BH1750FVI, Infineon IRLZ44N, TI LM2596. Ver `hardware/calculos/nodo-ambiental-v1.md`.
- Archivos afectados: cálculo, BOM-AMB-V1, esquemas IEC `hardware/esquematicos/ambiental/`, justificacion-circuito, pruebas AMB-*, guía Proteus AMB, PINOUT, este registro.
- Hardware afectado: **ningún cobre físico aún**. Documentación lista para dibujar.
- Prueba asociada: AMB-01…AMB-10 (no ejecutadas).
- Resultado: circuito teóricamente coherente; pinout y corrientes de etiqueta = `PENDIENTE_VERIFICACION`.
- JUSTIFICACION_ACADEMICA_PENDIENTE: true (LDO vs riel MCU, MOSFET 3,3 V, elección SHT30/SCD41 ya mapeada en TECH-004).

## TECH-008 --- ESP32-WROOM-32E en PCB (V2.3)

- Fecha: 2026-09-07
- Problema: el docente pide integrar módulos en la PCB. El DevKit oculta LDO, USB-UART y pull-ups; el WROOM no se alimenta a 5 V.
- Estado anterior: ESP32 DevKit, VIN=`VCC_5V`, 3V3 como salida del DevKit.
- Decisión: U1 = `ESP32-WROOM-32E-N4`. GPIO36 = pin 4 `SENSOR_VP`. `VCC_5V` → AMS1117-3.3 → `3V3` → pin 2. EN 10 kΩ+1 µF. IO0 10 kΩ. UART0 a header. Cálculo: `hardware/calculos/esp32-wroom-v2.3.md`.
- Motivo técnico: datasheet Espressif v2.1 Table 3, Fig. 9, Table 16 (I pico TX 379 mA). 78xx no sirve a 5→3,3 V.
- Archivos afectados: cálculo; guía Proteus D-bis; BOM; este registro.
- Hardware afectado: MCU y riel 3,3 V. Sensores 5 V (HC-SR04, turbidez) no cambian.
- Prueba asociada: 3,30 V ± 0,10 V antes de soldar el módulo; EN no flota; GPIO36 ≤ 3,1 V.
- Resultado: listo para terminar el esquema. MPN exacto del LDO y del USB-UART = `PENDIENTE_VERIFICACION`.
- JUSTIFICACION_ACADEMICA_PENDIENTE: true (LDO vs buck 3,3 V; USB-UART vs header).

## TECH-007 --- LM2596 discreto en placa (V2.2)

- Fecha: 2026-09-02
- Problema: el esquema V2.1 modela el buck como módulo de 4 pines (IN+/IN−/OUT+/OUT−). En PCB el convertidor debe ser el CI + L + Schottky + divisor, no una placa hija.
- Estado anterior: V2.1 con dos módulos LM2596; L y diodo internos (no duplicar).
- Decisión: **V2.2** sustituye cada módulo por `LM2596T-ADJ` (TO-220, 5 pines), L 33 µH (I_sat ≥ 3,5 A), catch Schottky 1N5822/1N5825, divisor 1 % (6,05 V y 5,03 V) y CFF. Cálculo: `hardware/calculos/lm2596-discreto-v2.2.md`. El resto del nodo (entrada 12 V, actuadores, sensores, ESP32) no cambia. En **protoboard** el módulo V2.1 sigue válido; no mezclar módulo y L/diodo extra en el mismo convertidor.
- Motivo técnico: TI SNVS124G Fig. 9-13. No hay LM2596 fijo a 6 V. El catch no puede ser 1N5408 (demasiado lento). Cin/Cout y E×T según el mismo datasheet.
- Archivos afectados: cálculo V2.2; BOM; guía Proteus A4/A5; `05-lm2596-discreto.png`; netlist V2.2; este registro; justificacion-circuito.
- Hardware afectado: solo los dos bucks. Disipador en U2 (≈ 2,4 W de pérdida de diseño).
- Prueba asociada: AE-01 rieles (6,05 V ±4 %; 5,03 V ±4 %; dos bombas ON; USB desconectado).
- Resultado: listo para redibujar U2/U3 en Proteus. MPN inductor y ESR de electrolíticos de tienda = `PENDIENTE_VERIFICACION`.
- JUSTIFICACION_ACADEMICA_PENDIENTE: true (buck discreto vs módulo; compensación CFF; layout 150 kHz).

## TECH-006 --- Alcance zoológico + ANN de baja complejidad en el borde

- Fecha: 2026-08-25
- Problema: el docente aprobó la idea pero (1) la problemática debe ser las condiciones ambientales de animales en zoológicos, sin abrir el alcance a otros recintos; (2) hay que profundizar la red neuronal de baja complejidad ya prometida.
- Estado anterior: mandante genérico “operador de recintos”; zoológico = caso demostrativo; TinyML excluido salvo métrica; Codeluppi 2020 fichado como “este título no usa IA como actuador”.
- Decisión: alcance = exhibición **terrestre + acuática** de un zoológico (banco). Mandante = institución zoológica. IA = **MLP/ANN** en ESP32 (TFLM) para pronóstico de T; no LSTM como primer modelo; la ANN no manda GPIO sin histéresis/fail-safe. Specs: `informe/es1/ajuste-docente-2026-08-25.md` y `prototipo/docs/IA_BORDE.md`.
- Motivo técnico / académico: Dominio 2 de Mellor et al. (2020) delimita T/HR/atmósfera/agua; Codeluppi et al. (2021) muestran que una ANN de 3 capas ocultas (32/8/3) gana a LSTM en complejidad de borde. Dos familias = dos hábitats del mismo zoo, no “cualquier recinto”.
- Archivos afectados: CONTEXTO, ES1, presentación, PROJECT_STATE, NODO_AMBIENTAL, agentes, cluster H, este registro.
- Hardware afectado: ninguno nuevo; firmware de inferencia es trabajo posterior (después del lazo de histéresis).
- Prueba asociada: las de `IA_BORDE.md` (RMSE, RAM, Wi-Fi down, sensor ERROR).
- Resultado: ES1 se reescribe con problemática zoológica + capítulo de digitalización con ANN.
- JUSTIFICACION_ACADEMICA_PENDIENTE: false (fichas cluster H; rangos de consigna por especie = no se fijan).



## TECH-010 --- Revisión del firmware de validación y MLP Búzios (11-10-2026)

- Alcance: revisión de código en `prototipo/firmware/{acuatico,terrestre}` y `prototipo/ml/runs/2026-10-09-buzios/`. Solo lectura; no se compiló ni se ejecutó nada (PlatformIO no instalado en la máquina de revisión). Estado: **presente en código, no probado en banco**.
- Hallazgo 1 (acuático): `sensors.cpp` usa `kPinDs` pero `pins.h` define `kPinDs18`. Por lectura, el build fallaría por identificador no declarado. Corrección pendiente (decisión de Pablo/Cursor); no se tocó el firmware.
- Hallazgo 2 (acuático): la turbidez se lee por el ADC interno en GPIO36 (coherente con PT_ACUATICO rev 1.0; ver TECH-012). No hay código de lectura externa en el firmware.
- Hallazgo 3 (terrestre): solo SHT30 (0x44). No hay SCD41 (0x62) en firmware aunque TECH-005 lo mapea (P1).
- Hallazgo 4 (MLP): la red no escribe GPIO; el ventilador lo decide la histéresis (`SET FAN <on> <off>`). El build de `src/` usa `ann_port.cpp`, un stub que siempre devuelve `valid=false`; `ann_forecast.cpp` (TFLM) no entra al build y TFLM no está en el repo. Inferencia en el módulo: PENDIENTE_VERIFICACION.
- Hallazgo 5 (MLP): entradas = 12 h × 5 variables + sin/cos hora y día = 64; salida 3 (T +1/+3/+6 h). Pesos en `firmware/terrestre/ann/model_data.h` (idéntico por SHA-256 al de la corrida). Entrenado con Open-Meteo de Búzios, exterior; viento y radiación no tienen sensor en AMB-V1 (se inyectan por comando `METEO`). TECH-006 (una salida, lecturas del recinto) no queda cubierto por este modelo base.
- Hallazgo 6: no hay BLE/Wi-Fi/NFC en ninguno de los dos firmware (solo serial 115200).
- Pines acuático (25/26/27/14, DS18B20 GPIO4, GPIO36, UART2 16/17 9600) y terrestre (21/22/25/26/27) coinciden con PINOUT.md. Electroválvula sola: GPIO14, sin lógica de flotador.
- Métricas existentes (solo en `metrics.json`, conjunto de prueba Búzios, no banco): RMSE MLP float 0,636/0,979/1,173 °C; int8 0,642/0,984/1,180 °C; modelo 6400 B. Memoria/arena en RAM: no medida (`kArenaBytes` 16 KiB es tope de compilación).
- Fail-safe presente en código: dato crítico inválido => salidas LOW; máx. 2 bombas; sin consigna de fábrica. Umbrales y timeout AE-04: PENDIENTE_VERIFICACION.
- JUSTIFICACION_ACADEMICA_PENDIENTE: true.

## TECH-011 --- Cotejo de compras reales AliExpress (5-10-2026) con el BOM (11-10-2026)

- Problema: el BOM y el presupuesto de piso (24 ago) estaban basados en cotizaciones, no en compras.
- Decisión: registrar las compras reales como sección separada en `hardware/bom/presupuesto-piso.md` §9, sin reemplazar los pisos ni inferir desgloses de precio.
- Hallazgos: ver §9 y CHANGELOG TECH-011. Mayor riesgo técnico: kit de resistencias 0603 frente a huella axial/1206 del plan; en la primera tanda (18 pedidos) no aparecían varias piezas; la segunda tanda (TECH-013) las cubre ; programador y fuente: ver TECH-014. Nota: los 18 pedidos no eran todo lo comprado; el total vigente son 27 pedidos, 338.812 CLP.
- Hardware afectado: BOM.csv no se modificó (huellas resueltas en TECH-015: PCB mixta axial/SMD). Flotador queda fuera por decisión de Pablo; BOM.csv no tiene línea de flotador (solo el checklist de compra lo lista).
- Estado: precios solo los de los pantallazos; lo demás [PENDIENTE: dato].
- JUSTIFICACION_ACADEMICA_PENDIENTE: true.

## TECH-012 --- Turbidez directa a GPIO36 (ADC1 interno) (11-10-2026)

- Decisión de Pablo: la turbidez se lee con el ADC1 interno del ESP32 (GPIO36, SENSOR_VP) a través del divisor 10k/15k + 10 µF. El nodo acuático no usa dispositivos I²C; el esquema conserva un conector I²C sin dispositivo asignado (propósito [PENDIENTE: confirmar con Pablo]). El I²C con dispositivos en uso solo existe en el terrestre (SHT30 0x44; SCD41 0x62 previsto).
- Firmware: la turbidez usa el ADC interno; no hay cambio de código.
- ADC1 (GPIO36) es compatible con Wi-Fi (ADC2 no lo es). Resolución efectiva ~9-10 bit: la turbidez es una magnitud relativa de tres estados, sin NTU absolutos.
- PENDIENTE_VERIFICACION: salida del módulo de turbidez 0-3,3 V tras el divisor (el módulo TS-300B es de 5 V); linealidad/ruido del ADC en GPIO36; atenuación ADC configurada en firmware.
- Documentos alineados: `presupuesto-piso.md`, `checklist-compra.md`, `PINOUT.md`, `HARDWARE.md`, `PROJECT_STATE.md`. Proteus y Word maestro intactos.
- JUSTIFICACION_ACADEMICA_PENDIENTE: true (ADC interno del ESP32 vs ADC externo).

## TECH-013 --- Segunda tanda de compras AliExpress (9 pedidos) y cotejo (11-10-2026)

- Hecho: 9 pedidos más del 5-10-2026 (#19–27, suma 91.309 CLP); total 27 pedidos = 338.812 CLP (§9 de hardware/bom/presupuesto-piso.md). Reemplaza la cifra de 18 pedidos / 247.503.
- Cubiertos ahora: turbidez TS-300B 5 V, tántalo 22 µF, SCD41, TVS P6KE15A, 1N5408, 1N5822, inductores CDRH127 33 µH, DS18B20 x2. Programador USB-UART y fuente: ver TECH-014. Electroválvula: la tiene Pablo.
- Discrepancias (huellas resueltas en TECH-015): TVS P6KE15A axial, Schottky 1N5822 axial, resistencias 1206 + 0805 FB aceptadas; kit 0603 sin uso. PCB mixta sin cambio de footprints.
- SCD41 comprado pero sin código en el firmware (no se modificó firmware).
- PENDIENTE_VERIFICACION: salida del TS-300B en 0–3,3 V tras divisor 10k/15k (TECH-012); Isat de CDRH127 33 µH frente al LM2596 discreto (TECH-007); corrientes de bombas y ventiladores; valores de los kits de resistencias.
- BOM.csv, Proteus, firmware y Word maestro intactos.
- JUSTIFICACION_ACADEMICA_PENDIENTE: true.

## TECH-014 --- Sin programador USB-UART; fuente 12 V 30 A; pedidos 5 y 22 (11-10-2026)

- Decisión de Pablo: no usará programador USB-UART; sale del proyecto y del BOM. El pedido #9 («placa de prueba/grabación ESP32») probablemente sirve para cargar el firmware a los WROOM-32E: PENDIENTE_VERIFICACION (no afirmado). UART0 (TXD0/RXD0, pines 35/34) sigue siendo el puerto de carga; medio de conexión al PC por confirmar.
- Fuente: conmutada 12 V 30 A 360 W (de Pablo), no 12 V 5 A. Corregido en BOM, checklist, plan de pruebas y presupuesto. El dimensionamiento de F1 no cambia (pico de diseño ~2,4 A; F1 5 A T acuático, 3 A T ambiental; fórmulas ya presentes en `auditoria-v2.1-cierre.md`). Cambia el riesgo de cortocircuito: con hasta 30 A disponibles la protección va en cada rama (fusible lento 5x20 por rama).
- PENDIENTE_VERIFICACION: valor de fusible por rama; corriente de cortocircuito frente al poder de corte del fusible de vidrio 5x20; calibre de cables y pistas; clasificación DC a 12 V del fusible 5x20 (típica 250 VAC); selector de red 220 V de la fuente.
- Piezas que posee Pablo, no compradas (valor de referencia USD, Alitools.io, 2026-10-11, sin envío/IVA/aduana, fuera del total de CLP 338.812): electroválvula 12 V 1/2" NC US$ 6,88 (en uso); flotador reed US$ 3,07 (no se usa); fuente 12 V 30 A US$ 21,42. Protoboard, Dupont, bornas, kit cerámico previo, HC-SR04: [PENDIENTE: precio].
- Pedido 5 (Elecset): 45.301 = 31.400 + envío 6.669 + impuestos 7.232; fusibles 5x20 lentos x2 kits (10.200) + kit resistencias SMD variante 1206 x4425 (21.200). Cubre el 1206 del plan; kit 0603 (#4) sin uso previsto. Pedido 22 (Love Chip): 8.024 = 1.378 + 6.646; 0805 1 % 3,92 k y 3,09 k, x100 c/u.
- Huella 0805 (FB del LM2596): valores coinciden con R16/R18 de BOM.csv y con `lm2596-discreto-v2.2.md`; potencia en R2 ~6 mW frente a 1/8 W; sin protoboard directo; soldable a mano. Aceptada en TECH-015 (PCB mixta; Proteus no se edita).
- Huellas aceptadas (TECH-015): TVS P6KE15A axial, Schottky 1N5822 axial, resistencias 1206 (kit #5) y 0805 en FB. SCD41 comprado sin código en firmware. BOM.csv, Proteus, firmware y Word maestro intactos.
- JUSTIFICACION_ACADEMICA_PENDIENTE: true (protección por rama con fuente de gran capacidad).


## TECH-015 --- Huellas mixtas aceptadas; cantidades de sensores; divisores; pruebas; I²C acuático (12-10-2026)

- Decisión de Pablo (2026-10-12): la PCB combina formatos axial y SMD tal como está en el diseño; **no se cambian footprints**. Quedan aceptadas: TVS P6KE15A axial, Schottky 1N5822 axial, resistencias 1206 (kit pedido 5, «libro 1206 4425 pzs 0R-20M») y 0805 en R16/R18 de FB (3,92 kΩ / 3,09 kΩ). Se quita «pendiente decisión de huella». Kit 0603 (pedido 4) sin uso previsto.
- Cantidades: una unidad de cada sensor (A02YYUW, SHT30, etc.); pedidos 8 y 12 = cantidad 1.
- Divisores de tensión: auditados por Cursor como **revisión de diseño** (no medición de banco); resultado: correctos. La verificación eléctrica real sigue **PENDIENTE**.
- Prueba real: pendiente hasta que lleguen componentes y placa. Prueba opcional en devkit (compilación, `ann_selftest`, SRAM, modo seguro sin sensores): todo **PENDIENTE**, sin resultados afirmados.
- Nodo acuático: no usa dispositivos I²C; el esquema conserva un conector I²C sin dispositivo asignado (propósito [PENDIENTE: confirmar con Pablo]). Alineado en `PINOUT.md` y TECH-012.
- Archivos afectados: este registro; `CHANGELOG.md`; `hardware/bom/presupuesto-piso.md` §9; `PROJECT_STATE.md`; `PINOUT.md` (y nota en TECH-012).
- Hardware afectado: ninguno nuevo; no se editan Proteus, firmware ni Word.
- JUSTIFICACION_ACADEMICA_PENDIENTE: true (huella mixta axial/SMD; conector I²C de reserva en acuático).

## TECH-016 --- Placa acuática dañada: reemplazo y puesta en marcha por etapas (13-11-2026)

- Fecha: 2026-11-13 (hecho el 12-11-2026)
- Problema: la placa del nodo acuático, que funcionaba, se limpió con IPA + agua destilada con jabón + agua destilada y se secó al sol 30–60 min. Al energizar con 12 V se quemó el fusible y salió humo cerca de C1 (electrolítico 25 V). Con un fusible más grande se quemaron las pistas de 12 V y GND entre el borne «FUENTE 12V» y C1, en ambas caras.
- Estado anterior: placa acuática armada y funcional, sin sensores conectados (solo sus resistencias, condensadores y conectores). C1, los condensadores de salida y el TVS midieron bien después del daño. El nodo ambiental, con la misma fuente, funcionó.
- Decisión: no reparar esa placa para el banco. Soldar una placa nueva (hay 5 de cada nodo). Medir 12 V–GND antes de soldar. Soldar y probar primero la entrada (borne, portafusible 5 A, D1, C1), luego los reguladores y sus voltajes, y al final los sensores. Revisar la franja de los tántalos (es +) y la polaridad de los electrolíticos. Limpiar solo con IPA 99 %; si se usa agua, secar en horno a 50–60 °C varias horas. Usar siempre el fusible de 5 A.
- Motivo técnico: la placa ya condujo un cortocircuito de entrada hasta quemar cobre. Subir el fusible empeoró el daño. La causa (humedad o jabón bajo componentes o borne, o polaridad invertida de fuente, C1 o D1) sigue `PENDIENTE_VERIFICACION`.
- Archivos afectados: este registro; `CONTEXTO.md`; `prototipo/CHANGELOG.md`; `prototipo/PROJECT_STATE.md`; `hardware/pruebas/incidente-nodo-acuatico-2026-11-12.md`; `hardware/pruebas/seguridad-banco.md`.
- Hardware afectado: la placa acuática dañada queda fuera de uso. Sin cambio de esquema, BOM, firmware ni Word maestro. Ideas no decididas para una revisión futura: pistas de entrada ≥ 2 mm o plano, diodo en serie o MOSFET de polaridad, marca de + y − en el borne.
- Prueba asociada: primer energizado de la placa nueva, por etapas, antes de AE-01 con sensores. No ejecutada.
- Resultado: procedimiento registrado. Causa del daño sin confirmar.
- JUSTIFICACION_ACADEMICA_PENDIENTE: false
