# Guía Proteus — LM2596 discreto 6 V (bombas)

Dibujo: `hardware/esquematicos/05-lm2596-discreto.png`  
Fuente: TI LM2596 SNVS124G.

En esta hoja sales **6,05 V**. El de 5 V es una copia después, con otros valores.

**No** uses el módulo de 4 pines (`IN+` / `OUT+`). **No** uses 7806. **No** uses 1N5408 en el pin OUTPUT (ese diodo es de las bombas).

Nets a crear (rótulos): `VIN` (entra 12 V), `VOUT` (sale 6 V), `GND`.

---

## Piezas que debes tener en la hoja (6 V)

Busca por el **valor**, no por un nombre mío.

| Buscar en Pick Devices | VALUE en el símbolo | Cuántos |
|---|---|---|
| `LM2596T-ADJ` | el CI de 5 pines TO-220 | 1 |
| `INDUCTOR` genérico | **33uH** | 1 |
| `1N5822` Schottky DO-201 | **1N5822** | 1 |
| `CAP-ELEC` | **470u** (25 V) | **2** |
| `CAP-ELEC` | **100u** | 1 |
| `CAP` cerámico | **100n** | **2** |
| `CAP` cerámico | **3n3** (3,3 nF) | 1 |
| `RES` | **1.0K** | 1 |
| `RES` | **3.92K** | 1 |

Electrolítico = símbolo con **+**. Cerámico = dos placas, sin +.  
El **220 µF** no va en esta hoja (es del convertidor de 5 V).

Pines del CI (usa el **texto** del símbolo, da igual izquierda/derecha):

- **VIN**
- **OUTPUT** (es el nodo de conmutación)
- **GND** (o GROUND)
- **FEEDBACK** (o FEED BACK)
- **ON-OFF** (o ON/OFF)

---

## Polaridad (antes de cablear)

- **1N5822:** la barra del símbolo / franja de la pieza = **cátodo**. El otro lado = **ánodo**.
- **470 µF y 100 µF:** el **+** del símbolo al riel; el lado rayado a **GND**.
- **33 µH, 100 nF, 3,3 nF, resistencias:** sin polaridad.

---

## Paso a paso — cablear el de 6 V

### Paso 1 — masa y encendido del CI

1. **ON-OFF** del LM2596T-ADJ → **GND**
2. **GND** del LM2596T-ADJ → el mismo **GND**

### Paso 2 — entrada 12 V (junto al pin VIN)

3. Un electrolítico **470 µF**: **+** al pin **VIN**, **−** a **GND**
4. Un cerámico **100 nF**: un lado a **VIN**, el otro a **GND** (al lado del 470 µF)

Ese nudo **VIN** es el que luego unes a `VCC_12V` del nodo.

### Paso 3 — diodo e inductor

5. **1N5822:** **ánodo** a **GND**. **Cátodo** (franja) al pin **OUTPUT**
6. Bobina **33 µH:** un extremo al pin **OUTPUT**. El otro extremo es el riel **VOUT** (6 V)

No conectes FEEDBACK al pin OUTPUT. El 6 V aparece **después** de la bobina.

### Paso 4 — salida 6 V (junto a VOUT)

En el nudo **VOUT** (el lado de la bobina que no toca OUTPUT), tres condensadores a **GND**:

7. El otro cerámico **100 nF**
8. El electrolítico **100 µF** (**+** a VOUT)
9. El **segundo** electrolítico **470 µF** (**+** a VOUT)

### Paso 5 — divisor (fija 6,05 V)

10. Resistencia **3,92 kΩ**: un lado a **VOUT**, el otro al pin **FEEDBACK**
11. Resistencia **1,0 kΩ**: un lado a **FEEDBACK**, el otro a **GND**
12. Cerámico **3,3 nF**: en paralelo con la **3,92 kΩ** (los dos extremos iguales que esa resistencia)

### Paso 6 — puertos (3 pines hacia el padre)

Esto **no** es Make Device. Son los círculos de **Terminal** de Proteus. El padre verá un rectángulo con VIN, GND y VOUT.

Los círculos `VIN`, `GND` y `VOUT` que ya tienes sirven; hay que ponerles el **tipo** correcto. El círculo `FB` **no** es puerto: es interno.

**Cómo colocar uno (si falta):**

1. En la barra izquierda, icono de **Terminals** (círculo con un pin).
2. Abajo a la izquierda (Object Selector) elige el tipo:
   - **INPUT** → pínchalo en el nudo **VIN**
   - **POWER** → pínchalo en el nudo **GND**
   - **OUTPUT** → pínchalo en el nudo **VOUT**
3. Doble clic en el círculo → **Name**: `VIN`, `GND` o `VOUT` (exacto, sin espacios).

**Si el círculo ya está (tu hoja):**

1. Doble clic en el círculo de **VIN** → Type = **INPUT**, Name = `VIN`.
2. Doble clic en **GND** → Type = **POWER**, Name = `GND`.
3. Doble clic en **VOUT** → Type = **OUTPUT**, Name = `VOUT`.
4. En el círculo **FB**: Type = **DEFAULT** (o bórralo y deja solo el cable al pin FEEDBACK). Si lo dejas como INPUT/OUTPUT, el padre mostrará un 4.º pin que no debe existir.

Aún no cables nada al nodo acuático. Eso es después, en la hoja **padre**: VIN → `VCC_12V`, GND → `GND`, VOUT → `VCC_6V`.

---

## PCB — no asocies esto a un módulo de 4 pines

**Make Device** une un símbolo a **un** encapsulado. Si el símbolo tiene VIN/GND/VOUT, ARES solo taladra 3 orificios. El CI, la bobina y el diodo **no** aparecen. Eso es otra vez el módulo azul.

Lo que quieres (orificios y pistas de estas hojas) es lo contrario:

| Dónde | Qué se ve |
|---|---|
| Hoja **padre** | Rectángulo de 3 pines (parece el módulo) |
| Hoja **hija** (estas que dibujaste) | LM2596T-ADJ, 33 µH, 1N5822, condensadores, resistencias |
| **ARES** (una sola PCB) | Todas esas huellas sueltas + pistas. El rectángulo del padre **no** tiene footprint |

Los círculos Terminal **no** van a la PCB. Solo enlazan el padre con la hija.

### Cómo llevarlo al nodo (sin Make Device)

1. Abre el `.pdsprj` del nodo acuático (copia V2, **no** el baseline).
2. Design Explorer → clic derecho → **Add Sheet**. Nombre `BUCK_6V`.
3. En esa hoja: **Ctrl+C / Ctrl+V** de todo el circuito de 6 V (o *Import* de la hoja). No copies un símbolo de librería de 4 pines.
4. Otra hoja `BUCK_5V` con el circuito de 5 V.
5. En la hoja **padre** aparecen dos rectángulos. Cablea:
   - buck 6 V: VIN=`VCC_12V`, GND=`GND`, VOUT=`VCC_6V`
   - buck 5 V: VIN=`VCC_12V`, GND=`GND`, VOUT=`VCC_5V`
6. **Borra** los dos `LM2596-UZYK` / IN+ OUT+.
7. Abre **ARES**. Van a caer dos grupos: TO-220 de 5 pines, bobina, Schottky, electros, cerámicos, resistencias.
8. Junta cada grupo (uno 6 V, uno 5 V). La malla más corta: pin OUTPUT del CI → cátodo 1N5822 → GND → 470 µF (o 220 µF) de VIN. FEEDBACK lejos de la bobina.

No dibujes la PCB en el proyecto chico para “pegarla” al módulo: Proteus no estampa un layout como huella de 3 pines. El cobre se hace **una vez** en el ARES del nodo.

---

## Después: copia a 5 V

Duplica la hoja. Cambia solo:

- **3,92 kΩ** → **3,09 kΩ**
- **3,3 nF** → **4,7 nF**
- Un **470 µF** de entrada puede quedar **220 µF** (o el mismo 470 µF)
- En VOUT: **100 nF + 220 µF** (quita el 470 µF de salida)
- El puerto VOUT del padre → `VCC_5V`

La **1,0 kΩ**, el LM2596T-ADJ, el **33 µH** y el **1N5822** se quedan iguales.

---

## Checklist

- [ ] ON-OFF y GND del CI a masa
- [ ] 1N5822: franja en OUTPUT, no en VOUT
- [ ] 33 µH entre OUTPUT y VOUT
- [ ] FEEDBACK en el divisor, no en OUTPUT
- [ ] 3,92 kΩ hacia VOUT; 1,0 kΩ hacia GND
- [ ] Dos 470 µF: uno en VIN, uno en VOUT
- [ ] Dos 100 nF: uno en VIN, uno en VOUT
- [ ] Electros: + al riel
- [ ] No hay Make Device / huella de 4 pines en ARES
