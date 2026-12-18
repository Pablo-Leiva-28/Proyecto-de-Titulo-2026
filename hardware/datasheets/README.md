# Datasheets

Guardar PDF o el enlace **oficial del fabricante** de cada MPN. No usar blogs como fuente de parámetros eléctricos.

Al bajar un PDF, dejarlo aquí con el nombre `MPN-origen.pdf` y anotar la versión en la tabla.

## Nodo acuático V2.1

| MPN | Documento | URL |
|---|---|---|
| IRLZ44N | Infineon / IR datasheet | https://www.infineon.com/part/IRLZ44N |
| LM2596 | TI SNVS124G | https://www.ti.com/lit/ds/symlink/lm2596.pdf |
| SMAJ15A | Littelfuse SMAJ | ficha del lote al comprar |

## Nodo ambiental AMB-V1 (leídos 2026-08-24)

| MPN | Documento (versión) | URL oficial | Parámetro que manda el cobre |
|---|---|---|---|
| SHT30-DIS-B | Sensirion *SHT3x-DIS* v7, dic. 2022 | https://sensirion.com/resource/datasheet/sht3x-d | VDD 2,15–5,5 V; ±0,2 °C / ±2 %HR; 0x44/0x45; 100 nF; no flotar ADDR |
| SCD41 | Sensirion *SCD4x* v1.7, abr. 2025 | https://sensirion.com/media/documents/48C4B7FB/67FE0194/CD_DS_SCD4x_Datasheet_D1.pdf | I pico 205 mA @ 3,3 V; ripple 30 mVpp; LDO separado; 0x62; ASC 0x2416 |
| BME280 | Bosch BST-BME280-DS002 | https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bme280-ds002.pdf | VDD máx. **3,6 V**; 0x76/0x77 |
| BME680 | Bosch BST-BME680-DS001 | https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bme680-ds001.pdf | VDD máx. **3,6 V**; 0x76/0x77; no con BME280 a misma addr |
| BH1750FVI | ROHM BH1750FVI | ficha ROHM del lote (VCC 2,4–3,6 V; 0x23/0x5C) | **nunca 5 V** |
| AMS1117-3.3 | AMS / clon del módulo | ficha del lote; Cout ≥ 22 µF | 800 mA típ.; no compartir con Wi-Fi del MCU |
| IRLZ44N | igual que acuático | RDS(on) a 4 V / 5 V, **no** a 3,3 V | VDS(on) < 0,15 V en banco |

PDF locales: aún no copiados a este directorio (`PENDIENTE` de archivo). Los números de AMB-V1 salen de las fichas enlazadas, no de Adafruit/tutoriales.
