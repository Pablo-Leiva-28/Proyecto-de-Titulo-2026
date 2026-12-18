# Ensayo AMB-01: rieles de alimentación

Setup e instrumentos: fuente 12 V regulada, F1 3 A T insertado, tester. ESP32 **sin** USB. Sin ventiladores conectados en el primer paso.

Magnitud, unidad, tolerancia:

- VCC_12V (cátodo Drev a GND): 11,2–12,6 V (Vf Schottky)
- VCC_5V: 5,00 V ± 0,10 V
- VCC_SENS_3V3: 3,30 V ± 0,10 V
- 3V3 del DevKit: ~3,3 V (no se usa para sensores)

Pasos:

1. Polaridad inversa 1 s (o diodo en anti): no debe circular; F1 intacto.
2. Polaridad correcta, vacío: medir los tres rieles.
3. Ajustar trimpot LM2596 a 5,00 V **antes** de conectar VIN del ESP32 si el módulo viene desajustado.

Criterio pass/fail: las tres tensiones en tolerancia; encapsulado LM3 y U4 tocables (< ~50 °C al tacto en vacío).

Riesgo de seguridad: 12 V, no 220 V. No cortocircuitar C1 cargado.
