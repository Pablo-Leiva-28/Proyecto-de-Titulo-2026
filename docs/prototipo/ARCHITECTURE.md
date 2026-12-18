# Arquitectura objetivo

## Vista general

API meteorológica
        |
        v
Motor de referencia ambiental
        |
        v
Validación de límites
        |
        v
Plataforma / configuración
        |
        +-----------------------+
        |                       |
        v                       v
Nodo ambiental             Nodo acuático
ESP32 / controlador        ESP32 / controlador
        |                       |
Sensores + diagnóstico     Sensores + diagnóstico
        |                       |
Control local              Control local
        |                       |
Actuadores + feedback      Actuadores + feedback
        |                       |
        +-----------+-----------+
                    |
                 App móvil
                    |
         NFC -> BLE / Wi-Fi

## Responsabilidades

### Controlador local
- adquisición;
- control;
- límites;
- diagnóstico;
- fail-safe;
- watchdog;
- operación con batería.

### Plataforma/app
- supervisión;
- configuración;
- visualización;
- alarmas;
- selección de modo;
- selección de ubicación climática;
- diagnóstico presentado al usuario.

### API meteorológica
- referencia externa;
- nunca acciona directamente hardware.

## Principio distribuido
Cada nodo debe poder continuar operando si la plataforma externa deja de responder.
