# Baseline Proteus recuperado

`PROYECTO_PABLO_BASELINE.pdsprj` y sus capturas son desde ahora la referencia primaria del circuito recuperado. Los pinouts históricos quedan sólo como contexto.

## Confirmado visualmente
- Entrada 12 V; portafusible rotulado 10 A; C1 2200 uF; D1 P6KE68A.
- LM2596 para VCC 6 V y LM2596 para VCC 5 V.
- ESP32 DevKit.
- PUMP1: GPIO25, IRLZ44N, 100 ohm gate, 100 kohm pull-down, 1N5408, 6 V.
- PUMP2: GPIO26, misma topología, 6 V.
- PUMP3: GPIO27, misma topología, 6 V.
- VALVE: GPIO14, IRLZ44N, 100 ohm gate, 100 kohm pull-down, 1N5408, 12 V.
- HC-SR04: 5 V; GPIO5/GPIO18; divisor 20 kohm / 10 kohm visible.
- DS18B20: GPIO4, 3.3 V, pull-up 4.7 kohm.
- Turbidez: 5 V, señal a GPIO36; R12 1 kohm y C9 100 uF visibles.
- Masa común rotulada GND ESTRELLA.

## Regla de trabajo
No modificar el baseline hasta abrirlo en Proteus, comprobar que carga, recuperar el firmware original cuando esté disponible y crear una copia versionada.
