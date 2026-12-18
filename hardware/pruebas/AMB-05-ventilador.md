# Ensayo AMB-05 / AMB-06: ventilador y MOSFET

Setup: FAN1 en riel 12 V, Q1 cableado. Tester en serie en el + del ventilador. GPIO25 (propuesto) a 3,3 V lógico ON.

Magnitud: I_fan (A), VDS(on) (V).

Pasos:

1. GPIO OFF: I < 5 mA (solo fugas). MOSFET frío.
2. GPIO ON: I en el rango de la **etiqueta** del ventilador (±20 %). VDS(on) = V(drain) respecto GND < **0,15 V**.
3. Desconectar el ventilador con GPIO ON: I ≈ 0 → el firmware debe marcar **OPEN_CIRCUIT** (cuando exista el diagnóstico). Hasta entonces, anotar a mano.

Criterio pass/fail: (1)(2) eléctricos. Si VDS(on) ≥ 0,15 V a 3,3 V de gate: no insistir con IRLZ44N; cambiar a NMOS especificado a 2,5–4,5 V.

Riesgo: aspas. Dedos fuera del disco.
