# Esquemático del nodo ambiental

Simbología **IEC 60617**. Revisión **AMB-V1** (única válida para dibujar el `.pdsprj` nuevo).  
**No** modificar `prototipo/PROYECTO_PABLO_BASELINE.pdsprj` (acuático).

Cálculo: `hardware/calculos/nodo-ambiental-v1.md`  
BOM: `hardware/bom/BOM-AMB-V1.csv`  
Spec: `prototipo/docs/NODO_AMBIENTAL.md`

## Hojas

| Hoja | Archivo |
|---|---|
| Leyenda | `00-leyenda-iec.png` |
| 1/4 Alimentación | `01-alimentacion.png` |
| 2/4 Actuadores | `02-actuadores.png` |
| 3/4 Sensores I²C | `03-sensores.png` |
| 4/4 ESP32 | `04-esp32.png` |

```bash
python hardware/esquematicos/ambiental/generar_esquema_amb.py
```

## AMB-V1 (congelado documental)

- F1 **3 A T** (no 5 A)
- Sin riel **6 V**
- LM2596 **5,00 V** → VIN ESP32
- LDO **AMS1117-3.3** → sensores + pull-ups (no 3V3 del DevKit)
- SMAJ15A, Drev Schottky, C1 **25 V**
- I²C: SHT30 0x44 + SCD41 0x62; pull-ups **4,7 kΩ a 3,3 V**
- Actuadores 12 V, IRLZ44N, máx. 2 ON
- Pinout GPIO = **propuesta** (`PENDIENTE_VERIFICACION`)
