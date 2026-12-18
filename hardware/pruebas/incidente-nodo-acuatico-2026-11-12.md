# Incidente placa nodo acuático — 12-11-2026

Fuente: nota de Gregor, 13-11-2026 (`CONTEXTO_PT.md`). No es una medición nueva de este registro. La causa no está confirmada: `PENDIENTE_VERIFICACION`.

## Qué pasó

- La placa del nodo acuático se limpió con IPA + agua destilada con jabón + agua destilada, y se secó al sol 30–60 min.
- Al energizar con 12 V se quemó el fusible y salió humo cerca de C1 (electrolítico 25 V).
- Con un fusible más grande se quemaron las pistas de 12 V y GND entre el borne «FUENTE 12V» y C1, en ambas caras.
- La placa funcionaba antes de la limpieza.
- Los sensores nunca estuvieron conectados. Solo estaban sus resistencias, condensadores y conectores.
- Mediciones de Pablo: C1, los condensadores de salida y el TVS midieron bien.
- El nodo ambiental, probado con la misma fuente, funcionó bien.

## Hipótesis (no cerradas)

Humedad o residuo de jabón bajo componentes o bajo el borne, o polaridad invertida (fuente, C1 o D1).

## Decisión

Soldar una placa nueva. Hay 5 de cada una (acuática y ambiental). La placa dañada no se repara para seguir el banco.

## Puesta en marcha de la placa nueva

1. Medir 12 V–GND antes de soldar.
2. Soldar primero la entrada: borne, portafusible 5 A, D1 y C1. Probar.
3. Después los reguladores y comprobar sus voltajes.
4. Al final, los sensores.
5. Revisar la orientación de los tántalos (la franja es +) y de los electrolíticos.
6. Limpiar solo con IPA 99 %. Si se usa agua, secar en horno a 50–60 °C varias horas.
7. Usar siempre el fusible original de 5 A. No sustituirlo por uno mayor.

## Ideas para una revisión futura del PCB

No son decisión de cobre. Quedan anotadas:

- Pistas de entrada más anchas (≥ 2 mm o plano).
- Diodo en serie o MOSFET para protección de polaridad.
- Marca clara de + y − en el borne.
