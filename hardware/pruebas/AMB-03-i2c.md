# Ensayo AMB-03 / AMB-04: I²C presente y timeout

Setup: AMB-01 pasado. Cables SDA/SCL/GND/3V3 SENS al SHT30 (y SCD41 si está). Firmware de scan + lectura con CRC. Bus 100 kHz.

Magnitud: dirección 7 bit, ACK/NACK, CRC.

Pasos:

1. Scan: debe aparecer **0x44** (SHT30 ADDR=GND) y **0x62** (SCD41). P2: 0x76 y/o 0x23 si montados.
2. Lectura SHT30 con CRC válida; T y HR dentro del rango eléctrico del chip (−40…125 °C, 0…100 %HR). No comparar aún con consigna de recinto.
3. Desenchufar SHT30 con el nodo corriendo: NACK o timeout en < 2 s → estado módulo **ERROR** / **DISCONNECTED**. El firmware no debe colgarse. Actuadores a política de arranque (OFF hasta P0 válido), no al último comando de la app.

Criterio pass/fail: (1) y (2) OK; (3) detecta ausencia sin watchdog reset continuo.

Riesgo: no alimentar el módulo a 5 V.
