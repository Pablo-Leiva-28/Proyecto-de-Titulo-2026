#pragma once
/* Copia este archivo como wifi_secrets.h (git-ignorado) y reemplaza los valores.
   PT_AP_PASS y PT_API_TOKEN deben ser IDÉNTICOS en el acuático y en el ambiental.
   NO subas wifi_secrets.h a ningún repositorio.
   NO imprimas estas claves por el monitor serie. */
/* Clave de la red PT-ACUATICO que crea el nodo acuático (WPA2, mínimo 8 caracteres).
   El ambiental la usa para unirse como cliente (IP fija 192.168.4.2). */
#define PT_AP_PASS    "[PENDIENTE: CLAVE_AP]"
/* Token de órdenes: /api/cmd, /api/amb/cmd y /api/amb/report (?k=... o cabecera X-PT-Key).
   Vacío o [PENDIENTE] = órdenes y reportes por red deshabilitados. */
#define PT_API_TOKEN  "[PENDIENTE: TOKEN]"
/* WIFI_AP_STA: el sketch se une a esta red y mantiene el SoftAP PT-ACUATICO. */
#define PT_WIFI_SSID  "[PENDIENTE: SSID]"
#define PT_WIFI_PASS  "[PENDIENTE: CLAVE]"
/* Red de casa (solo 2,4 GHz, WPA2). 1 = el acuático se une a ella y sigue con PT-ACUATICO.
   0 = solo PT-ACUATICO + ESP-NOW, como antes. Si no la defines vale 1. */
#define PT_HOME_WIFI_ENABLED 1
/* POST del JSON de /api/state. Si el texto contiene PENDIENTE, el sketch no publica. */
#define PT_INGEST_URL "https://PENDIENTE_VERIFICACION.vercel.app/api/ingest"
#define PT_INGEST_KEY "[PENDIENTE: CLAVE_INGEST]"
