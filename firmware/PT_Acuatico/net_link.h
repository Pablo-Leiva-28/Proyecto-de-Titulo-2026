#pragma once
/* Enlace Wi-Fi del nodo ACUÁTICO = ANFITRIÓN (solo capa ESP32).
   Copia de banco con publicación:
   - WIFI_AP_STA: al arrancar, un barrido. Si ve la red alterna, esa; si no aparece, la de casa.
     El SoftAP PT-ACUATICO (192.168.4.1) se levanta antes del begin, en el canal visto (o en el 1).
   - RED DE CASA (27-11-2026): el begin ya no bloquea el arranque y, si la red de casa no está
     o se cae, se reintenta sola desde la tarea "ingest" (30 s, 1, 2, 4 y luego cada 5 min).
     Los reintentos normales van en el canal actual de la radio, así PT-ACUATICO y ESP-NOW no
     se mueven. Cada 4.º reintento barre todos los canales por si el router cambió de canal:
     al asociar, el SoftAP y ESP-NOW pasan al canal del router y el ambiental se vuelve a unir solo.
     Nunca se corta una STA asociada ni se toca el SoftAP. Sin red de casa todo sigue como antes.
     PT_HOME_WIFI_ENABLED 0 en wifi_secrets.h apaga la STA (solo SoftAP + ESP-NOW).
     Con la STA arriba: http://pt-acuatico.local/api/state (mDNS) o la IP que imprime el serie.
   - El reintento automático del core sigue apagado: en STA_DISCONNECTED el core haría
     disconnect()+begin() por su cuenta. Los reintentos son solo los de sta_tick().
   - Las claves viven solo en wifi_secrets.h. No se imprimen por serie.
   - Sirve el tablero local y hace de proxy hacia el nodo ambiental (192.168.4.2).
   - Cada pocos segundos hace POST del mismo JSON de /api/state a PT_INGEST_URL,
     salvo con un cliente en el SoftAP o si /api/state se atendió hace menos de 4 s.
     El TLS de esa publicación tapa el GET: la app espera 1,2 s y marca el enlace caído.
   - El servidor web corre en una tarea FreeRTOS propia de baja prioridad.
   - Toda orden pasa por Controller::on_line. La red no escribe pines por su cuenta.

   GET  /                         -> tablero (Content-Encoding: gzip)
   GET  /api/state                -> estado del acuático + "amb"
   GET|POST /api/cmd?c=..&k=..    -> orden local. La red de casa, sin token, solo consigna y manual.
   ESP-NOW broadcast PTA1        -> el ambiental entrega su STATUS (mismo campo amb)
   ESP-NOW broadcast PTF1        -> t_ext_prev_c, t_ext_hat_c y track_ext (anuncio corto; se mezclan en amb)
   GET|POST /api/amb/report?k=..  -> el mismo STATUS, si alguien lo entrega por HTTP
   GET|POST /api/amb/cmd?c=..&k=..-> se reenvía a http://192.168.4.2/api/cmd
   MODO POR NODO (27-11-2026): cada nodo tiene su propio AUTO/MANUAL y lo guarda en NVS.
     El acuático ya no corrige el modo del ambiental. Solo le reenvía AUTO x cuando se pide
     explícitamente (global o nodo=ambiental) y reintenta hasta que el ambiental lo confirma.
     AUTO x sin "nodo" = los dos (compatibilidad con la app). nodo=acuatico|ambiental|ambos.
     GET /api/modo -> modos de los dos; GET /api/modo?nodo=..&auto=0|1 -> fija.
     PT_MODO_GLOBAL 1 (wifi_secrets.h o flag) vuelve al modo global de antes.
   CORS: Access-Control-Allow-Origin: *

   [VERIFICAR] en placa: canal Wi-Fi, TLS hacia Vercel y estabilidad AP+STA. */
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <WiFiUdp.h>
#include <ESPmDNS.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_netif.h>
#include <esp_task_wdt.h>
#include <ctype.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wifi_secrets.h"
#include "dashboard_gz.h"
#include "amb_link.h"

#ifndef PT_INGEST_URL
#define PT_INGEST_URL ""
#endif
/* Red de casa: PT_WIFI_SSID / PT_WIFI_PASS (nombres de siempre). También se aceptan
   HOME_WIFI_SSID / HOME_WIFI_PASS. PT_HOME_WIFI_ENABLED 0 la desactiva. */
#if !defined(PT_WIFI_SSID) && defined(HOME_WIFI_SSID)
#define PT_WIFI_SSID HOME_WIFI_SSID
#endif
#if !defined(PT_WIFI_PASS) && defined(HOME_WIFI_PASS)
#define PT_WIFI_PASS HOME_WIFI_PASS
#endif
#ifndef PT_WIFI_SSID
#define PT_WIFI_SSID ""
#endif
#ifndef PT_WIFI_PASS
#define PT_WIFI_PASS ""
#endif
#ifndef PT_MODO_GLOBAL
#define PT_MODO_GLOBAL 0
#endif
#ifndef PT_HOME_WIFI_ENABLED
#if defined(HOME_WIFI_ENABLED)
#define PT_HOME_WIFI_ENABLED HOME_WIFI_ENABLED
#else
#define PT_HOME_WIFI_ENABLED 1
#endif
#endif
#ifndef PT_INGEST_KEY
#define PT_INGEST_KEY ""
#endif

namespace net {

typedef void (*CmdFn)(const char *line, char *reply, size_t n);
typedef void (*StateFn)(char *buf, size_t n);

static const char *kApSsid = "PT-ACUATICO";
static const IPAddress kApIp(192, 168, 4, 1), kApMask(255, 255, 255, 0);
static const char *kAmbBase = "http://192.168.4.2";
static const uint16_t kAmbTimeoutMs = 1500;
static const unsigned long kIngestMs = 5000;

static WebServer g_srv(80);
static CmdFn g_cmd = nullptr;
static StateFn g_state = nullptr;
static aqua::AmbCache g_amb;
static SemaphoreHandle_t g_amb_mx = nullptr;
static SemaphoreHandle_t g_http_mx = nullptr;
static bool g_ap_on = false;
static bool g_sta_logged = false;
static bool g_sta_fail_logged = false;
static bool g_sta_fija = false;
static bool g_sta_cerrada = false;
static bool g_sta_cortada = false;
static bool g_wifi_evento = false;
static bool g_url_warned = false;
static bool g_key_warned = false;
static bool g_ingest_pausa_dicha = false;
static volatile unsigned long g_api_ms = 0;
/* Modo global (ver mode_sync). */
static volatile bool g_mode_force = false;
/* Modo pedido explícitamente para el ambiental: -1 nada pendiente. */
static volatile int g_amb_want = -1;
static unsigned long g_amb_want_ms = 0;
static const unsigned long kAmbWantMaxMs = 300000UL;   // 5 min intentando; luego se suelta
static unsigned long g_mode_hold_until = 0;   // espera un reporte fresco tras reenviar

static bool token_ok() {
    String key = g_srv.hasArg("k") ? g_srv.arg("k") : g_srv.header("X-PT-Key");
    return strlen(PT_API_TOKEN) > 0 && strncmp(PT_API_TOKEN, "[PENDIENTE", 10) != 0 && key == PT_API_TOKEN;
}

static bool misma_subred(const IPAddress &ip, const IPAddress &base, const IPAddress &mask) {
    for (int i = 0; i < 4; ++i)
        if ((ip[i] & mask[i]) != (base[i] & mask[i])) return false;
    return true;
}

/* El teléfono en la red de casa llega por la STA. El SoftAP sigue pidiendo token. */
static bool misma_lan_sta() {
    if (WiFi.status() != WL_CONNECTED) return false;
    const IPAddress ip = g_srv.client().remoteIP();
    const IPAddress me = WiFi.localIP();
    const IPAddress mask = WiFi.subnetMask();
    if (mask == IPAddress(0, 0, 0, 0) || !misma_subred(ip, me, mask)) return false;
    const IPAddress ap(192, 168, 4, 1);
    const IPAddress apMask(255, 255, 255, 0);
    if (misma_subred(ip, ap, apMask) && !misma_subred(me, ap, apMask)) return false;
    return true;
}

/* Sin token, la red de casa solo acepta consigna, modo y actuadores del demo. */
static bool lan_cmd_ok(const char *c, bool amb) {
    if (!c) return false;
    if (strcmp(c, "AUTO 0") == 0 || strcmp(c, "AUTO 1") == 0) return true;
    if (strncmp(c, "SET TEMP ", 9) == 0) return true;
    if (amb && (strcmp(c, "TRACK EXT 0") == 0 || strcmp(c, "TRACK EXT 1") == 0)) return true;
    if (amb) {
        if (strncmp(c, "SET HUM ", 8) == 0) return true;
        return strcmp(c, "FAN 1 0") == 0 || strcmp(c, "FAN 1 1") == 0 ||
               strcmp(c, "FAN 2 0") == 0 || strcmp(c, "FAN 2 1") == 0 ||
               strcmp(c, "HEAT 0") == 0 || strcmp(c, "HEAT 1") == 0;
    }
    if (strcmp(c, "HUMID 0") == 0 || strcmp(c, "HUMID 1") == 0) return true;
    if (strcmp(c, "HUMIDEN 0") == 0 || strcmp(c, "HUMIDEN 1") == 0) return true;
    if (strncmp(c, "SET LEVEL ", 10) == 0) return true;
    if (strncmp(c, "SET TURBWAIT ", 13) == 0) return true;
    return strlen(c) == 8 && strncmp(c, "PUMP ", 5) == 0 &&
           c[5] >= '1' && c[5] <= '3' && c[6] == ' ' && (c[7] == '0' || c[7] == '1');
}

/* Lista blanca de órdenes al acuático. */
static bool allowed(const char *c) {
    static const char *ok[] = {"PUMP ", "AUTO ", "CLEAR", "SET ", "ROLE ", "STATUS", "HUMID ", "HUMIDEN "};
    for (const char *p : ok) if (strncmp(c, p, strlen(p)) == 0) return true;
    return false;
}

static void cors() {
    g_srv.sendHeader("Access-Control-Allow-Origin", "*");
    g_srv.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    g_srv.sendHeader("Access-Control-Allow-Headers", "Content-Type, X-PT-Key");
    g_srv.sendHeader("Cache-Control", "no-store");
}

static void reply_json(int code, const String &body) { cors(); g_srv.send(code, "application/json", body); }

static String esc(const char *s) {
    String o; for (const char *p = s; *p; ++p) { if (*p == '"' || *p == '\\') o += '\\'; if ((unsigned char)*p >= 0x20) o += *p; }
    return o;
}

static bool clean_cmd(String &c) {
    c.trim();
    return c.length() > 0 && c.length() <= 70 && c.indexOf('\n') < 0 && c.indexOf('\r') < 0;
}

static void h_root() {
    g_srv.sendHeader("Content-Encoding", "gzip");
    g_srv.sendHeader("Cache-Control", "no-cache");
    g_srv.send_P(200, "text/html; charset=utf-8", reinterpret_cast<const char *>(kDashboardGz), kDashboardGzLen);
}

static int json_auto(const char *j);

/* Mismo JSON que ve /api/state y que se publica al panel.
   Campos nuevos (modo por nodo): auto_acu (= auto, el del acuático), auto_amb (= amb.auto,
   null sin enlace fresco) y modo_por_nodo (1; 0 si se compiló con PT_MODO_GLOBAL 1). */
static bool build_state(char *dst, size_t n) {
    if (!g_state || !dst || n < 64) return false;
    char *own = static_cast<char *>(malloc(768));
    char *amb = static_cast<char *>(malloc(aqua::kAmbMaxJson + 64));
    if (!own || !amb) { free(own); free(amb); return false; }
    g_state(own, 768);
    const size_t own_len = strlen(own);
    bool ok = own_len >= 2 && own[own_len - 1] == '}';
    if (ok) {
        if (xSemaphoreTake(g_amb_mx, pdMS_TO_TICKS(250)) != pdTRUE) ok = false;
        else {
            g_amb.to_json(amb, aqua::kAmbMaxJson + 64, millis());
            xSemaphoreGive(g_amb_mx);
            const bool sta = WiFi.status() == WL_CONNECTED;
            const int a_acu = json_auto(own);
            const int a_amb = strstr(amb, "\"link\":\"ok\"") != nullptr ? json_auto(amb) : -1;
            char s_acu[6], s_amb[6];
            snprintf(s_acu, sizeof s_acu, "%s", a_acu < 0 ? "null" : (a_acu ? "1" : "0"));
            snprintf(s_amb, sizeof s_amb, "%s", a_amb < 0 ? "null" : (a_amb ? "1" : "0"));
            const int wrote = snprintf(dst, n,
                                       "%.*s,\"uptime_s\":%lu,\"wifi\":\"%s\",\"clients\":%u,"
                                       "\"auto_acu\":%s,\"auto_amb\":%s,\"modo_por_nodo\":%d,\"amb\":%s}",
                                       static_cast<int>(own_len - 1), own,
                                       millis() / 1000UL,
                                       sta ? "ap+sta" : "ap",
                                       static_cast<unsigned>(WiFi.softAPgetStationNum()),
                                       s_acu, s_amb, PT_MODO_GLOBAL ? 0 : 1,
                                       amb);
            ok = wrote > 0 && static_cast<size_t>(wrote) < n;
        }
    }
    free(own);
    free(amb);
    return ok;
}

static void h_state() {
    g_api_ms = millis();
    char *body = static_cast<char *>(malloc(1536));
    if (!body || !build_state(body, 1536)) {
        free(body);
        reply_json(500, "{\"ok\":false,\"reply\":\"estado incompleto\"}");
        return;
    }
    reply_json(200, body);
    free(body);
}

enum { NODO_ACUATICO = 1, NODO_AMBIENTAL = 2, NODO_AMBOS = 3 };
static bool nodo_arg(int *nodo);
static void modo_fijar(int nodo, int a);

static void h_cmd() {
    const bool lan = misma_lan_sta();
    if (!token_ok() && !lan) { reply_json(401, "{\"ok\":false,\"reply\":\"token invalido\"}"); return; }
    String c = g_srv.arg("c");
    if (!clean_cmd(c) || !allowed(c.c_str()) || (!token_ok() && !lan_cmd_ok(c.c_str(), false))) {
        reply_json(400, "{\"ok\":false,\"reply\":\"orden no permitida\"}");
        return;
    }
    const bool es_auto = c == "AUTO 0" || c == "AUTO 1";
    int nodo = NODO_AMBOS;
    if (es_auto && !nodo_arg(&nodo)) { reply_json(400, "{\"ok\":false,\"reply\":\"nodo: acuatico, ambiental o ambos\"}"); return; }
    if (es_auto && !PT_MODO_GLOBAL) { modo_fijar(nodo, c == "AUTO 1" ? 1 : 0); return; }
    char r[512] = {0};
    g_cmd(c.c_str(), r, sizeof r);
    Serial.printf("net cmd: %s -> %s\n", c.c_str(), r);
    const bool ok = strncmp(r, "rechazo", 7) != 0;
#if PT_MODO_GLOBAL
    /* AUTO/PUMP/HUMID pueden cambiar el modo: el ambiental se alinea de inmediato. */
    if (ok && (c.startsWith("AUTO ") || c.startsWith("PUMP ") || c.startsWith("HUMID "))) {
        g_mode_hold_until = 0;
        g_mode_force = true;
    }
#endif
    if (c == "STATUS") { reply_json(200, String(r)); return; }
    reply_json(ok ? 200 : 409, String("{\"ok\":") + (ok ? "true" : "false") + ",\"reply\":\"" + esc(r) + "\"}");
}

static void h_amb_report() {
    if (!token_ok()) { reply_json(401, "{\"ok\":false}"); return; }
    String j = g_srv.hasArg("plain") && g_srv.method() == HTTP_POST ? g_srv.arg("plain") : g_srv.arg("j");
    j.trim();
    xSemaphoreTake(g_amb_mx, portMAX_DELAY);
    const bool ok = g_amb.store(j.c_str(), millis());
    xSemaphoreGive(g_amb_mx);
    reply_json(ok ? 200 : 400, ok ? "{\"ok\":true}" : "{\"ok\":false,\"reply\":\"reporte invalido\"}");
}

static String url_enc(const String &s) {
    static const char *hex = "0123456789ABCDEF";
    String o;
    for (size_t i = 0; i < s.length(); ++i) {
        const char ch = s[i];
        if (isalnum((unsigned char)ch) || ch == '-' || ch == '_' || ch == '.') o += ch;
        else { o += '%'; o += hex[(ch >> 4) & 0xF]; o += hex[ch & 0xF]; }
    }
    return o;
}

/* ===== MODO GLOBAL (manual/automático) =====
   El acuático manda el modo de los dos nodos. AUTO 0/1 que llegue por /api/cmd o por
   /api/amb/cmd se aplica aquí y en el ambiental. Una orden FAN/HEAT pasa los dos a MANUAL.
   mode_sync() (tarea web, ~1 s) compara el "auto" del último reporte ESP-NOW del ambiental
   con el propio y, si difieren, le reenvía AUTO x (p.ej. si el ambiental se reinició, ya que
   arranca en automático, o si se perdió un reenvío). */
static unsigned long g_mode_check_ms = 0;
static const unsigned long kModeCheckMs = 1000;
static const unsigned long kModeHoldMs = 2500;

static int json_auto(const char *j) {
    if (!j) return -1;
    const char *p = strstr(j, "\"auto\":");
    if (!p) return -1;
    p += 7;
    while (*p == ' ') ++p;
    if (*p == '0') return 0;
    if (*p == '1') return 1;
    return -1;
}

/* auto propio: 1 automático, 0 manual, -1 sin dato. */
static int own_auto() {
    if (!g_state) return -1;
    char *own = static_cast<char *>(malloc(768));
    if (!own) return -1;
    g_state(own, 768);
    const int a = json_auto(own);
    free(own);
    return a;
}

/* auto del ambiental según su último reporte; -1 si no hay enlace fresco. */
static int amb_auto_cached() {
    if (!g_amb_mx) return -1;
    char *amb = static_cast<char *>(malloc(aqua::kAmbMaxJson + 64));
    if (!amb) return -1;
    int a = -1;
    if (xSemaphoreTake(g_amb_mx, pdMS_TO_TICKS(50)) == pdTRUE) {
        g_amb.to_json(amb, aqua::kAmbMaxJson + 64, millis());
        xSemaphoreGive(g_amb_mx);
        if (strstr(amb, "\"link\":\"ok\"") != nullptr) a = json_auto(amb);
    }
    free(amb);
    return a;
}

/* Reenvía una orden al ambiental. Devuelve el código HTTP (<=0 sin respuesta). */
static int amb_forward(const String &c, String *body) {
    if (xSemaphoreTake(g_http_mx, pdMS_TO_TICKS(2000)) != pdTRUE) return -100;
    int code = -1;
    {
        WiFiClient cl;
        HTTPClient http;
        http.setConnectTimeout(kAmbTimeoutMs);
        http.setTimeout(kAmbTimeoutMs);
        const String url = String(kAmbBase) + "/api/cmd?c=" + url_enc(c) + "&k=" + url_enc(PT_API_TOKEN);
        if (http.begin(cl, url)) {
            code = http.GET();
            if (code > 0 && body) *body = http.getString();
            http.end();
        }
    }
    xSemaphoreGive(g_http_mx);
    return code;
}

static bool is_amb_manual_cmd(const String &c) {
    return c == "FAN 1 0" || c == "FAN 1 1" || c == "FAN 2 0" || c == "FAN 2 1" || c == "HEAT 1" || c == "HEAT 0";
}

/* Lee ?nodo=. Sin parámetro = ambos. false si el valor no se reconoce. */
static bool nodo_arg(int *nodo) {
    *nodo = NODO_AMBOS;
    if (!g_srv.hasArg("nodo")) return true;
    String v = g_srv.arg("nodo");
    v.trim();
    v.toLowerCase();
    if (v == "" || v == "ambos" || v == "todos") *nodo = NODO_AMBOS;
    else if (v == "acuatico" || v == "acu" || v == "agua") *nodo = NODO_ACUATICO;
    else if (v == "ambiental" || v == "amb" || v == "aire") *nodo = NODO_AMBIENTAL;
    else return false;
    return true;
}

static void amb_want(int a);
static int amb_auto_cached();
static int own_auto();

/* Fija el modo de uno o los dos nodos y responde con los dos modos.
   El del ambiental se entrega desde mode_sync (tarea web) y se reintenta hasta 5 min. */
static void modo_fijar(int nodo, int a) {
    const char *cmd = a ? "AUTO 1" : "AUTO 0";
    if (nodo & NODO_ACUATICO) {
        char r[64] = {0};
        g_cmd(cmd, r, sizeof r);
        Serial.printf("modo: acuatico %s -> %s\n", cmd, r);
    }
    if (nodo & NODO_AMBIENTAL) amb_want(a);
    const int acu = own_auto();
    const int amb = amb_auto_cached();
    char b[200];
    snprintf(b, sizeof b,
             "{\"ok\":true,\"reply\":\"auto ok %d\",\"nodo\":\"%s\",\"auto_acu\":%s,\"auto_amb\":%s,\"amb_pendiente\":%s}",
             a, nodo == NODO_AMBOS ? "ambos" : (nodo == NODO_ACUATICO ? "acuatico" : "ambiental"),
             acu < 0 ? "null" : (acu ? "1" : "0"), amb < 0 ? "null" : (amb ? "1" : "0"),
             (nodo & NODO_AMBIENTAL) ? "true" : "false");
    reply_json(200, b);
}

/* GET /api/modo                      -> {"auto_acu":..,"auto_amb":..,"amb_pendiente":..}
   GET /api/modo?nodo=ambiental&auto=1 -> fija (mismo permiso que /api/cmd: token, o red de casa). */
static void h_modo() {
    if (!g_srv.hasArg("auto")) {
        const int acu = own_auto();
        const int amb = amb_auto_cached();
        const int want = g_amb_want;
        char b[200];
        snprintf(b, sizeof b,
                 "{\"ok\":true,\"modo_por_nodo\":%d,\"auto_acu\":%s,\"auto_amb\":%s,\"amb_pendiente\":%s}",
                 PT_MODO_GLOBAL ? 0 : 1, acu < 0 ? "null" : (acu ? "1" : "0"), amb < 0 ? "null" : (amb ? "1" : "0"),
                 want < 0 ? "null" : (want ? "1" : "0"));
        reply_json(200, b);
        return;
    }
    if (!token_ok() && !misma_lan_sta()) { reply_json(401, "{\"ok\":false,\"reply\":\"token invalido\"}"); return; }
    String v = g_srv.arg("auto");
    v.trim();
    int nodo = NODO_AMBOS;
    if ((v != "0" && v != "1") || !nodo_arg(&nodo)) {
        reply_json(400, "{\"ok\":false,\"reply\":\"usa auto=0|1 y nodo=acuatico|ambiental|ambos\"}");
        return;
    }
    if (PT_MODO_GLOBAL) nodo = NODO_AMBOS;
    modo_fijar(nodo, v == "1" ? 1 : 0);
}


static void amb_want(int a) {
    g_amb_want_ms = millis();
    g_amb_want = a;
    g_mode_hold_until = 0;
    g_mode_force = true;
}

static void mode_sync() {
    const unsigned long now = millis();
    const bool force = g_mode_force;
    if (!force && now - g_mode_check_ms < kModeCheckMs) return;
    g_mode_check_ms = now;
    if (static_cast<long>(now - g_mode_hold_until) < 0) return;
    g_mode_force = false;
#if !PT_MODO_GLOBAL
    /* Modo por nodo: solo se entrega un AUTO x pedido. Nunca se copia el modo del acuático. */
    const int want = g_amb_want;
    if (want < 0) return;
    const int amb_now = amb_auto_cached();
    if (amb_now == want) {
        g_amb_want = -1;
        Serial.printf("modo: ambiental confirmo %s\n", want ? "AUTO" : "MANUAL");
        return;
    }
    if (now - g_amb_want_ms > kAmbWantMaxMs) {
        g_amb_want = -1;
        Serial.println("modo: el ambiental no confirmo en 5 min; se deja de insistir");
        return;
    }
    if (amb_now < 0) { g_mode_hold_until = now + 2000UL; return; }   // sin enlace: espera reporte
    const String cw = want ? "AUTO 1" : "AUTO 0";
    const int cwc = amb_forward(cw, nullptr);
    g_mode_hold_until = millis() + (cwc == 200 ? kModeHoldMs : 10000UL);
    Serial.printf("modo: ambiental -> %s (%d)\n", cw.c_str(), cwc);
    return;
#endif
    const int mine = own_auto();
    const int amb = amb_auto_cached();
    if (mine < 0 || amb < 0 || mine == amb) return;
    const String c = mine ? "AUTO 1" : "AUTO 0";
    const int code = amb_forward(c, nullptr);
    /* Si el ambiental no respondió 200 (sin enlace, token distinto), reintenta cada 10 s. */
    g_mode_hold_until = millis() + (code == 200 ? kModeHoldMs : 10000UL);
    Serial.printf("modo: ambiental en %s, acuatico en %s -> %s (%d)\n",
                  amb ? "AUTO" : "MANUAL", mine ? "AUTO" : "MANUAL", c.c_str(), code);
}

/* Corre en la tarea web (no en loop()). Comparte el cliente HTTP con la publicación. */
static void h_amb_cmd() {
    const bool lan = misma_lan_sta();
    if (!token_ok() && !lan) { reply_json(401, "{\"ok\":false,\"reply\":\"token invalido\"}"); return; }
    String c = g_srv.arg("c");
    if (!clean_cmd(c) || !aqua::amb_cmd_allowed(c.c_str()) || (!token_ok() && !lan_cmd_ok(c.c_str(), true))) {
        reply_json(400, "{\"ok\":false,\"reply\":\"orden no permitida\"}");
        return;
    }
    const bool es_auto = c == "AUTO 0" || c == "AUTO 1";
#if !PT_MODO_GLOBAL
    /* Modo por nodo. AUTO x por aquí sin "nodo" sigue valiendo para los dos (la app actual
       lo manda a /api/cmd y a /api/amb/cmd). nodo=ambiental solo cambia el ambiental.
       FAN/HEAT pasan a MANUAL solo al ambiental (lo hace él mismo); el acuático no se toca. */
    if (es_auto) {
        int nodo = NODO_AMBOS;
        if (!nodo_arg(&nodo)) { reply_json(400, "{\"ok\":false,\"reply\":\"nodo: acuatico, ambiental o ambos\"}"); return; }
        if (nodo == NODO_ACUATICO) { modo_fijar(nodo, c == "AUTO 1" ? 1 : 0); return; }
        if (nodo == NODO_AMBOS) {
            char r[64] = {0};
            g_cmd(c.c_str(), r, sizeof r);
            Serial.printf("modo: acuatico %s (via /api/amb/cmd) -> %s\n", c.c_str(), r);
        }
        g_amb_want_ms = millis();
        g_amb_want = c == "AUTO 1" ? 1 : 0;   // si el reenvío de abajo falla, mode_sync reintenta
    } else if (is_amb_manual_cmd(c)) {
        g_amb_want = -1;                       // una orden manual manda sobre un AUTO pendiente
    }
    if (false) {
#else
    /* Modo global: AUTO x al ambiental también vale para el acuático, y una orden manual
       al ambiental pasa el acuático a MANUAL (si no, la sincronización lo devolvería a AUTO). */
    if (es_auto) {
        char r[64] = {0};
        g_cmd(c.c_str(), r, sizeof r);
        Serial.printf("modo: %s (via ambiental) -> %s\n", c.c_str(), r);
#endif
    } else if (PT_MODO_GLOBAL && is_amb_manual_cmd(c) && own_auto() == 1) {
        char r[64] = {0};
        g_cmd("AUTO 0", r, sizeof r);
        Serial.printf("modo: MANUAL por orden %s -> %s\n", c.c_str(), r);
    }
    String body;
    const int code = amb_forward(c, &body);
    if (c.startsWith("AUTO ") || is_amb_manual_cmd(c)) g_mode_hold_until = millis() + kModeHoldMs;
    if (code == -100) {
        reply_json(504, "{\"ok\":false,\"reply\":\"http ocupado\"}");
        return;
    }
    if (code <= 0) {
        Serial.printf("amb cmd: %s -> sin respuesta (%d)\n", c.c_str(), code);
        g_mode_hold_until = 0;
        g_mode_force = true;   // reintenta el modo apenas haya reporte fresco
        reply_json(504, "{\"ok\":false,\"reply\":\"ambiental sin enlace\"}");
        return;
    }
    if (body.length() > 600) body = "{\"ok\":false,\"reply\":\"respuesta demasiado larga\"}";
    Serial.printf("amb cmd: %s -> %d\n", c.c_str(), code);
    reply_json(code, body);
}

/* En AP+STA el netif por defecto puede quedar en el SoftAP y el DNS de Vercel no sale. */
static void prefer_sta_netif() {
    if (WiFi.status() != WL_CONNECTED) return;
    esp_netif_t *sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (sta) esp_netif_set_default_netif(sta);
}

static void ingest_once() {
    if (WiFi.status() != WL_CONNECTED) {
        if (g_sta_logged) {
            Serial.println("sta: sin enlace");
            g_sta_logged = false;
            g_sta_fail_logged = true;
        } else if (!g_sta_fail_logged && millis() > 20000) {
            Serial.println("sta: sin enlace");
            g_sta_fail_logged = true;
        }
        return;
    }
    if (!g_sta_logged) {
        Serial.printf("sta: conectado ip=%s\n", WiFi.localIP().toString().c_str());
        g_sta_logged = true;
        g_sta_fail_logged = false;
    }
    if (PT_INGEST_URL[0] == '\0' || strstr(PT_INGEST_URL, "PENDIENTE") != nullptr) {
        if (!g_url_warned) {
            Serial.println("ingest: URL pendiente; no se publica");
            g_url_warned = true;
        }
        return;
    }
    if (PT_INGEST_KEY[0] == '\0' || strncmp(PT_INGEST_KEY, "[PENDIENTE", 10) == 0) {
        if (!g_key_warned) {
            Serial.println("ingest: clave pendiente; no se publica");
            g_key_warned = true;
        }
        return;
    }
    /* La app pide /api/state cada 1 s y corta a los 1,2 s. El POST TLS puede
       ocupar la radio y el heap varios segundos y esa lectura falla. */
    const unsigned long api = g_api_ms;
    const bool app_local = WiFi.softAPgetStationNum() > 0 || (api != 0 && millis() - api < 4000UL);
    if (app_local) {
        if (!g_ingest_pausa_dicha) {
            Serial.println("ingest: pausa mientras la app lee el SoftAP");
            g_ingest_pausa_dicha = true;
        }
        return;
    }
    g_ingest_pausa_dicha = false;
    char *body = static_cast<char *>(malloc(1536));
    if (!body) return;
    if (!build_state(body, 1536)) {
        free(body);
        Serial.println("ingest: estado incompleto");
        return;
    }
    if (xSemaphoreTake(g_http_mx, pdMS_TO_TICKS(2000)) != pdTRUE) {
        free(body);
        Serial.println("ingest: http ocupado");
        return;
    }
    const unsigned long api2 = g_api_ms;
    if (WiFi.softAPgetStationNum() > 0 || (api2 != 0 && millis() - api2 < 4000UL)) {
        xSemaphoreGive(g_http_mx);
        free(body);
        if (!g_ingest_pausa_dicha) {
            Serial.println("ingest: pausa mientras la app lee el SoftAP");
            g_ingest_pausa_dicha = true;
        }
        return;
    }
    WiFiClientSecure *client = new (std::nothrow) WiFiClientSecure();
    int code = -1;
    if (!client) {
        xSemaphoreGive(g_http_mx);
        free(body);
        Serial.println("ingest: sin memoria");
        return;
    }
    prefer_sta_netif();
    /* [PENDIENTE_VERIFICACION] cadena TLS de Vercel: no se ancla el certificado. */
    client->setInsecure();
    client->setTimeout(8); /* segundos, API de WiFiClient */
    {
        HTTPClient http;
        http.setConnectTimeout(4000);
        http.setTimeout(4000);
        if (http.begin(*client, PT_INGEST_URL)) {
            http.addHeader("Content-Type", "application/json");
            http.addHeader("X-PT-Ingest", PT_INGEST_KEY);
            code = http.POST(body);
            http.end();
        }
    }
    delete client;
    xSemaphoreGive(g_http_mx);
    free(body);
    if (code > 0) Serial.printf("ingest: %d\n", code);
    else Serial.printf("ingest: fallo %d\n", code);
}

static void sta_tick();

static void ingest_task(void *) {
    for (;;) {
        const unsigned long t0 = millis();
        sta_tick();
        ingest_once();
        const unsigned long spent = millis() - t0;
        const unsigned long wait = spent >= kIngestMs ? 200UL : kIngestMs - spent;
        vTaskDelay(pdMS_TO_TICKS(wait));
    }
}

static const size_t kNowJsonMax = 240;
static const size_t kNowFcMax = 96;   // anuncio PTF1 (t_ext_prev_c, t_ext_hat_c, track_ext)
static portMUX_TYPE g_now_mux = portMUX_INITIALIZER_UNLOCKED;
static char g_now_json[kNowJsonMax + 1];
static char g_now_fc[kNowFcMax + 1];
static volatile bool g_now_ready = false;
static volatile bool g_now_fc_ready = false;
static volatile bool g_now_bad = false;
static bool g_now_linked = false;
static bool g_now_reject_said = false;
static bool g_now_invalid_said = false;

static uint32_t token_fnv() {
    uint32_t h = 2166136261u;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(PT_API_TOKEN); *p; ++p) {
        h ^= *p;
        h *= 16777619u;
    }
    return h;
}

static bool token_mark_ok(uint32_t got) {
    return strlen(PT_API_TOKEN) > 0 && strncmp(PT_API_TOKEN, "[PENDIENTE", 10) != 0 && got == token_fnv();
}

/* La radio llama esto desde la tarea Wi-Fi: solo copia. web_task mete el JSON en amb.
   PTA1 = STATUS clásico. PTF1 = t_ext_prev_c, t_ext_hat_c y track_ext (no caben en PTA1, tope 240 B). */
static void now_push(const uint8_t *data, int len) {
    if (!data || len < 9) return;
    const bool pta1 = memcmp(data, "PTA1", 4) == 0;
    const bool ptf1 = memcmp(data, "PTF1", 4) == 0;
    if (!pta1 && !ptf1) return;
    const int maxp = pta1 ? static_cast<int>(8 + kNowJsonMax) : static_cast<int>(8 + kNowFcMax);
    if (len > maxp) return;
    uint32_t got = 0;
    memcpy(&got, data + 4, 4);
    if (!token_mark_ok(got)) {
        g_now_bad = true;
        return;
    }
    const int jlen = len - 8;
    portENTER_CRITICAL(&g_now_mux);
    if (pta1) {
        memcpy(g_now_json, data + 8, static_cast<size_t>(jlen));
        g_now_json[jlen] = '\0';
        g_now_ready = true;
    } else {
        memcpy(g_now_fc, data + 8, static_cast<size_t>(jlen));
        g_now_fc[jlen] = '\0';
        g_now_fc_ready = true;
    }
    portEXIT_CRITICAL(&g_now_mux);
}

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
static void on_now(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
    (void)info;
    now_push(data, len);
}
#else
static void on_now(const uint8_t *mac, const uint8_t *data, int len) {
    (void)mac;
    now_push(data, len);
}
#endif

static void now_apply() {
    if (g_now_bad) {
        g_now_bad = false;
        if (!g_now_reject_said) {
            g_now_reject_said = true;
            Serial.println("espnow: reporte rechazado");
        }
    }
    if (!g_now_ready && !g_now_fc_ready) return;
    char json[kNowJsonMax + 1];
    char fc[kNowFcMax + 1];
    bool got_status = false, got_fc = false;
    portENTER_CRITICAL(&g_now_mux);
    if (g_now_ready) {
        memcpy(json, g_now_json, sizeof json);
        g_now_ready = false;
        got_status = true;
    }
    if (g_now_fc_ready) {
        memcpy(fc, g_now_fc, sizeof fc);
        g_now_fc_ready = false;
        got_fc = true;
    }
    portEXIT_CRITICAL(&g_now_mux);
    if (xSemaphoreTake(g_amb_mx, pdMS_TO_TICKS(50)) != pdTRUE) {
        portENTER_CRITICAL(&g_now_mux);
        if (got_status && !g_now_ready) {
            memcpy(g_now_json, json, sizeof json);
            g_now_ready = true;
        }
        if (got_fc && !g_now_fc_ready) {
            memcpy(g_now_fc, fc, sizeof fc);
            g_now_fc_ready = true;
        }
        portEXIT_CRITICAL(&g_now_mux);
        return;
    }
    bool ok = true;
    if (got_status) ok = g_amb.store(json, millis());
    if (ok && got_fc) g_amb.merge_forecast_json(fc, millis());
    xSemaphoreGive(g_amb_mx);
    if (!ok) {
        if (!g_now_invalid_said) {
            g_now_invalid_said = true;
            Serial.println("espnow: reporte invalido");
        }
        return;
    }
    g_now_invalid_said = false;
    if (got_status && !g_now_linked) {
        g_now_linked = true;
        Serial.println("espnow: ambiental enlazado");
    }
}

static void now_start() {
    if (esp_now_init() != ESP_OK) {
        Serial.println("espnow: no inicio");
        return;
    }
    if (esp_now_register_recv_cb(on_now) != ESP_OK) {
        Serial.println("espnow: sin escucha");
        return;
    }
    Serial.println("espnow: escucha lecturas del ambiental");
}

static WiFiUDP g_beacon;
static bool g_beacon_on = false;
static bool g_mdns = false;
static unsigned long g_beacon_ms = 0;

static void anunciar_lan() {
    if (WiFi.status() != WL_CONNECTED) return;
    if (millis() - g_beacon_ms < 2000) return;
    g_beacon_ms = millis();
    if (!g_mdns) {
        g_mdns = MDNS.begin("pt-acuatico");
        if (g_mdns) MDNS.addService("http", "tcp", 80);
    }
    if (!g_beacon_on) g_beacon_on = g_beacon.begin(42101) == 1;
    if (!g_beacon_on) return;
    const IPAddress ip = WiFi.localIP();
    const IPAddress mask = WiFi.subnetMask();
    const IPAddress bcast(
        static_cast<uint8_t>(ip[0] | static_cast<uint8_t>(~mask[0])),
        static_cast<uint8_t>(ip[1] | static_cast<uint8_t>(~mask[1])),
        static_cast<uint8_t>(ip[2] | static_cast<uint8_t>(~mask[2])),
        static_cast<uint8_t>(ip[3] | static_cast<uint8_t>(~mask[3])));
    if (!g_beacon.beginPacket(bcast, 42100)) return;
    const uint8_t aviso[] = {'P', 'T', '-', 'A', 'C', 'U', 'A', 'T', 'I', 'C', 'O'};
    g_beacon.write(aviso, sizeof aviso);
    g_beacon.endPacket();
}

static void web_task(void *) {
    for (;;) {
        now_apply();
        anunciar_lan();
        g_srv.handleClient();
        mode_sync();
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}

#ifndef PT_WIFI_SSID_ALT
#define PT_WIFI_SSID_ALT ""
#endif
#ifndef PT_WIFI_PASS_ALT
#define PT_WIFI_PASS_ALT ""
#endif

/* El core responde a STA_DISCONNECTED (motivo distinto de ASSOC_LEAVE) con
   disconnect()+begin() si el reintento automático sigue activo, y lo hace antes
   de este callback. Aquí solo se deja apagado. No se corta la STA ni se llama begin. */
static void on_wifi_event(arduino_event_id_t event, arduino_event_info_t info) {
    (void)info;
    if (event != ARDUINO_EVENT_WIFI_STA_DISCONNECTED) return;
    WiFi.setAutoReconnect(false);
    if (!g_sta_cerrada || g_sta_cortada) return;
    g_sta_cortada = true;
    Serial.println("sta: enlace caido; se reintenta solo (PT-ACUATICO y ESP-NOW siguen)");
}

/* Red elegida al arrancar (o la de casa si el barrido no vio ninguna). nullptr = sin STA. */
static const char *g_sta_ssid = nullptr;
static const char *g_sta_pass = nullptr;
static bool g_sta_up = false;
static int g_sta_ch = 0;
static unsigned long g_sta_try_ms = 0;
static unsigned long g_sta_wait_ms = 30000UL;
static unsigned long g_sta_ip_ms = 0;
static unsigned g_sta_fallos = 0;
static const unsigned long kStaWaitMaxMs = 300000UL;   // 5 min entre reintentos como máximo
static const unsigned kStaBarridoCada = 4;             // 1 de cada 4 reintentos barre todos los canales
static const unsigned long kStaIpLogMs = 600000UL;     // recuerda la IP por serie cada 10 min

static void sta_log_ip(const char *pre) {
    Serial.printf("%s canal=%d ip=%s  ->  http://pt-acuatico.local/api/state  o  http://%s/api/state\n",
                  pre, WiFi.channel(), WiFi.localIP().toString().c_str(), WiFi.localIP().toString().c_str());
}

/* Sin bloquear: la llama ingest_task cada ~5 s. Nunca corta una STA asociada ni el SoftAP. */
static void sta_tick() {
    if (!g_sta_ssid || !g_sta_pass) return;
    const unsigned long now = millis();
    if (WiFi.status() == WL_CONNECTED) {
        if (!g_sta_up) {
            g_sta_up = true;
            g_sta_cerrada = true;
            g_sta_cortada = false;
            g_sta_fallos = 0;
            g_sta_logged = true;
            g_sta_fail_logged = false;
            g_sta_wait_ms = 30000UL;
            WiFi.setAutoReconnect(false);
            prefer_sta_netif();
            const int ch = WiFi.channel();
            sta_log_ip("sta: red de casa conectada");
            if (g_sta_ch >= 1 && ch != g_sta_ch)
                Serial.printf("wifi: el router esta en el canal %d; PT-ACUATICO y ESP-NOW pasan a ese canal\n", ch);
            g_sta_ch = ch;
            g_sta_ip_ms = now;
        } else if (now - g_sta_ip_ms >= kStaIpLogMs) {
            g_sta_ip_ms = now;
            sta_log_ip("sta: sigue conectada");
        }
        return;
    }
    if (g_sta_up) {
        g_sta_up = false;
        g_sta_try_ms = now;
        g_sta_wait_ms = 30000UL;
        Serial.println("sta: sin red de casa; reintento en 30 s");
        return;
    }
    if (now - g_sta_try_ms < g_sta_wait_ms) return;
    g_sta_try_ms = now;
    ++g_sta_fallos;
    const bool barrido = (g_sta_fallos % kStaBarridoCada) == 0;
    int ch = 0;
    if (!barrido) {
        uint8_t prim = 0;
        wifi_second_chan_t sec = WIFI_SECOND_CHAN_NONE;
        if (esp_wifi_get_channel(&prim, &sec) == ESP_OK && prim >= 1 && prim <= 13) ch = prim;
    }
    WiFi.setAutoReconnect(false);
    WiFi.begin(g_sta_ssid, g_sta_pass, ch);
    WiFi.setAutoReconnect(false);
    if (ch) Serial.printf("sta: reintento %u a %s en el canal %d\n", g_sta_fallos, g_sta_ssid, ch);
    else Serial.printf("sta: reintento %u a %s barriendo todos los canales\n", g_sta_fallos, g_sta_ssid);
    g_sta_wait_ms = g_sta_wait_ms * 2 > kStaWaitMaxMs ? kStaWaitMaxMs : g_sta_wait_ms * 2;
}

static void sta_fijar() {
    WiFi.setAutoReconnect(false);
    if (WiFi.status() == WL_CONNECTED) g_sta_cerrada = true;
    g_sta_fija = true;
    if (!g_sta_ssid) Serial.println("sta: sin red de casa configurada; solo SoftAP + ESP-NOW");
}

static bool sta_lista(const char *ssid, const char *pass) {
    if (!PT_HOME_WIFI_ENABLED) return false;
    if (!ssid || !pass || ssid[0] == '\0' || pass[0] == '\0') return false;
    if (strncmp(ssid, "[PENDIENTE", 10) == 0 || strncmp(pass, "[PENDIENTE", 10) == 0) return false;
    return true;
}

/* Barrido async: el WDT del nodo es de 8 s y scanNetworks bloqueante puede pasarse.
   Con el SoftAP ya servido no se barre: el barrido saca la radio del canal. */
static int sta_barrer() {
    if (g_sta_fija || g_ap_on || WiFi.softAPgetStationNum() > 0) return -1;
    esp_task_wdt_reset();
    const int arranque = WiFi.scanNetworks(true, true);
    if (arranque == WIFI_SCAN_FAILED) return -1;
    if (arranque >= 0) return arranque;
    const unsigned long t0 = millis();
    int n = WiFi.scanComplete();
    while (n == WIFI_SCAN_RUNNING && millis() - t0 < 7000UL) {
        delay(50);
        esp_task_wdt_reset();
        n = WiFi.scanComplete();
    }
    esp_task_wdt_reset();
    if (n == WIFI_SCAN_RUNNING) {
        WiFi.scanDelete();
        return -1;
    }
    return n;
}

static bool sta_vista(int n, const char *ssid) {
    if (n < 0) return true;
    for (int i = 0; i < n; ++i)
        if (WiFi.SSID(i) == ssid) return true;
    return false;
}

static int sta_canal(int n, const char *ssid) {
    if (n < 0 || !ssid) return 0;
    for (int i = 0; i < n; ++i) {
        if (WiFi.SSID(i) != ssid) continue;
        const int ch = WiFi.channel(i);
        if (ch >= 1 && ch <= 13) return ch;
    }
    return 0;
}

/* Primer WiFi.begin del arranque, sin esperar: sta_tick() avisa cuando asocia y reintenta
   si no. No se corta una STA asociada (begin con la STA arriba haría esp_wifi_disconnect). */
static bool sta_asociar(const char *ssid, const char *pass, int canal_visto, int *canal) {
    if (g_sta_cerrada || WiFi.status() == WL_CONNECTED) {
        if (WiFi.status() == WL_CONNECTED) {
            const int ch = WiFi.channel();
            if (ch >= 1 && ch <= 13) *canal = ch;
            g_sta_logged = true;
            g_sta_cerrada = true;
            WiFi.setAutoReconnect(false);
            return true;
        }
        return false;
    }
    if (g_sta_fija) return false;
    WiFi.setAutoReconnect(false);
    const int ch_begin = (canal_visto >= 1 && canal_visto <= 13) ? canal_visto : 0;
    WiFi.begin(ssid, pass, ch_begin);
    WiFi.setAutoReconnect(false);
    g_sta_try_ms = millis();
    Serial.printf("sta: WIFI_AP_STA uniendo a %s (sin bloquear; la IP sale al asociar)\n", ssid);
    (void)canal;
    return false;
}

inline void begin(CmdFn cmd, StateFn st) {
    g_cmd = cmd; g_state = st;
    g_amb_mx = xSemaphoreCreateMutex();
    g_http_mx = xSemaphoreCreateMutex();
    if (!g_amb_mx || !g_http_mx) {
        Serial.println("red: sin mutex");
        return;
    }
    WiFi.persistent(false);
    WiFi.setSleep(false); /* [VERIFICAR] AP+STA: el modem no debe dormir */
    /* El default del core es reintento automático. Si el evento STA_DISCONNECTED
       llega con ese default, el core suelta la STA (disconnect) y llama begin otra vez. */
    WiFi.setAutoReconnect(false);
    WiFi.mode(WIFI_AP_STA);
    WiFi.setAutoReconnect(false);
    WiFi.setHostname("pt-acuatico");
    if (!g_wifi_evento) {
        WiFi.onEvent(on_wifi_event);
        g_wifi_evento = true;
    }
    int apChannel = 1;
    const bool ap_ocupado = g_ap_on || WiFi.softAPgetStationNum() > 0;
    const bool ya_unida = WiFi.status() == WL_CONNECTED;
    const char *elegida = nullptr;
    const char *clave = nullptr;
    int canal_visto = 0;
    if (g_sta_fija || ap_ocupado || ya_unida) {
        if (ya_unida) {
            const int ch = WiFi.channel();
            if (ch >= 1 && ch <= 13) apChannel = ch;
        }
        Serial.println(ya_unida ? "sta: ya unida; no se barre ni se reinicia el SoftAP"
                                 : "sta: SoftAP en uso; no se barre");
    } else {
        const bool alt_ok = sta_lista(PT_WIFI_SSID_ALT, PT_WIFI_PASS_ALT);
        const bool casa_ok = sta_lista(PT_WIFI_SSID, PT_WIFI_PASS);
        if (!alt_ok && !casa_ok) {
            Serial.println(PT_HOME_WIFI_ENABLED ? "sta: SSID pendiente; el SoftAP igual se levanta"
                                                : "sta: red de casa desactivada (PT_HOME_WIFI_ENABLED 0); solo SoftAP");
        } else {
            /* El SoftAP se configura antes del único begin. Hacerlo después, con la
               STA ya asociada, cambia el canal de la radio y el core, en
               STA_DISCONNECTED, suelta el enlace y llama begin otra vez. */
            const int n = sta_barrer();
            const bool alt_vista = alt_ok && sta_vista(n, PT_WIFI_SSID_ALT);
            const bool casa_vista = casa_ok && sta_vista(n, PT_WIFI_SSID);
            if (alt_ok && (n < 0 || alt_vista)) {
                elegida = PT_WIFI_SSID_ALT;
                clave = PT_WIFI_PASS_ALT;
                canal_visto = sta_canal(n, PT_WIFI_SSID_ALT);
            } else if (casa_ok && (n < 0 || casa_vista)) {
                elegida = PT_WIFI_SSID;
                clave = PT_WIFI_PASS;
                canal_visto = sta_canal(n, PT_WIFI_SSID);
            } else {
                Serial.println("sta: ninguna red visible; se reintenta mas tarde");
            }
            if (elegida && clave) { g_sta_ssid = elegida; g_sta_pass = clave; }
            else if (casa_ok) { g_sta_ssid = PT_WIFI_SSID; g_sta_pass = PT_WIFI_PASS; }
            else if (alt_ok) { g_sta_ssid = PT_WIFI_SSID_ALT; g_sta_pass = PT_WIFI_PASS_ALT; }
            if (n >= 0 && alt_ok && !alt_vista) Serial.printf("sta: no aparece %s\n", PT_WIFI_SSID_ALT);
            if (n >= 0 && casa_ok && !casa_vista && elegida != PT_WIFI_SSID)
                Serial.printf("sta: no aparece %s\n", PT_WIFI_SSID);
            WiFi.scanDelete();
            if (canal_visto >= 1 && canal_visto <= 13) apChannel = canal_visto;
        }
    }
    if (g_ap_on || WiFi.softAPgetStationNum() > 0) {
        if (!g_ap_on) {
            g_ap_on = true;
            Serial.println("wifi: SoftAP ya servia; no se reinicia");
        }
    } else {
        WiFi.softAPConfig(kApIp, kApIp, kApMask);
        if (strlen(PT_AP_PASS) < 8 || strncmp(PT_AP_PASS, "[PENDIENTE", 10) == 0) {
            Serial.println("wifi: PT_AP_PASS vacio/pendiente o < 8 caracteres; red PT-ACUATICO NO levantada");
        } else {
            g_ap_on = WiFi.softAP(kApSsid, PT_AP_PASS, apChannel, 0, 4);
            Serial.printf(g_ap_on ? "wifi ap %s ip=%s canal=%d\n" : "wifi: fallo softAP %s (%s) canal=%d\n",
                          kApSsid, WiFi.softAPIP().toString().c_str(), apChannel);
        }
    }
    if (elegida && clave) sta_asociar(elegida, clave, canal_visto, &apChannel);
    g_sta_ch = apChannel;
    sta_fijar();
    prefer_sta_netif();
    now_start();
    static const char *hdrs[] = {"X-PT-Key"};
    g_srv.collectHeaders(hdrs, 1);
    g_srv.on("/", HTTP_GET, h_root);
    g_srv.on("/index.html", HTTP_GET, h_root);
    g_srv.on("/dashboard.html", HTTP_GET, h_root);
    g_srv.on("/api/state", HTTP_GET, h_state);
    g_srv.on("/api/cmd", HTTP_GET, h_cmd);
    g_srv.on("/api/cmd", HTTP_POST, h_cmd);
    g_srv.on("/api/modo", HTTP_GET, h_modo);
    g_srv.on("/api/amb/report", HTTP_GET, h_amb_report);
    g_srv.on("/api/amb/report", HTTP_POST, h_amb_report);
    g_srv.on("/api/amb/cmd", HTTP_GET, h_amb_cmd);
    g_srv.on("/api/amb/cmd", HTTP_POST, h_amb_cmd);
    g_srv.onNotFound([]() {
        if (g_srv.method() == HTTP_OPTIONS) { cors(); g_srv.send(204); return; }
        reply_json(404, "{\"ok\":false,\"reply\":\"no existe\"}");
    });
    g_srv.begin();
    /* Prioridad 1, núcleo 0 junto a la pila Wi-Fi. loop() sigue en núcleo 1 y no publica. */
    xTaskCreatePinnedToCore(web_task, "web", 8192, nullptr, 1, nullptr, 0);
    if (xTaskCreatePinnedToCore(ingest_task, "ingest", 20480, nullptr, 1, nullptr, 0) != pdPASS) {
        Serial.println("ingest: tarea no creada");
    }
}

inline bool amb_humidity(float *pct) {
    if (!pct || !g_amb_mx) return false;
    if (xSemaphoreTake(g_amb_mx, pdMS_TO_TICKS(50)) != pdTRUE) return false;
    const bool ok = g_amb.humidity(pct, millis());
    xSemaphoreGive(g_amb_mx);
    return ok;
}

inline bool amb_hum_set(float *pct) {
    if (!pct || !g_amb_mx) return false;
    if (xSemaphoreTake(g_amb_mx, pdMS_TO_TICKS(50)) != pdTRUE) return false;
    const bool ok = g_amb.hum_set(pct, millis());
    xSemaphoreGive(g_amb_mx);
    return ok;
}

inline void poll() {}

}  // namespace net
