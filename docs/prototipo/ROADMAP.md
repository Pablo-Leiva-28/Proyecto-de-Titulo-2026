# Roadmap actualizado

## Fase 0 — Recuperar material
Obtener:
- proyecto Proteus;
- código fuente;
- librerías;
- fotos;
- BOM;
- capturas;
- notas de funcionamiento.

## Fase 1 — Baseline
- reproducir circuito;
- validar pinout;
- ejecutar código original;
- comprobar funciones;
- etiquetar `BASELINE_V1`.

## Fase 2 — Auditoría eléctrica
Revisar:
- tensiones;
- corrientes;
- tierras;
- fuentes;
- protecciones;
- relés/drivers;
- inductancias;
- ADC;
- filtrado;
- separación potencia/señal.

## Fase 3 — Modularización
Separar:
- alimentación;
- controlador;
- sensores;
- actuadores;
- diagnóstico;
- comunicaciones.

## Fase 4 — Diagnóstico de sensores
Implementar detección de:
- desconexión;
- timeout;
- valor inválido;
- lectura congelada;
- fuera de rango.

## Fase 5 — Feedback de actuadores
Evaluar e incorporar:
- sensado de corriente;
- confirmación de movimiento/flujo/efecto cuando aplique.

## Fase 6 — Fail-safe y watchdog
- estados seguros;
- watchdog;
- recuperación tras reinicio;
- configuración válida persistente.

## Fase 7 — Respaldo energético
- clasificar cargas;
- medir/calcular consumo;
- definir autonomía;
- diseñar UPS DC / conmutación;
- seleccionar batería;
- monitorear batería;
- probar corte real.

## Fase 8 — Nodo ambiental

Spec congelada: `prototipo/docs/NODO_AMBIENTAL.md` (TECH-004). Completar/validar contra esa spec, no contra DHT22/MQ-135:

- ESP32 + 12 V + LM2596 5 V + IRLZ44N;
- P0 temperatura/HR (SHT30 o BME280) + ventilación;
- P1 CO₂ (SCD41);
- P2 opcional calidad de aire (BME680 como índice) / BH1750;
- fail-safe local; API no actúa.

## Fase 9 — NFC + App
- NFC como trigger;
- BLE/Wi-Fi;
- telemetría;
- configuración;
- diagnósticos.

## Fase 10 — Motor climático
- integrar API;
- perfiles;
- límites;
- simulación en vivo;
- demo acelerada.

## Fase 11 — Validación
- sensores;
- actuadores;
- diagnóstico;
- fallos;
- pérdida de red;
- pérdida de Internet;
- pérdida de API;
- corte eléctrico;
- autonomía;
- reconexión;
- operación prolongada.

## Fase 12 — Optimización
- reducir consumo;
- simplificar circuito;
- mejorar protección;
- evaluar MOSFET vs relé;
- conectores;
- PCB;
- mantenibilidad.

## Fase 13 — Congelar prototipo de tesis
Etiquetar versión final, BOM, esquema, firmware, app y protocolo.
