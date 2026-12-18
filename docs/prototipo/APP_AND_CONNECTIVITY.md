# App móvil y conectividad

## Flujo de conexión

1. Usuario acerca teléfono al nodo.
2. NFC entrega identidad o datos mínimos de sesión.
3. La app identifica qué nodo debe contactar.
4. Se inicia conexión BLE o Wi-Fi.
5. ESP32 y app intercambian telemetría/configuración.

## NFC
Uso:
- identificación;
- disparador de conexión;
- enlace rápido.

No usar como canal continuo de telemetría.

## App
Debe mostrar dinámicamente, según el nodo:
- sensores disponibles;
- valores en vivo;
- estado de sensores;
- actuadores;
- estado de actuadores;
- alarmas;
- estado energético;
- modo actual;
- setpoints;
- conexión.

Debe permitir, con permisos apropiados:
- modificar setpoints;
- cambiar modo;
- seleccionar perfil;
- seleccionar ubicación climática;
- habilitar/deshabilitar funciones no críticas;
- reiniciar alarmas cuando corresponda.

## Comunicación
Elegir BLE, Wi-Fi o ambos según caso de uso:
- BLE: configuración local / proximidad.
- Wi-Fi: telemetría continua / integración central / acceso remoto.

La selección definitiva se hará después de revisar hardware y requisitos.
