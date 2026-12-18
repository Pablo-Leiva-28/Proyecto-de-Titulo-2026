# Guía A4 — hoja ACTUADORES (piezas reales)

Proyecto: `PT_ACUATICO.pdsprj`. **Add Sheet** → nombre `ACTUADORES`. A4 apaisado.  
No pisar el baseline. Un solo net `GND` en todo el archivo.

Los rieles ya existen en `ALIMENTACION`. Aquí solo los **nombras igual**: `VCC_6V`, `VCC_12V`, `GND`. Proteus los une.

Cuatro canales iguales. ON/OFF, **sin PWM** (el 1N5408 es lento). Firmware: máx. **2 bombas** a la vez. Bombas **6 V ≤ 1 A**. Válvula **12 V ≤ 0,8 A**.

---

## Función (texto de la hoja)

```
ACTUADORES
Encienden y apagan bombas y válvula
desde el ESP32, sin PWM.
```

```
PUMP1…3
Cada MOSFET conmuta una bomba de 6 V
a masa (low-side). Riel VCC_6V.
```

```
VÁLVULA
Misma topología; la carga es de 12 V.
Riel VCC_12V.
```

---

## Un canal (copia 4 veces)

```
GPIO → 100 Ω → Gate
GPIO → 100 kΩ → GND
Source → GND
Drain → carga− y ánodo 1N5408
Carga+ y cátodo 1N5408 → VCC (6 V o 12 V)
```

| Canal | GPIO (net) | Carga | VCC |
|---|---|---|---|
| PUMP1 | `GPIO25` | bomba 6 V | `VCC_6V` |
| PUMP2 | `GPIO26` | bomba 6 V | `VCC_6V` |
| PUMP3 | `GPIO27` | bomba 6 V | `VCC_6V` |
| VALVE | `GPIO14` | válvula 12 V | `VCC_12V` |

Esos `GPIO…` los cableará el WROOM en la hoja **CONTROL**. Aquí solo el rótulo.

---

## Piezas — captura antes de colocar

| Buscar | Debe | Rechaza |
|---|---|---|
| `IRLZ44N` | NMOS **TO-220**, logic-level | IRF540, BSS138, relé, BTS7960 |
| `RES` `100` | 100 Ω, 1206 o axial | 100 kΩ |
| `RES` `100k` | 100 kΩ, 1206 o axial | 100 Ω |
| `1N5408` | rectificador **3 A**, DO-201 | **1N5822**, 1N4007, TVS |
| `MOTOR` o `TBLOCK-I2` | bomba: motor 6 V **o** borna 2 pines | bomba al 12 V |
| `SOLENOID` / `TBLOCK-I2` | válvula 12 V **o** borna 2 pines | válvula al 6 V |

El 1N5408 es **flyback** de la inductancia (bomba/válvula). No es el Schottky del buck.

G (gate) = GPIO vía 100 Ω.  
S (source) = GND.  
D (drain) = lado bajo de la carga.

---

## Orden

1. Un **IRLZ44N** (manda Pick Devices).
2. 100 Ω y 100 kΩ.
3. **1N5408**.
4. Carga PUMP1 (motor o borna) a `VCC_6V`.
5. Rótulos `GPIO25`, `GND`, `VCC_6V`.
6. Copia el canal: PUMP2 (`GPIO26`), PUMP3 (`GPIO27`), VALVE (`GPIO14` + `VCC_12V`).

Ahora solo el MOSFET. Busca `IRLZ44N` y manda la lista (Package visible).
