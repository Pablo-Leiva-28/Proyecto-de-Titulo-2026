# Nodo ambiental — especificación vigente (TECH-004)

**Para el agente `hardware-electronica`:** este archivo es la fuente de verdad del nodo ambiental. No reabrir DHT22 / MH-Z19B genérico / MQ-135. No editar `PROYECTO_PABLO_BASELINE.pdsprj` (ese cobre es el acuático). Dibujar una revisión **nueva**.

Fecha de congelado conceptual: **2026-08-24**.  
Registro: `TECH-004` en `prototipo/docs/TECH_DECISIONS.md`.  
Sensores (calidad vs histórico): `hardware/calculos/auditoria-sensores-upgrade.md`.  
Compra / piso: `hardware/bom/checklist-compra.md`, `hardware/bom/presupuesto-piso.md`.  
Papers (no buscar de nuevo para rediseñar): `referencias/notas/cluster-a-wsn-invernaderos.md`, `cluster-c-edge-failsafe.md`, `cluster-d-nodos-modulares.md`, `cluster-g-latinoamerica.md`.

El nodo **no está en Proteus**. Histórico “terrestre” en `HARDWARE.md` (DHT22, MH-Z19B, MQ-135) queda **superseded**.

---

## 1. Qué es (y qué no es)

Familia **terrestre de exhibición zoológica** (TECH-006): recinto de aire que simula en banco un hábitat seco del zoo. El zoológico **es** el alcance (aprobación docente 25 ago 2026). No abrir a laboratorios, bodegas ni cultivo.

No es:

- estación agroclimática de campo (suelo, viento, lluvia, pH, CE de Collado et al., 2021);
- el nodo acuático (nivel, turbidez, bombas, OD/pH);
- un invernadero de 5000 m²;
- control por MQTT/web de 220 V (Mamani et al., 2017: **rechazado**).

---

## 2. Arquitectura (igual que el acuático V2.1)

| Bloque | Decisión | No hacer |
|---|---|---|
| MCU | ESP32 DevKit (USB-C o Micro-USB) | Raspberry Pi como plataforma |
| Entrada | 12 V DC regulada, 5 A alcanza (ventiladores << bombas) | Cargador de auto 14,4 V |
| Riel lógica/sensores | LM2596 → **5,00 V** → VIN del DevKit; I²C a 3,3 V | 7805; alimentar sensores a 5 V si el chip es 3,3 V |
| Riel actuadores | **12 V** directo (ventiladores / extractor / PTC de banco) | Relé de 8 canales; 220 V |
| Drivers | IRLZ44N low-side, Rg 100 Ω, Rpd 100 kΩ, flyback 1N5408 (misma topología que PUMP/VALVE) | IRFZ44N (no logic-level) |
| Protección | Fusible en 12 V (valor **PENDIENTE_VERIFICACION** al medir I de ventiladores; no copiar 5 A T del acuático sin cálculo) | TVS 68 V (P6KE68A) |
| Control | **Local.** Caída de Internet / API / app / Wi-Fi no apaga el lazo | Actuar desde la nube |
| NFC | Solo trigger / identidad | Telemetría NFC |
| API clima | Referencia → límites locales → setpoint | API que enciende un GPIO |
| Diagnóstico | Módulo reemplazable (sensor, ventilador), no R/C del PCB | “Autodetección” de resistencias |

Pinout GPIO: **no asignado**. No inventar pines. Al dibujar: silkscreen del DevKit del lote + `PENDIENTE_VERIFICACION` hasta ERC. I²C típico DevKitC SDA=21 / SCL=22 es **propuesta**, no congelada.

---

## 3. Variables y BOM de sensores

Prioridad: lo que los papers de recinto realmente usan (T, HR; VPD derivado) + lo que el título puede diagnosticar (bus digital).

| Prioridad | Variable | Sensor vigente | En vez de (histórico) | Diagnóstico mínimo | Nota de papers |
|---|---|---|---|---|---|
| **P0 — obligatorio** | Temperatura y HR del aire | **SHT30** I²C (plan B: **BME280** 3,3 V) | DHT22 / DHT11 / AM2301 | NACK/timeout I²C, CRC/status, fuera de rango, congelado | Ferentinos et al. (2017): heterogeneidad hasta 3,3 °C y 9 % HR → no un solo punto “verdad absoluta”. Shamshiri et al. (2018): consignas T, HR, **VPD**. |
| **P0 — firmware** | VPD | Calculado de T y HR | Chip extra | Mismos fallos que SHT/BME | No comprar sensor de VPD. Fórmula y rangos de consigna: `PENDIENTE_VERIFICACION` (PDF Shamshiri no leído). |
| **P1 — si hay presupuesto** | CO₂ | **SCD41** I²C (plan B: **MH-Z19C original** Winsen) | MH-Z19B genérico; **nunca MQ como CO₂** | Timeout I²C/UART, ppm inválido, congelado | Recinto cerrado = ventilación/ocupación, no enriquecimiento de invernadero. ABC a 400 ppm **apagada** en recinto sucio (`PENDIENTE_VERIFICACION` del comando al comprar). |
| **P2 — opcional** | VOC / IAQ | **BME680** I²C **o nada** | MQ-135 | Timeout I²C | Informe: **índice IAQ/VOC**, no ppm de NH₃. Si aprieta presupuesto: omitir. |
| **P2 — opcional** | Iluminancia | **BH1750** I²C | — | Timeout I²C | Mamani et al. (2017) lo usan; útil en cultivo de banco, no en sala técnica. |

**Bus:** un I²C 3,3 V compartido (SHT30 + SCD41 + BME680 + BH1750). Verificar colisión de direcciones al comprar (`PENDIENTE_VERIFICACION` del lote). Pull-ups: las del módulo o 4,7 kΩ a 3,3 V, no a 5 V.

**No en este nodo:** DHT22, DHT11, MQ-135, MH-Z19B clon, suelo, viento, lluvia, pH, CE, OD, HC-SR04, bombas, válvula, 220 V.

**Distribución:** un nodo de banco en HIPI02. La arquitectura admite un segundo nodo (Ferentinos: no fiarse de un único sensor). No fingir un invernadero comercial.

---

## 4. Actuadores (banco)

| Prioridad | Actuador | Eléctrico | Fail-safe (política, no umbral numérico) |
|---|---|---|---|
| **P0** | Ventilación (ventilador 12 V 80–120 mm) ×1 | Low-side IRLZ44N, riel 12 V, I **PENDIENTE** (etiqueta) | Si el sensor P0 está ERROR: estado seguro = ventilación ON o OFF según riesgo térmico; **no** dejar el último comando de la app. Política exacta al implementar: `PENDIENTE_VERIFICACION` + prueba. |
| **P1** | Extracción ×1 | Igual | Recinto con CO₂: extraer si el lazo local lo pide. |
| **P2** | Calefacción de banco (PTC 12 V baja potencia o lámpara cerámica chica) | Igual; **no** calefactor 220 V | Límite de T máxima local siempre gana a la API. |
| **No** | Humidificación / iluminación de potencia | — | Alcance futuro. BH1750 no implica dimmer. |

Máximo de actuadores ON a la vez: **PENDIENTE** al medir corriente (el acuático limita 2 bombas; aquí la corriente es menor, pero hay que calcular fusible).

---

## 5. Control local y simulación climática

1. Sensores → diagnóstico → si OK, lazo local (ON/OFF o histéresis). Umbrales de T/HR/CO₂: **no inventar**; `PENDIENTE_VERIFICACION` (Shamshiri PDF + ensayo de banco).
2. App / API / perfil climático: solo **proponen** setpoint.
3. Capa de límites del nodo: recorta o descarta. Nunca GPIO directo desde MQTT.
4. Watchdog del MCU: si el firmware se cuelga, reset; actuadores a estado seguro en arranque (OFF hasta primera lectura válida, salvo política explícita documentada).
5. Wi-Fi caído: el lazo sigue con el último setpoint **validado** localmente.

Contraste académico (ya fichado, no reabrir):

| Trabajo | Qué tomar | Qué no copiar |
|---|---|---|
| Ferentinos et al., 2017 | T+HR; nodos distribuidos | Un solo sensor como clima del recinto |
| Shamshiri et al., 2018 | T, HR, VPD como lenguaje de consigna | Rangos de tomate como si fueran de este recinto (PDF no leído) |
| Shi et al., 2016 | Lazo en el borde | — |
| Mikhaylov 2014/2017 | Núcleo + módulos | Afirmar IEEE 1451 |
| Mamani et al., 2017 | Recinto chileno; BH1750 opcional | Alto voltaje desde la web; MQ-135 como calidad de aire |
| Collado et al., 2021 | Continuidad IoT de recinto | 8 variables de campo + nube como control |
| Săcăleanu et al., 2024 | Sensor + actuador | Comandos de actuación por Internet |
| Lee et al., 2024 | — | IA en el lazo (fuera de alcance) |
| Delgoda / Mazar | Clima externo como disturbio | Pronóstico que manda el relé |

---

## 6. Qué debe entregar `hardware-electronica`

Estado 2026-08-24 (TECH-005): cálculo, IEC AMB-V1, BOM y plan de ensayos **entregados** en `hardware/`. Falta dibujar `PROYECTO_PABLO_AMB_V1.pdsprj` y ejecutar AMB-01… en banco.

Orden original: **auditoría de requisitos (este archivo) → cálculo alimentación/actuadores → pinout propuesto marcado PENDIENTE → esquema nuevo (no baseline) → BOM → ensayos**. No papers.

1. Cálculo en `hardware/calculos/` (I 12 V, fusible, disipación MOSFET, pull-ups I²C, nivel 3,3 V).
2. Esquema IEC y/o Proteus **copia nueva** (`PROYECTO_PABLO_AMB_V1.pdsprj` o el nombre de revisión que usen). Baseline acuático intacto.
3. BOM con columnas del skill (ref, valor, footprint, mpn, fabricante, proveedor, qty, second_source, notas).
4. `TECH-XXX` de cada cambio de cobre/firmware.
5. Pruebas en `hardware/pruebas/` o `prototipo/tests/`: timeout I²C, ventilador ON + 0 A, Wi-Fi down y lazo sigue, API no mueve GPIO.
6. Completar `hardware/justificacion-circuito.md` con **números**, no citas. Citas = `informe-academico`.

No cerrar umbrales °C / %HR / ppm ni pinout sin medida o datasheet del lote.

---

## 7. Alcance HIPI02 vs más adelante

| Ahora (banco / ES2–ES3) | Después (título, no este cobre) |
|---|---|
| P0 + 1 ventilador + fail-safe de red | Segundo nodo (heterogeneidad Ferentinos) |
| P1 SCD41 si entra en el carrito | Humidificación, iluminación de potencia |
| P2 BME680 / BH1750 opcionales | LiFePO4 (medir consumo primero) |
| Un recinto de mesa | NFC (ES4) |

Mínimo defendible en oral: **SHT30 o BME280 + un ventilador 12 V + control local**. Sin eso no hay nodo ambiental.
