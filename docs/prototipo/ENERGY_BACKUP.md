# Subsistema de respaldo energético

## Objetivo
Mantener operación segura ante cortes de alimentación principal.

## Arquitectura conceptual

Fuente principal
      |
      v
Gestión / carga / conmutación
      |\
      | \-> batería
      |
      +-> bus de cargas críticas
      +-> bus de cargas no críticas

## Requisitos
- conmutación automática;
- evitar reinicio del controlador cuando sea técnicamente viable;
- carga segura de batería;
- protección de batería;
- monitoreo de tensión;
- monitoreo de corriente cuando sea útil;
- estimación de nivel de carga/autonomía;
- señal de presencia de alimentación principal;
- separación entre cargas críticas y no críticas.

## Política de energía sugerida

### > 40 %
Operación de respaldo normal.

### 20–40 %
Modo ahorro.

### 10–20 %
Sólo funciones críticas.

### < 10 %
Modo supervivencia / apagado seguro según tipo de recinto.

Los porcentajes son placeholders de arquitectura, NO valores finales. Deben definirse después del dimensionamiento real.

## Cargas
Clasificar cada carga como:
- CRITICA;
- REDUCIBLE;
- NO_CRITICA;
- SOLO_EMERGENCIA.

## Cálculos pendientes
Una vez recuperado el circuito real:
- consumo pico;
- consumo medio;
- energía requerida;
- autonomía objetivo;
- capacidad Ah/Wh;
- corriente máxima;
- eficiencia;
- margen de diseño;
- dimensionamiento del cargador;
- protección/fusibles.

No seleccionar batería final sin estos datos.
