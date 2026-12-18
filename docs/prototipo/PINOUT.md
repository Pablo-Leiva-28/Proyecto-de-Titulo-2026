# Pinout recuperado

## Nodo ambiental AMB-V1 — propuesta (no congelada)

Fuente: `hardware/calculos/nodo-ambiental-v1.md` (TECH-005).  
Hasta silkscreen del DevKit del lote + ERC Proteus: **PENDIENTE_VERIFICACION**.  
No fusionar con las revisiones A/B de Raspberry Pi.

| Función | GPIO propuesto | Evitar |
|---|---|---|
| I²C SDA | 21 | — |
| I²C SCL | 22 | — |
| FAN1 ventilación | 25 | GPIO0, 2, 12, 15 (strapping) |
| FAN2 extracción | 26 | GPIO5 (strapping; acuático V2.1 era TRIG; PT_ACUATICO rev 1.0 ya no usa GPIO5) |
| HEAT PTC (P2) | 27 | — |
| VIN | 5 V del LM2596 | pin 5 V USB = NC |
| Sensores VDD | U4 3,3 V | 3V3 del DevKit |

## Nodo acuático PT_ACUATICO rev 1.0 — WROOM (TECH-009)

Fuente: hoja C de `D:\PT\PT_ACUATICO.pdsprj` (14-09-2026). Datasheet Espressif WROOM-32E v2.1 Table 3.  
Hasta silkscreen del lote + ficha del ultrasonido: **PENDIENTE_VERIFICACION**.  
V2.1/V2.3 (HC-SR04 GPIO5/18 + divisor 10 k/20 k) queda **superseded** en este cobre. El baseline `PROYECTO_PABLO_BASELINE.pdsprj` no se edita.

| Función | Pin módulo | GPIO / net |
|---|---|---|
| 3V3 | pin 2 | LDO AMS1117 desde `VCC_5V` |
| EN | pin 3 | 10 kΩ a 3V3, 1 µF a GND |
| Turbidez ADC | pin 4 SENSOR_VP | GPIO36 |
| PUMP1…3 / VALVE | IO25/26/27/14 | 25, 26, 27, 14 |
| DS18B20 | IO4 | 4 |
| A02YYUW TX (sensor → MCU) | IO16 pin 27 | GPIO16 = UART2 RX |
| A02YYUW RX (MCU → sensor) | IO17 pin 28 | GPIO17 = UART2 TX |
| Boot | IO0 | 10 kΩ a 3V3 |
| UART prog. | TXD0 / RXD0 pines 35/34 | GPIO1 / GPIO3 |
| IO5 / IO18 | — | **NC** (ya no TRIG/ECHO) |

Header A02YYUW (4 pines, captura hoja C): 1 = `3V3`, 2 = `GND`, 3 = `GPIO_17`, 4 = `GPIO_16`. En SEN0311 (wiki DFRobot): 1 VCC, 2 GND, 3 RX, 4 TX. Cable 1:1 solo si el lote es ese pinout. VCC = `3V3`, **nunca** `VCC_5V` en este esquema. Firmware: UART2 9600 8N1; no usar UART0 para el sensor.

No inyectar 5 V en el pin 3V3 del módulo. No fusionar con revisiones A/B de Raspberry Pi.


## Revisión A --- Raspberry Pi

-   HC-SR04 TRIG: BCM GPIO23
-   HC-SR04 ECHO: BCM GPIO24
-   Intervalo de lectura documentado: 2 s

## Revisión B --- documentación posterior

-   HC-SR04 TRIG: GPIO5
-   HC-SR04 ECHO: GPIO6
-   DS18B20: GPIO12
-   I2C SDA: GPIO2
-   I2C SCL: GPIO3
-   Relé IN1 / llenado: GPIO13
-   Relé IN2 / filtrado: GPIO19
-   Relé IN3: GPIO26
-   Relés: activos en LOW

## Advertencia

Las revisiones A/B de Raspberry Pi son históricas e incompatibles entre sí. El pinout **vigente** del cobre ESP32 es la tabla PT_ACUATICO rev 1.0 / AMB-V1 de arriba. No fusionar A, B y el WROOM.


I²C acuático (TECH-015): el nodo no usa dispositivos I²C; la hoja del esquema conserva un conector I²C sin dispositivo asignado (propósito [PENDIENTE: confirmar con Pablo]).

## Turbidez (vigente, TECH-012)

Turbidez directa al ADC1 del ESP32 en GPIO36 (SENSOR_VP) con divisor 10k/15k + 10 µF (I²C acuático: ver nota TECH-015 arriba). PENDIENTE_VERIFICACION: rango real 0-3,3 V del módulo de turbidez a la salida del divisor.
