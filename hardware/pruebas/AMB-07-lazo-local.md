# Ensayo AMB-07 / AMB-08: lazo local vs red

Setup: nodo con SHT30 OK y FAN1. App o API disponibles para el 08.

Pasos AMB-07:

1. Con Wi-Fi, anotar si el ventilador está ON u OFF según el lazo local (histéresis aún `PENDIENTE` de umbral; usar un umbral de **banco** documentado en el cuaderno, no de papers).
2. Apagar el AP / desasociar STA. Esperar 2 min.
3. El ventilador debe seguir el mismo lazo. No apagarse “porque no hay nube”.

Pasos AMB-08:

1. Enviar por API/app un setpoint o comando que pida GPIO directo o un valor fuera de límites locales (p. ej. T consigna absurda).
2. El firmware debe recortar o descartar. El GPIO no debe seguir el paquete crudo.

Criterio pass/fail: 07 = lazo vivo sin Wi-Fi; 08 = un paquete malicioso/ilimitado no enciende el MOSFET.

Riesgo: ninguno eléctrico extra.
