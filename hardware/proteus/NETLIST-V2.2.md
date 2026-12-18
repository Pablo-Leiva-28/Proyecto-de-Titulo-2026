# Netlist V2.2 — bucks discretos

Nets: `VCC_12V`, `VCC_6V`, `VCC_5V`, `3V3`, `GND`.  
Actuadores, sensores y ESP32: igual que `NETLIST-V2.1.md`.

## Entrada 12 V (sin cambio)

J1+ → F1 → Drev ánodo; Drev cátodo → `VCC_12V`. TVS y C1 a GND.

## U2 — 6,05 V

| Desde | Hacia |
|---|---|
| `VCC_12V` | U2 pin 1 VIN, C2+, C12 |
| U2 pin 3 GND, pin 5 ON/OFF | GND |
| U2 pin 2 SW | D8 cátodo, L2 |
| D8 ánodo | GND |
| L2 (otro extremo) | `VCC_6V` |
| `VCC_6V` | R16, C3, C4+, C5+ |
| R16 — R15 | U2 pin 4 FB y C10 |
| R15 | GND |
| C10 | paralelo a R16 |

## U3 — 5,03 V

Igual con U3, C6, C13, D9, L3, R18, R17, C11, C7, C8 → `VCC_5V`.
