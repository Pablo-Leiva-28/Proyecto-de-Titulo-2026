# Esquemático del nodo acuático

Simbología **IEC 60617**. Revisión **V2.2** para los bucks (CI + L + Schottky); el resto del nodo sigue V2.1.  
Baseline `.pdsprj` original: no modificar.

Instructivo general: `hardware/proteus/GUIA-MONTAJE-PROTEUS.md`  
**Solo LM2596 discreto:** `hardware/proteus/GUIA-LM2596-DISCRETO.md`  
**Proyecto A4 (4 hojas + integrar bucks):** `hardware/proteus/GUIA-A4-ALIMENTACION.md`  
**Hoja actuadores A4:** `hardware/proteus/GUIA-A4-ACTUADORES.md`  
Cierre teórico V2.1: `hardware/calculos/auditoria-v2.1-cierre.md`  
Buck discreto: `hardware/calculos/lm2596-discreto-v2.2.md`

## Hojas

| Hoja | Archivo |
|---|---|
| Leyenda | `00-leyenda-iec.png` |
| 1/4 Alimentación (módulos V2.1) | `01-alimentacion.png` |
| Buck discreto V2.2 | `05-lm2596-discreto.png` |
| 2/4 Actuadores | `02-actuadores.png` |
| 3/4 Sensores | `03-sensores.png` |
| 4/4 ESP32 | `04-esp32.png` |

```bash
python hardware/esquematicos/generar_esquema.py
python hardware/esquematicos/generar_buck_discreto.py
```

## V2.2 (bucks en placa)

- U2/U3 = `LM2596T-ADJ` 5 pines, no módulo 4 pines
- L 33 µH, catch 1N5822/25, divisor 1 % (6,05 V / 5,03 V)
- En protoboard el módulo V2.1 sigue válido (no mezclar)

## V2.1 (congelado salvo los bucks)

- F1 **5 A T**
- Echo **R9 10 kΩ / R10 20 kΩ**
- Turbidez **R13 10 kΩ / R14 15 kΩ / C9 10 µF**
- TVS **SMAJ15A**, Drev Schottky, C1 **25 V**
- VIN = 5 V; USB 5 V = NC
- Máx. 2 bombas ON; bombas 6 V ≤ 1 A; sin PWM; sin 78xx en bombas

Nodo ambiental (otro proyecto Proteus): `hardware/esquematicos/ambiental/` — **AMB-V1**.
