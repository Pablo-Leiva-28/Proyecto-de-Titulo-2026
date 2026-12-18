# Proyecto de Título 2026

Plataforma de nodos ESP32 para monitorear y controlar las condiciones ambientales de un recinto de exhibición con zona terrestre y estanque. El control crítico es local. Una MLP de baja complejidad en el borde pronostica temperatura y no sustituye el lazo de histéresis.

- Estudiante: Pablo Esteban Leiva Jofré
- Institución: INACAP, Ingeniería Electrónica y Sistemas Inteligentes
- Asignatura: HIPI02
- Repositorio: https://github.com/Pablo-Leiva-28/Proyecto-de-Titulo-2026

Este árbol reúne el trabajo de banco: código, esquemáticos, PCB, simulaciones, datos de prueba y documentación. Las claves de Wi-Fi, tokens y archivos `.env` no están en el repositorio.

## Estructura

```
firmware/          sketches ESP32 de banco (acuático, ambiental, exterior)
app/android/       app Android de supervisión
app/panel/         páginas locales del banco
app/panel-vercel/  panel de solo lectura
ml/                entrenamiento de la MLP en PC
datos/             series, corridas de la red y calibración de turbidez
pcb/proteus/       proyectos Proteus y exportaciones PDF/EDF ya hechas
pcb/gerber/        Gerber / CADCAM
pcb/cadcam/        exportaciones CADCAM finales
hardware/          BOM, cálculos, esquemáticos IEC, guías y notas de prueba
simulacion/        Wokwi/PlatformIO, modelos Simulink y lazo de control
docs/              contexto, pinout, decisiones técnicas y figuras
informe/           informe final v27 (Word y PDF); v22, v23, v25 y v26 se conservan
```

## Secretos

Cada sketch incluye `wifi_secrets.h`, que no se versiona.

1. Copia `wifi_secrets.example.h` como `wifi_secrets.h` en la carpeta del nodo.
2. Completa SSID, claves y token solo en esa copia local.
3. El token y la clave del SoftAP deben coincidir en el acuático, el ambiental y el exterior.

La app Android lee el token desde `firmware/PT_Acuatico/wifi_secrets.h` al compilar. El panel `app/panel/simular-aire.html` deja el token vacío: hay que completarlo en el banco.

## Cómo reproducir

### Firmware

Abre en Arduino IDE, con placas ESP32:

- `firmware/PT_Acuatico/PT_Acuatico.ino`
- `firmware/PT_Ambiental/PT_Ambiental.ino`
- `firmware/PT_Exterior/PT_Exterior.ino`

La variante de enfriamiento del ambiental está en `firmware/PT_Ambiental_enfriamiento/`. El pinout de cada nodo no se mezcla: GPIO25/26/27 no cumplen la misma función en las dos placas.

### App Android

Requisitos: Android Studio y un `wifi_secrets.h` local del acuático.

```bat
cd app\android
gradlew.bat assembleDebug
```

### MLP en PC

```bat
cd ml
python -m venv .venv
.venv\Scripts\pip install -r requirements.txt
.venv\Scripts\python reentrenar_capsula_banco.py
```

Las corridas ya hechas están en `datos/ml-runs/`. La serie de aire del banco está en `datos/ml/aire_real.csv`. Búzios y Santiago son series de referencia, no el recinto.

### Simulación

- Firmware y lógica: `simulacion/pt_sim_firmware/README.md` (PlatformIO + Wokwi).
- Diagramas Simulink: `simulacion/modelos_diagramas/` y `simulacion/lazo_control_pt.slx`.

### Panel

Abre `app/panel/index.html` en el teléfono unido a la red del nodo. El panel Vercel:

```bat
cd app\panel-vercel
npm install
npm test
```

Copia `.env.example` a `.env.local` solo en la máquina local.

### PCB y esquemáticos

Los `.pdsprj` de `pcb/proteus/` se abren con Proteus. Las hojas PDF A/B/C y las pistas son exportaciones ya hechas. Los Gerber están en `pcb/gerber/` y `pcb/cadcam/`. Los esquemáticos IEC están en `hardware/esquematicos/`.

## Documentación

- Contexto: `docs/CONTEXTO.md`
- Pinout: `docs/prototipo/PINOUT.md`
- Decisiones: `docs/prototipo/TECH_DECISIONS.md`
- Nodo ambiental: `docs/prototipo/NODO_AMBIENTAL.md`
- IA de borde: `docs/prototipo/IA_BORDE.md`
- BOM: `docs/BOM.csv` y `docs/BOM-AMB-V1.csv`
- Pruebas: `hardware/pruebas/`
- Turbidez: `datos/turbidez/`

## Informe

El informe vigente es el v27: `informe/Revision-final-20261218_v27.docx`. El PDF v27 de la carpeta es anterior al Word actualizado. El v22, el v23, el v25 y el v26 siguen en la misma carpeta.
