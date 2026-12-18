# Prompt para Cursor — botón «Acercar al exterior» en la consigna de temperatura ambiente

Pega el texto entre las líneas de corte en Cursor, en el repo de la app PT. No cambies el firmware desde este prompt: el acuático y el ambiental ya deben tener el paquete de enfriamiento con TRACK EXT flasheado.

----- CORTA AQUÍ Y PEGA ABAJO -----

Añade un botón «Acercar al exterior» junto a la consigna de temperatura ambiente (la de la cápsula, no la del agua). Sirve para que, en AUTO, el nodo ambiental deje de apuntar a la consigna numérica y acerque la temperatura interior a la del exterior, ventilando con ambos ventiladores y sin encender el calefactor.

No toques el firmware. No expongas SET TEMP del acuático. No cambies el resto de órdenes ni el modo por nodo.

## Dónde va el botón

Colócalo al lado del control de consigna de temperatura del aire (el que hoy envía `SET TEMP`). Mismo bloque visual: consigna numérica + este botón. Texto del botón: «Acercar al exterior».

## Qué llama (ruta HTTP exacta)

La app habla con el acuático en la red de casa, IP `192.168.1.93` (también vale `http://pt-acuatico.local` si resuelve). El comando del ambiental se reenvía por `/api/amb/cmd`, igual que `SET TEMP`.

Activar:

```
POST http://192.168.1.93/api/amb/cmd?c=TRACK%20EXT%201
```

Desactivar:

```
POST http://192.168.1.93/api/amb/cmd?c=TRACK%20EXT%200
```

Es el mismo endpoint y el mismo estilo que la consigna de aire (`POST /api/amb/cmd` con `c=SET TEMP 27.0`). En la red de casa no hace falta token (igual que `SET TEMP`). Si alguna llamada ya lleva token o cabecera `X-PT-Key` / `?k=`, puedes dejarla igual. GET también lo acepta el firmware, pero usa POST como el resto de órdenes de la app. El valor de `c` es exactamente `TRACK EXT 1` o `TRACK EXT 0` (un espacio entre cada palabra, sin comillas).

Al pulsar el botón:

- si está inactivo, envía `TRACK EXT 1`;
- si está activo, envía `TRACK EXT 0`.

No envíes `TRACK EXT` a `/api/cmd` (esa ruta es del acuático y rechazará la orden).

## Cómo leer el estado

Lee `GET http://192.168.1.93/api/state` (el mismo JSON que ya usa la app). El flag va dentro del objeto del ambiental:

- `amb.track_ext` = `1` → modo activo
- `amb.track_ext` = `0` → modo inactivo

Si `amb.link` no es `"ok"` (sin enlace, `sin_enlace` o el objeto no llega), no asumas el modo: muestra el botón inactivo o el último valor conocido y no finjas que está activo. Si el campo `track_ext` no aparece (firmware anterior, o todavía no llegó el anuncio PTF1 de ese ciclo), trátalo como inactivo (`0`). Tras enviar la orden, el valor se refleja en `/api/state` en el siguiente reporte (~1 s).

`amb.set_c` sigue siendo la última consigna numérica; no la borres ni la sustituyas cuando el modo está activo.

## Estado visual del botón

- Inactivo (`amb.track_ext` es 0 o no está): aspecto de botón normal, no seleccionado.
- Activo (`amb.track_ext` es 1 y hay enlace): aspecto seleccionado / encendido (fondo o acento distinto, texto o icono persistente), para que se note que la cápsula está siguiendo el exterior y no la consigna numérica.

Si quieres, atenúa o marca la consigna numérica mientras el modo está activo (es solo visual; no dejes de mostrarla).

## La consigna numérica desactiva el modo

Si el usuario fija o cambia la consigna de temperatura ambiente (el stepper, el campo o lo que ya envíe `SET TEMP <c>`), envía esa orden como siempre, por ejemplo:

```
POST http://192.168.1.93/api/amb/cmd?c=SET%20TEMP%2027.0
```

(`Locale.US`, punto decimal, un decimal, paso 0.5, rango 10–40, igual que ahora.) El firmware apaga solo `TRACK EXT` al recibir un `SET TEMP` numérico. No hace falta enviar `TRACK EXT 0` además, pero el botón debe pasar a inactivo cuando `/api/state` traiga `amb.track_ext` en 0 (o, de forma optimista, justo al mandar `SET TEMP`). No desactives el modo si solo se refresca el estado y la consigna no cambió.

## Qué no hacer

- No lo pongas en la consigna de humedad ni en la del agua.
- No uses `/api/modo` ni `AUTO` para este botón: el ambiental debe seguir en AUTO para que el seguimiento actúe; el botón no cambia el modo AUTO/MANUAL.
- No inventes otros comandos (`SET TEMP EXT`, etc.). Solo `TRACK EXT 0` y `TRACK EXT 1`.

----- CORTA AQUÍ -----
