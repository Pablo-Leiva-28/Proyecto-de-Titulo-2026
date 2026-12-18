# Plan de pruebas (acuático V2.1 + sistema)

Cada ensayo demuestra un requisito de `hardware/requisitos.md`. Plantilla: skill hardware-electronica.  
Ambiental: `hardware/pruebas/plan-pruebas-amb.md`. Seguridad: `seguridad-banco.md`.  
Firmware: `prototipo/firmware/ARQUITECTURA.md`.

Instrumentos: multímetro, fuente 12 V 30 A (fusible por rama, TECH-014), USB desconectado con VIN.

| ID | Requisito | Ensayo | Pass/fail | Estado |
|---|---|---|---|---|
| AE-01 | HE-01…05 | Polaridad; 12 V; 6,00 V ±0,10; 5,00 V ±0,10; F1 en serie | rieles en rango sin bombas | pendiente |
| AE-02 | HF-03, HE-03 | 1 bomba ON; 2 ON; 3.ª inhibida | I por bomba ≤ 1 A (etiqueta); firmware niega 3 ON | pendiente |
| AE-03 | HI-02 | DS18B20 CRC; desconectar | ERROR/TIMEOUT, no freeze | pendiente |
| AE-04 | HI-01 | UART2 9600 hacia A02YYUW (GPIO16/17); desconectar; UART0 sigue programando | trama 0xFF+checksum o TIMEOUT; no usar UART0 | pendiente |
| AE-05 | HI-03 | Tres estados turbidez (clara / sucia / bloqueado) | ADC se mueve; **no** NTU absolutos | pendiente |
| AE-06 | HF-04 | GPIO bomba ON e I≈0 | OPEN_CIRCUIT | pendiente |
| AE-07 | HF-01 | Wi-Fi down 2 min | lazo de nivel/bombas sigue | pendiente |
| AE-08 | HF-06 | Consigna API fuera de límites | GPIO no sigue el paquete | pendiente |
| AE-09 | HF-03 | Válvula 12 V | I ≤ 0,8 A (etiqueta) | pendiente |
| SYS-01 | HF-08 | ANN ausente o NaN | histéresis intacta | pendiente ES3 |
| SYS-02 | HF-05 | NFC (si hay HW) | no hay stream de T por NFC | pendiente ES4 |

No hay PT de batería: HF-07 es diseño, no cobre.
