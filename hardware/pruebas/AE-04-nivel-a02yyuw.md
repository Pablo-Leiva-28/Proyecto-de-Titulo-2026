# Ensayo AE-04: nivel A02YYUW (UART2)

Demuestra HI-01 (TECH-009). No mide cm absolutos.

## Setup e instrumentos

- Nodo acuático PT_ACUATICO rev 1.0, USB-UART en header UART0 (TXD0/RXD0). Medio de conexión al PC: PENDIENTE_VERIFICACION (Pablo no usará programador USB-UART, TECH-014).
- A02YYUW (SEN0311 o lote equivalente) en header 4 pines: 1 `3V3`, 2 GND, 3 GPIO17, 4 GPIO16.
- Fuente 12 V; USB de programación **cruzado** (TX adaptador → RXD0).
- Firmware: UART2 9600 8N1, RX=GPIO16, TX=GPIO17. UART0 no se abre hacia el sensor.

## Magnitud, unidad, tolerancia

- Trama: cabecera `0xFF`; checksum = (Header + DATA_H + DATA_L) & 0xFF (wiki SEN0311).
- Timeout si no hay trama en **PENDIENTE_VERIFICACION** del firmware (no inventar ms aquí).
- VCC del sensor = `3V3` (no 5 V).

## Pasos

1. Con UART0, cargar firmware y comprobar que el download sigue funcionando.
2. Alimentar el nodo por VIN (USB de datos puede quedar para log en UART0).
3. Con sensor conectado: deben llegar tramas `0xFF` con checksum válido. Distancia en mm = DATA_H×256+DATA_L; **no** afirmar NTU ni consigna.
4. Desconectar el header: el nodo marca TIMEOUT/ERROR de nivel, no congela el último valor, **no** mueve bombas por un dato viejo.
5. Reconectar: vuelve a haber tramas. UART0 de programación sigue respondiendo.

## Criterio pass/fail

- Pass: (3) + (4) + (5). UART0 no queda mudo.
- Fail: TX 5 V al GPIO; firmware en UART0 hacia el sensor; header 1:1 con un lote distinto de VCC–GND–RX–TX; silencio con SEN0311 bien cableado y 3,3 V.

## Riesgo de seguridad

Agua y 12 V: no tocar bombas con las manos en el estanque. Si el lote es A02YYT u otro pinout, no cablear 1:1: `PENDIENTE_VERIFICACION` de la ficha.
