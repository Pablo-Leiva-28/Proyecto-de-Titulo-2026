# Contexto del proyecto de título

Documento vivo. Los agentes lo leen antes de diseñar, entrenar o redactar.

## Identificación

| Campo | Valor |
|---|---|
| Título tentativo | Plataforma modular de monitoreo y control ambiental de recintos zoológicos, con diagnóstico local y red neuronal de baja complejidad en el borde |
| Universidad | INACAP |
| Área | Electricidad, Electrónica y Telecomunicaciones |
| Carrera | Ingeniería Electrónica y Sistemas Inteligentes |
| Asignatura hito | Proyecto de Ingeniería en Sistemas Electrónicos (HIPI02) |
| Estudiante | Pablo Esteban Leiva Jofré |
| Académico guía / co-guía | Leonardo Marcelo Augusto Moya Romero (guía) |
| Mandante | Institución / operador zoológico (**aprobado por el docente**, 25 ago 2026; recorte: no abrir a otros recintos) |
| Ciudad / año | Santiago − Chile · 2026 |
| Norma de citas ES1–ES4 | APA 6.ª (plantilla institucional) |
| Norma interna de fichas | BibTeX en `referencias/bib/` (convertir a APA al pegar) |
| Idioma del informe | Español académico |
| Baseline importado | `prototipo/` ← PROTOTIPO_TITULO_CURSOR_v3 (2026-08-20) |

## Problema

En un recinto zoológico el animal no puede abandonar un ambiente con temperatura, humedad, atmósfera o agua inadecuadas (Dominio 2 del modelo de cinco dominios; Mellor et al., 2020). Muchas exhibiciones reúnen zona terrestre y estanque en **un solo recinto**. El control IoT suele telemetrar a la nube o actuar desde la web; si cae la red, el lazo se pierde. Este título ataca **solo** las condiciones ambientales de **ese** recinto de exhibición (aire y agua), con dos nodos (no dos recintos), control local y una red neuronal de baja complejidad en el borde.

El prototipo previo acuático funcionó, pero el pinout, el BOM final y el firmware exacto no están todos recuperados. El Proteus `PROYECTO_PABLO_BASELINE.pdsprj` es la referencia primaria del circuito acuático.

## Objetivos

- **General:** Diseñar e implementar una plataforma de dos nodos ESP32 para monitorear y controlar las condiciones ambientales de **un** recinto zoológico de exhibición que incluye zona terrestre y estanque, con control local autónomo, diagnóstico de módulos y una ANN/MLP en el borde.
- **Específicos:**
  1. Congelar y auditar el baseline eléctrico acuático y el circuito documental ambiental (Proteus + pinout + BOM).
  2. Incorporar autodiagnóstico de sensores y actuadores reemplazables (no de microcomponentes).
  3. Garantizar fail-safe y watchdog con control local aunque fallen Internet, API, app o Wi-Fi.
  4. Integrar una red neuronal de baja complejidad (MLP/ANN) en el ESP32 para pronóstico de temperatura de recinto, con métrica frente a un lazo de histéresis.
  5. Supervisión por app: NFC solo identifica/dispara; datos por BLE o Wi-Fi. API meteorológica como referencia, nunca actuador.

El respaldo LiFePO4 queda como diseño (cálculo), no como cobre prometido en ES3.

## Alcance y no-alcance

- **Incluye:** **un** recinto de exhibición con zona terrestre y estanque (configuración frecuente en zoológicos); dos nodos ESP32 (aire y agua) sobre **ese** recinto, no dos exhibiciones distintas; hardware; firmware; ANN en el borde; comunicaciones; app; diagnóstico; fail-safe; memoria de título. Banco que **simula** ese recinto (no un zoo real este semestre).
- **Excluye:** abrir el mandante a laboratorios, bodegas, cultivo u “cualquier recinto”; visión/audio/wearables de animales; Dominios 1, 3, 4 y 5 de Mellor (nutrición, clínica, conducta, estado mental); NFC como telemetría; API o NN que accionen hardware sin límites locales; LSTM/CNN como primer modelo; rediseñar desde cero sin validar el baseline.

## Restricciones

- Presupuesto: orden de magnitud en `hardware/bom/presupuesto-piso.md` (verificar al comprar)
- Alimentación: 12 V de entrada confirmada en Proteus; rieles 6 V y 5 V (LM2596); ESP32 a 3.3 V
- Batería: objetivo de diseño; LiFePO4 histórica = `PENDIENTE_VERIFICACION`
- Plataforma: ESP32 (Proteus). Raspberry Pi 3B/3B+ es historia del prototipo acuático, no plataforma final
- Control crítico: siempre local. La ANN asesora; no es el único camino al GPIO

## Hipótesis o pregunta de investigación

Una arquitectura de dos nodos en **un** recinto (zona terrestre y estanque) con diagnóstico funcional, fail-safe local y una ANN de baja complejidad en el ESP32 puede mantener las condiciones ambientales de esa exhibición de banco sin perder el lazo ante fallo de red o de un sensor crítico, y el pronóstico neuronal mejora una métrica medible respecto de un umbral if-else.

## Decisiones ya tomadas

| Fecha | Decisión | Motivo | Fuente |
|---|---|---|---|
| 2026-08-20 | Proteus baseline es la verdad del circuito, no los pinouts históricos A/B | Capturas reales del esquema | `prototipo/docs/BASELINE_PROTEUS.md` |
| 2026-08-20 | Dos familias de nodo: ambiental y acuático | Modularidad, no un solo sector | `prototipo/PROJECT_STATE.md` |
| 2026-08-20 | NFC = trigger; BLE/Wi-Fi = datos | NFC no sirve como canal de telemetría | `prototipo/README_AGENT.md` |
| 2026-08-20 | API clima = referencia, no actuador | Seguridad / límites locales | `prototipo/docs/ARCHITECTURE.md` |
| 2026-08-20 | Diagnóstico de módulos reemplazables, no de R/C del PCB | Mantenibilidad | `prototipo/PROJECT_STATE.md` |
| 2026-08-24 | Nodo ambiental: SHT30 (BME280) + ventilación local; SCD41 P1; no DHT22/MQ-135; no dibujar en el baseline Proteus | Papers de recinto (T/HR/VPD) + diagnóstico I²C + fail-safe (no web 220 V) | `prototipo/docs/NODO_AMBIENTAL.md` TECH-004 |
| 2026-08-24 | AMB-V1: F1 3 A T; LDO 3,3 V dedicado a sensores; I²C SHT30+SCD41; drivers 12 V IRLZ44N | Datasheets Sensirion/Bosch/ROHM (pico SCD41 205 mA; no 3V3 DevKit) | `hardware/calculos/nodo-ambiental-v1.md` TECH-005 |
| 2026-08-25 | Alcance = **un** recinto de exhibición con zona terrestre y estanque (dos nodos = dos medios, no dos recintos). ANN/MLP en el borde. Docente aprobó la idea con recorte | Pedido oral 25 ago 2026 + ajuste de relato (un recinto, no dos exhibiciones) | `informe/es1/ajuste-docente-2026-08-25.md` TECH-006; `prototipo/docs/IA_BORDE.md` |
| 2026-09-02 | Buck acuático V2.2 = LM2596 discreto (CI+L+Schottky+divisor), no módulo 4 pines en PCB | Datasheet TI SNVS124G Fig. 9-13; protoboard puede seguir módulo | `hardware/calculos/lm2596-discreto-v2.2.md` TECH-007 |
| 2026-09-14 | Nivel acuático = A02YYUW UART2 GPIO16/17 a 3,3 V; HC-SR04 GPIO5/18 superseded en PT_ACUATICO rev 1.0 | Cobre 14-sep + auditoría de sensores; UART0 queda para programar | `prototipo/docs/PINOUT.md` TECH-009 |
| 2026-11-13 | La placa acuática dañada el 12-11 se reemplaza. Causa sin confirmar. Puesta en marcha por etapas y fusible de 5 A. Ideas de PCB (pistas, polaridad) sin cambio de cobre | Nota de Gregor. La placa funcionaba antes de la limpieza. El nodo ambiental aguantó la misma fuente | `hardware/pruebas/incidente-nodo-acuatico-2026-11-12.md` TECH-016 |

## Estado actual

- Hardware: `D:\PT\PT_ACUATICO.pdsprj` y `PT_AMBIENTAL.pdsprj` rev 1.0 (14-sep): bucks discretos + WROOM. Pinout nivel = A02YYUW UART2 (TECH-009). Baseline `PROYECTO_PABLO_BASELINE.pdsprj` intacto. AE-* no ejecutados.
- Banco (12-11-2026, nota de Gregor del 13-11): la placa acuática armada funcionaba, se limpió con IPA y agua con jabón, y al energizar a 12 V se quemó el fusible y luego las pistas de 12 V y GND junto a C1. Causa `PENDIENTE_VERIFICACION` (humedad/jabón o polaridad). Decisión: soldar otra placa (quedan 5 de cada nodo) y energizar por etapas con fusible de 5 A. El nodo ambiental, con la misma fuente, funcionó. Detalle: `hardware/pruebas/incidente-nodo-acuatico-2026-11-12.md` (TECH-016).
- Informe HIPI02: idea **aprobada** (25 ago 2026). **Word maestro (no editar):** `C:\Users\pablo\Downloads\Informe Pablo Leiva.docx`. Cualquier cambio se hace en una **copia**. Borrador interno: `informe/es1/informe-conceptual.md`. Resultados de banco: no afirmar.
- Borrador interno 01–09 y estado del arte: no son la plantilla que se carga al AAI
- Presentación de idea: `informe/presentacion-idea.md` (contenido ES1; la presentación formal es ES4)
- Referencias: 32 obras con DOI (ronda 2026-08-23); fichas en `referencias/notas/cluster-*.md`; casi todo metadatos; PDF leído en extracto: Mamani 2017 y Chaparro 2021
- Código: `prototipo/firmware/`, `backend/`, `frontend/` aún placeholders. Red: agente `ia-borde`; `prototipo/ml/` sigue sin script hasta el CSV de banco (IMP-09).
