# Seguridad de banco (12 V + agua + MCU)

Aplica a ES2 (filosofía) y ES3 (puesta en marcha). No es un estudio HAZOP de zoológico.

## Reglas no negociables

1. **No 220 V** en el proto. Mamani et al. (2017) se rechaza como gobernanza y como tensión.
2. USB del PC **desconectado** cuando VIN = 5 V desde el buck (esquema deja 5 V USB en NC).
3. Corriente de bombas y ventiladores **no** por las pistas del protoboard: cables a la fuente / MOSFET.
4. Fusible **en serie** en 12 V (5 A T acuático; 3 A T ambiental). No alambre. Con fuente de 30 A, fusible lento por rama (TECH-014). No subir el calibre para seguir probando: el 12-11-2026 un fusible mayor quemó las pistas de 12 V y GND del nodo acuático (TECH-016).
5. Cubeta sobre bandeja; DevKit y fuente fuera del salpicado.
6. Polaridad: Schottky de entrada; no energizar al revés “para probar”. En la placa nueva, medir 12 V–GND antes de soldar y revisar tántalos (la franja es +) y electrolíticos (TECH-016).
7. Limpieza: solo IPA 99 %. Si se usa agua, secar en horno a 50–60 °C varias horas. El secado al sol tras agua con jabón coincide con el daño del 12-11-2026; la causa sigue `PENDIENTE_VERIFICACION`.
8. Primer energizado: sin bombas ni fans; solo rieles (AE-01 / AMB-01). En la placa nueva, antes de eso: entrada (borne, portafusible 5 A, D1, C1), luego reguladores, y al final sensores (TECH-016).
9. Máximo **dos** bombas ON; máximo **dos** fans ON.
10. Gafas si hay estanque a la altura de los ojos.
11. Si un MOSFET se calienta al tacto en ON continuo: parar; IRLZ44N a 3,3 V Vgs es riesgo residual (TECH-001).

## Fail-safe eléctrico vs funcional

| Si pasa… | Estado seguro |
|---|---|
| Watchdog MCU | Reset; GPIO OFF en arranque |
| Sensor nivel TIMEOUT | Bombas de llenado OFF |
| Sensor T ERROR | No inferir ANN; histéresis no actualiza o va a OFF (documentar en cuaderno) |
| I actuador ≈ 0 con GPIO ON | OPEN_CIRCUIT; no reintentar en bucle cerrado de potencia |
| Wi-Fi / API / app caídos | Lazo local sigue |

Umbrales °C y cm: `PENDIENTE_VERIFICACION` (no copiar consignas de tomate de Shamshiri como si fueran de un recinto zoológico).
