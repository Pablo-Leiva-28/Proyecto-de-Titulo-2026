# Hardware conocido y estado

## Acuático confirmado históricamente

-   Raspberry Pi 3B/3B+
-   HC-SR04
-   DS18B20
-   Sensor TDS
-   Sensor de turbidez
-   3 bombas sumergibles
-   módulos de relé
-   fuente 12 V / 30 A
-   step-down MODXL6009
-   diodos 1N4007
-   fusible 2 A
-   estanque principal + estanque de agua limpia + estanque residual

## Acuático por verificar

-   Sensor pH en montaje final
-   BTS7960
-   IRF3205
-   LM2596
-   batería LiFePO4

## Terrestre / ambiental

**Vigente (TECH-004):** `prototipo/docs/NODO_AMBIENTAL.md`.

- ESP32; 12 V → LM2596 5 V; IRLZ44N low-side (como V2.1).
- P0: SHT30 (plan B BME280) + ventilador 12 V.
- P1: SCD41 (plan B MH-Z19C original).
- P2 opcional: BME680 y/o BH1750.

Histórico superseded (no dibujar): DHT22, MH-Z19B genérico, MQ-135.

No está en `PROYECTO_PABLO_BASELINE.pdsprj`. Pinout = `PENDIENTE_VERIFICACION`.

No comprar ni cablear componentes marcados por verificar basándose
únicamente en la lista histórica de este documento.
