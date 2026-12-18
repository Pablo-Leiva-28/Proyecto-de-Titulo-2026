# Motor de simulación ambiental

## Objetivo
Reproducir dentro de un recinto físico, dentro de sus capacidades y límites de seguridad, un perfil ambiental obtenido desde una fuente externa.

## Fuentes de referencia
- valores manuales;
- perfiles guardados;
- clima actual;
- pronóstico;
- histórico, si se implementa.

## Flujo

API / perfil
    |
    v
Normalización
    |
    v
Validación de seguridad
    |
    v
Setpoints efectivos
    |
    v
Controlador local
    |
    v
Actuadores
    |
    v
Recinto
    |
    v
Sensores / feedback

## Variables posibles
- temperatura;
- humedad;
- viento/ventilación;
- iluminación aproximada;
- lluvia/nebulización si el prototipo lo permite.

No todas las variables de una API deben convertirse en actuadores.

## Demo acelerada
Se podrá evaluar un modo de reproducción temporal acelerada para defensa o pruebas, por ejemplo cargar 24 h de perfil y reproducirlas en un intervalo menor.

## Métricas sugeridas
- MAE;
- error máximo;
- tiempo de establecimiento;
- sobreimpulso;
- energía consumida;
- porcentaje de tiempo dentro de tolerancia.
