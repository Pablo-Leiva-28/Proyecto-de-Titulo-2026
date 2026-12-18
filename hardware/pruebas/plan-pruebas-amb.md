# Ensayos nodo ambiental AMB-V1

Cada ensayo demuestra un requisito de `hardware/requisitos.md` (sección ambiental) y de TECH-004.  
No se cierran umbrales °C / %HR / ppm aquí.

Instrumentos mínimos: multímetro, fuente 12 V, USB del PC **desconectado** cuando VIN=5 V.

| ID | Qué se demuestra | Pass/fail | Estado |
|---|---|---|---|
| AMB-01 | Polaridad / rieles | 12 V tras F1; 5,00 V ±0,10; 3,30 V ±0,10 en U4 | pendiente banco |
| AMB-02 | Ripple SCD41 | VDD_SCD < 30 mVpp con Wi-Fi TX | pendiente |
| AMB-03 | Scan I²C | ACK en 0x44 y 0x62; no NACK permanente | pendiente |
| AMB-04 | Timeout I²C | desconectar SHT30 → ERROR módulo, no freeze | pendiente |
| AMB-05 | Ventilador ON + 0 A | GPIO ON y I≈0 → OPEN_CIRCUIT | pendiente |
| AMB-06 | MOSFET | VDS(on) < 0,15 V con fan ON | pendiente |
| AMB-07 | Wi-Fi down | lazo local sigue; último setpoint validado | pendiente |
| AMB-08 | API no mueve GPIO | consigna ilegal no enciende FAN | pendiente |
| AMB-09 | ASC | tras init, ASC disabled (0x2313 lee 0) | pendiente |
| AMB-10 | Arranque seguro | fans OFF hasta 1.ª lectura P0 OK | pendiente |

Detalle reproducible: `hardware/pruebas/AMB-01-rieles.md` … (plantilla abajo en cada archivo).
