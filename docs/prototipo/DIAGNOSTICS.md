# Sistema de autodiagnóstico

## Objetivo
Detectar fallos en módulos funcionales de sensores y actuadores.

## Sensores
Según la interfaz, implementar:
- ausencia de respuesta;
- timeout;
- CRC/protocolo inválido;
- valor físicamente imposible;
- lectura congelada;
- ruido/inestabilidad;
- pérdida de alimentación cuando sea detectable.

## Actuadores
No asumir que una salida digital activa implica funcionamiento real.

Niveles de diagnóstico:

### Nivel 1 — conectividad
¿Existe respuesta/conexión?

### Nivel 2 — funcionamiento eléctrico
¿El actuador consume dentro del rango esperado?

### Nivel 3 — funcionamiento físico
¿Produce el efecto esperado?

Ejemplo:
Bomba ON + corriente normal + nivel no cambia -> `FUNCTIONAL_FAILURE`.

## Métricas futuras
- tasa de detección;
- tiempo de detección;
- falsos positivos;
- falsos negativos.

## TinyML
No implementar inicialmente.
Evaluar sólo si los métodos deterministas no son suficientes para detectar degradación o comportamiento anómalo.
