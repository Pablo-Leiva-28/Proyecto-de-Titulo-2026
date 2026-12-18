# Lógica de control y modos

## Acuático
Estados iniciales sugeridos:
- IDLE
- LLENADO
- FILTRADO
- VACIADO
- ERROR

Debe mantenerse exclusión de operaciones incompatibles.

## Ambiental
El algoritmo inicial puede usar control ON/OFF con histéresis.
Posteriormente se podrá evaluar control PID u otra estrategia si mejora métricas medibles.

## Modos globales

### MANUAL
Usuario define setpoints/órdenes permitidas.

### PERFIL
Se carga una configuración predefinida.

### CLIMA_EN_VIVO
Se obtienen referencias ambientales desde una API y se convierten en setpoints válidos.

### RESPALDO_ENERGETICO
Se activa automáticamente ante pérdida de red/fuente principal.

## Validación de setpoints
Todo setpoint externo debe cumplir:
- rango físico del prototipo;
- rango seguro;
- capacidad real de actuadores;
- límites configurados para el recinto.

## Fallos
Los fallos deben degradar el sistema de forma controlada, no provocar estados indefinidos.
