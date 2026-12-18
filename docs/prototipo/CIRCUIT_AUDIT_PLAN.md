# Auditoría previa a circuito V2

## 1. Alimentación
Calcular/verificar fuente 12 V, fusible 10 A, TVS P6KE68A, C1, masas, corrientes y disipación de LM2596, rizado y consumos reales.

## 2. Potencia
Verificar IRLZ44N con gate de 3.3 V y corriente real; pérdidas térmicas; resistencias de gate/pull-down; diodos 1N5408; evaluar sustituciones sólo con beneficio medible.

## 3. Sensores
Verificar adaptación HC-SR04, DS18B20 y especialmente el rango de la salida de turbidez hacia GPIO36/ADC del ESP32.

## 4. Autodiagnóstico
Sensores: desconexión, timeout, dato inválido, congelamiento y fuera de rango. Actuadores: feedback eléctrico y/o funcional donde sea razonable.

## 5. Respaldo energético
Tras medir consumos: batería, cargador/BMS, UPS DC/conmutación, monitoreo, detección de red, buses críticos/no críticos y autonomía.

## 6. Conectividad
NFC sólo identifica/dispara la sesión. BLE/Wi-Fi transportan los datos ESP32 <-> app.

## 7. Simulación ambiental
La API meteorológica sólo genera referencias; los setpoints pasan por límites de seguridad y el control permanece local.

## Entregable de cada cambio
Registrar MOD-XXX: problema, baseline, cambio, cálculo, impacto, riesgos, prueba y resultado.
