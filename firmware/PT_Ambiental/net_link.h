#pragma once
/* Enlace del nodo AMBIENTAL = CLIENTE del anfitrión acuático (solo capa ESP32).
   - Se une como estación a PT-ACUATICO (clave PT_AP_PASS) con IP fija 192.168.4.2
     (puerta de enlace 192.168.4.1): así queda en el canal del SoftAP, el de la red de casa.
   - Cada 1 s envía su STATUS por ESP-NOW en broadcast (marca PTA1 + huella del token).
     No hace falta copiar la MAC: el acuático acepta ese anuncio en el canal compartido.
     PTA1 lleva el STATUS de siempre (≤ 240 B, límite ESP-NOW v1). t_ext_prev_c y
     t_ext_hat_c van en un anuncio corto PTF1 (mismo token) para no romper ese tope.
     Los campos "cool" y "track_ext" no entran en PTA1: en el peor caso el JSON ya
     ocupa 240 B. "cool" va solo en HTTP /api/state y STATUS. "track_ext" va en
     HTTP y en el anuncio corto PTF1 (el acuático lo mezcla en amb de /api/state).
     HTTP /api/state y STATUS sí llevan los extras (pronóstico + cool + track_ext) en un solo JSON.
   - Expone su propio servidor en el puerto 80 (/api/state, /api/cmd con token) para que el
     acuático le reenvíe órdenes.
   - Todo corre en una tarea FreeRTOS de baja prioridad: sin Wi-Fi, o con el acuático apagado,
     el lazo de control de loop() sigue igual. Reconexión con espera creciente (2 s .. 30 s).
   - Toda orden pasa por Controller::on_line. AUTO 0 deja ventiladores y PTC solo
     en los comandos FAN y HEAT. El CO2 por encima de 1000 ppm mueve los dos
     ventiladores solo en automático. En AUTO, el enfriamiento también pide ambos
     ventiladores (nunca junto con el calefactor).
     El pronóstico solo pide calefactor y entrada juntos. */
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <stdio.h>
#include <string.h>
#include "wifi_secrets.h"   // git-ignorado; copiar desde wifi_secrets.example.h

namespace net {

typedef void (*CmdFn)(const char *line, char *reply, size_t n);
typedef void (*StateFn)(char *buf, size_t n);

static const char *kHostSsid = "PT-ACUATICO";
static const IPAddress kIp(192, 168, 4, 2), kGw(192, 168, 4, 1), kMask(255, 255, 255, 0);
static const unsigned long kReportMs = 1000;
static const size_t kNowJsonMax = 240;

static WebServer g_srv(80);
static CmdFn g_cmd = nullptr;
static StateFn g_state = nullptr;
static volatile bool g_link = false;
static volatile unsigned long g_last_report_ok = 0;

static bool token_set() { return strlen(PT_API_TOKEN) > 0 && strncmp(PT_API_TOKEN, "[PENDIENTE", 10) != 0; }

static bool allowed(const char *c) {
    static const char *ok[] = {"AUTO ", "CLEAR", "SET ", "STATUS", "FAN ", "HEAT ", "TRACK "};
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

static void h_state() {
    char buf[480];
    g_state(buf, sizeof buf);
    String b(buf);
    if (b.endsWith("}")) {
        b.remove(b.length() - 1);
        b += ",\"uptime_s\":" + String(millis() / 1000UL) + ",\"wifi\":\"sta\",\"rssi\":" + String(WiFi.RSSI()) + "}";
    }
    reply_json(200, b);
}

static void h_cmd() {
    String key = g_srv.hasArg("k") ? g_srv.arg("k") : g_srv.header("X-PT-Key");
    if (!token_set() || key != PT_API_TOKEN) { reply_json(401, "{\"ok\":false,\"reply\":\"token invalido\"}"); return; }
    String c = g_srv.arg("c");
    c.trim();
    if (c.length() == 0 || c.length() > 70 || c.indexOf('\n') >= 0 || !allowed(c.c_str())) {
        reply_json(400, "{\"ok\":false,\"reply\":\"orden no permitida\"}"); return;
    }
    char r[400] = {0};
    g_cmd(c.c_str(), r, sizeof r);
    Serial.printf("net cmd: %s -> %s\n", c.c_str(), r);
    const bool ok = strncmp(r, "rechazo", 7) != 0;
    if (c == "STATUS") { reply_json(200, String(r)); return; }
    reply_json(ok ? 200 : 409, String("{\"ok\":") + (ok ? "true" : "false") + ",\"reply\":\"" + esc(r) + "\"}");
}

static const int kExtHist = 80;
static const unsigned long kExtFreshMs = 180000UL;
static const unsigned long kExtHourMinMs = 50UL * 60000UL;
static const unsigned long kExtHourMaxMs = 70UL * 60000UL;
static float g_ext_c[kExtHist];
static unsigned long g_ext_ms[kExtHist];
static int g_ext_i = 0;
static int g_ext_n = 0;
static portMUX_TYPE g_ext_mux = portMUX_INITIALIZER_UNLOCKED;
/* Par ya válido (T ahora y T de hace ~1 h). Sobrevive al reinicio vía NVS.
   No cuenta como dato fresco: si la última trama tiene más de 3 min, no hay par. */
static bool g_ext_hold_ok = false;
static float g_ext_hold_now = 0.f;
static float g_ext_hold_prev = 0.f;
static bool g_ext_hold_dirty = false;
static unsigned long g_ext_hold_write_ms = 0;
static bool g_ext_cb = false;

static uint8_t g_bcast[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
static bool g_now_on = false;
static int g_now_ch = -1;
static bool g_now_said = false;
static bool g_now_fail_said = false;

static uint32_t token_fnv();

static void ext_push(float c) {
    portENTER_CRITICAL(&g_ext_mux);
    g_ext_c[g_ext_i] = c;
    g_ext_ms[g_ext_i] = millis();
    g_ext_i = (g_ext_i + 1) % kExtHist;
    if (g_ext_n < kExtHist) ++g_ext_n;
    portEXIT_CRITICAL(&g_ext_mux);
}

static void ext_take(const uint8_t *data, int len) {
    if (!data || len < 12 || len > 48) return;
    if (memcmp(data, "PTE1", 4) != 0 || !token_set()) return;
    uint32_t got = 0;
    memcpy(&got, data + 4, 4);
    if (got != token_fnv()) return;
    char json[40];
    const int jlen = len - 8;
    if (jlen < 12 || jlen >= static_cast<int>(sizeof json)) return;
    memcpy(json, data + 8, static_cast<size_t>(jlen));
    json[jlen] = '\0';
    float c = 0;
    if (sscanf(json, "{\"t_ext_c\":%f}", &c) != 1 || c < -55.0f || c > 125.0f) return;
    ext_push(c);
}

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
static void on_ext(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
    (void)info;
    ext_take(data, len);
}
#else
static void on_ext(const uint8_t *mac, const uint8_t *data, int len) {
    (void)mac;
    ext_take(data, len);
}
#endif

static uint32_t token_fnv() {
    uint32_t h = 2166136261u;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(PT_API_TOKEN); *p; ++p) {
        h ^= *p;
        h *= 16777619u;
    }
    return h;
}

/* El canal sale de la asociación a PT-ACUATICO. Broadcast: el acuático no necesita la MAC. */
static bool now_ready(int ch) {
    if (ch < 1 || ch > 13) return false;
    if (!g_now_on) {
        if (esp_now_init() != ESP_OK) {
            if (!g_now_fail_said) {
                g_now_fail_said = true;
                Serial.println("espnow: no inicio");
            }
            return false;
        }
        g_now_on = true;
        if (!g_ext_cb) g_ext_cb = esp_now_register_recv_cb(on_ext) == ESP_OK;
        if (!g_ext_cb && !g_now_fail_said) {
            g_now_fail_said = true;
            Serial.println("espnow: sin escucha del exterior");
        }
    }
    if (ch == g_now_ch) return true;
    esp_now_del_peer(g_bcast);
    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, g_bcast, 6);
    peer.channel = static_cast<uint8_t>(ch);
    peer.ifidx = WIFI_IF_STA;
    peer.encrypt = false;
    if (esp_now_add_peer(&peer) != ESP_OK) {
        g_now_ch = -1;
        if (!g_now_fail_said) {
            g_now_fail_said = true;
            Serial.println("espnow: sin peer");
        }
        return false;
    }
    g_now_ch = ch;
    if (!g_now_said) {
        g_now_said = true;
        Serial.printf("espnow: lecturas en broadcast, canal %d\n", ch);
    }
    return true;
}

/* PTA1: STATUS clásico (sin t_ext_prev_c / t_ext_hat_c / cool / track_ext), ≤ kNowJsonMax.
   PTF1: pronóstico + track_ext, anuncio corto. HTTP usa g_state (JSON completo, con cool y track_ext). */
static bool now_send_marked(const char *mark4, const char *json, size_t jlen) {
    if (jlen < 2 || jlen > kNowJsonMax || json[jlen - 1] != '}') return false;
    uint8_t pkt[8 + kNowJsonMax];
    memcpy(pkt, mark4, 4);
    const uint32_t tok = token_fnv();
    memcpy(pkt + 4, &tok, 4);
    memcpy(pkt + 8, json, jlen);
    return esp_now_send(g_bcast, pkt, static_cast<int>(8 + jlen)) == ESP_OK;
}

/* Quita "clave":número o "clave":null, con la coma anterior si existe. */
static void json_strip_key(char *s, const char *key) {
    char *p = strstr(s, key);
    if (!p) return;
    char *val = p + strlen(key);
    while (*val == ' ') ++val;
    if (*val == '-' || (*val >= '0' && *val <= '9')) {
        if (*val == '-') ++val;
        while (*val >= '0' && *val <= '9') ++val;
        if (*val == '.') { ++val; while (*val >= '0' && *val <= '9') ++val; }
    } else if (strncmp(val, "null", 4) == 0) val += 4;
    else return;
    char *from = p;
    if (from > s && *(from - 1) == ',') --from;
    else if (*val == ',') ++val;
    memmove(from, val, strlen(val) + 1);
}

static bool json_take_val(const char *src, const char *key, char *dst, size_t n) {
    if (!dst || !n) return false;
    const char *p = strstr(src, key);
    if (!p) { snprintf(dst, n, "null"); return false; }
    p += strlen(key);
    while (*p == ' ') ++p;
    if (strncmp(p, "null", 4) == 0) { snprintf(dst, n, "null"); return true; }
    size_t i = 0;
    if (*p == '-' || (*p >= '0' && *p <= '9')) {
        if (*p == '-' && i + 1 < n) dst[i++] = *p++;
        while ((*p >= '0' && *p <= '9') || *p == '.') {
            if (i + 1 < n) dst[i++] = *p++;
            else break;
        }
        dst[i] = 0;
        return i > 0;
    }
    snprintf(dst, n, "null");
    return false;
}

static void report() {
    if (!now_ready(WiFi.channel()) || !g_state) return;
    char full[480];
    g_state(full, sizeof full);
    const size_t flen = strnlen(full, sizeof full);
    if (flen < 20 || flen >= sizeof full || full[flen - 1] != '}') {
        if (!g_now_fail_said) {
            g_now_fail_said = true;
            Serial.println("espnow: status no cabe");
        }
        return;
    }
    char wire[480];
    memcpy(wire, full, flen + 1);
    json_strip_key(wire, "\"t_ext_prev_c\":");
    json_strip_key(wire, "\"t_ext_hat_c\":");
    json_strip_key(wire, "\"t_hat_set_c\":");  // va en PTF1, no en PTA1
    json_strip_key(wire, "\"cool\":");        // no cabe en el peor caso de 240 B
    json_strip_key(wire, "\"track_ext\":");  // va en PTF1, no en PTA1
    const size_t jlen = strlen(wire);
    if (jlen < 20 || jlen > kNowJsonMax || wire[jlen - 1] != '}') {
        if (!g_now_fail_said) {
            g_now_fail_said = true;
            Serial.println("espnow: status no cabe");
        }
        return;
    }
    char extra[96];
    extra[0] = 0;
    if (strstr(full, "\"t_ext_prev_c\":") && strstr(full, "\"t_ext_hat_c\":")) {
        char prevv[16], hatv[16], setv[16], trackv[8];
        json_take_val(full, "\"t_ext_prev_c\":", prevv, sizeof prevv);
        json_take_val(full, "\"t_ext_hat_c\":", hatv, sizeof hatv);
        json_take_val(full, "\"t_hat_set_c\":", setv, sizeof setv);
        json_take_val(full, "\"track_ext\":", trackv, sizeof trackv);
        snprintf(extra, sizeof extra,
                 "{\"t_ext_prev_c\":%s,\"t_ext_hat_c\":%s,\"t_hat_set_c\":%s,\"track_ext\":%s}",
                 prevv, hatv, setv, trackv[0] ? trackv : "0");
    }
    const bool ok_a = now_send_marked("PTA1", wire, jlen);
    bool ok_f = true;
    const size_t elen = strnlen(extra, sizeof extra);
    if (elen >= 20 && extra[elen - 1] == '}') ok_f = now_send_marked("PTF1", extra, elen);
    if (ok_a && ok_f) {
        g_last_report_ok = millis();
        g_now_fail_said = false;
    } else if (!g_now_fail_said) {
        g_now_fail_said = true;
        Serial.printf("espnow: no envia (pta1=%d ptf1=%d)\n", ok_a ? 1 : 0, ok_f ? 1 : 0);
    }
}

static void net_task(void *) {
    unsigned long backoff = 2000, t_try = 0, t_rep = 0;
    bool srv_on = false;
    WiFi.begin(kHostSsid, PT_AP_PASS);
    t_try = millis();
    for (;;) {
        const bool up = WiFi.status() == WL_CONNECTED;
        if (up != g_link) {
            g_link = up;
            Serial.printf(up ? "wifi: unido a %s ip=%s\n" : "wifi: sin enlace con %s%s\n", kHostSsid, up ? WiFi.localIP().toString().c_str() : "");
            if (up) backoff = 2000;
        }
        if (up) {
            if (!srv_on) { g_srv.begin(); srv_on = true; }
            g_srv.handleClient();
            if (millis() - t_rep >= kReportMs) { t_rep = millis(); if (token_set()) report(); }
        } else if (millis() - t_try >= backoff) {
            WiFi.disconnect();
            WiFi.begin(kHostSsid, PT_AP_PASS);
            t_try = millis();
            backoff = backoff * 2 > 30000 ? 30000 : backoff * 2;
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

inline void begin(CmdFn cmd, StateFn st) {
    g_cmd = cmd; g_state = st;
    static const char *hdrs[] = {"X-PT-Key"};
    g_srv.collectHeaders(hdrs, 1);
    g_srv.on("/api/state", HTTP_GET, h_state);
    g_srv.on("/api/cmd", HTTP_GET, h_cmd);
    g_srv.on("/api/cmd", HTTP_POST, h_cmd);
    g_srv.onNotFound([]() {
        if (g_srv.method() == HTTP_OPTIONS) { cors(); g_srv.send(204); return; }
        reply_json(404, "{\"ok\":false,\"reply\":\"no existe\"}");
    });
    if (strlen(PT_AP_PASS) < 8 || strncmp(PT_AP_PASS, "[PENDIENTE", 10) == 0) {
        Serial.println("wifi: PT_AP_PASS pendiente o < 8 caracteres; el nodo funciona sin red");
        return;
    }
    WiFi.persistent(false);
    WiFi.setSleep(false);
    WiFi.mode(WIFI_STA);
    WiFi.setHostname("pt-ambiental");
    WiFi.config(kIp, kGw, kMask);
    xTaskCreatePinnedToCore(net_task, "net", 8192, nullptr, 1, nullptr, 0);
}

inline bool linked() { return g_link; }
inline unsigned long last_report_ok() { return g_last_report_ok; }

inline void ext_hold_seed(float now_c, float prev_c) {
    if (now_c < -55.f || now_c > 125.f || prev_c < -55.f || prev_c > 125.f) return;
    g_ext_hold_now = now_c;
    g_ext_hold_prev = prev_c;
    g_ext_hold_ok = true;
    g_ext_hold_dirty = false;
}

inline bool ext_hold_pending(float *now_c, float *prev_c) {
    if (!now_c || !prev_c || !g_ext_hold_dirty || !g_ext_hold_ok) return false;
    const unsigned long t = millis();
    if (g_ext_hold_write_ms != 0 && t - g_ext_hold_write_ms < 60000UL) return false;
    *now_c = g_ext_hold_now;
    *prev_c = g_ext_hold_prev;
    return true;
}

inline void ext_hold_mark_saved() {
    g_ext_hold_dirty = false;
    g_ext_hold_write_ms = millis();
}

/* Última t_ext_c con menos de 3 min. No exige el par de hace una hora
   (ese par sigue siendo solo para el pronóstico). */
inline bool ext_latest(float *now_c, unsigned long *age_ms) {
    if (!now_c) return false;
    const unsigned long now = millis();
    portENTER_CRITICAL(&g_ext_mux);
    const int n_ext = g_ext_n;
    float latest = 0;
    unsigned long latest_ms = 0;
    if (n_ext > 0) {
        const int idx = (g_ext_i - 1 + kExtHist * 2) % kExtHist;
        latest = g_ext_c[idx];
        latest_ms = g_ext_ms[idx];
    }
    portEXIT_CRITICAL(&g_ext_mux);
    if (n_ext <= 0) return false;
    const unsigned long age = now - latest_ms;
    if (age > kExtFreshMs) return false;
    *now_c = latest;
    if (age_ms) *age_ms = age;
    return true;
}

/* Lectura fresca de t_ext_c (< 3 min) y otra de hace una hora.
   Si el anillo aún no tiene la hora, usa el par guardado. Sin trama fresca, false. */
inline bool ext_pair(float *now_c, float *prev_c) {
    if (!now_c || !prev_c) return false;
    const unsigned long now = millis();
    portENTER_CRITICAL(&g_ext_mux);
    bool found = false;
    float latest = 0;
    float prev = 0;
    unsigned long latest_ms = 0;
    unsigned long best = 0xFFFFFFFFUL;
    const int n_ext = g_ext_n;
    for (int n = 0; n < g_ext_n; ++n) {
        const int idx = (g_ext_i - 1 - n + kExtHist * 2) % kExtHist;
        const unsigned long age = now - g_ext_ms[idx];
        if (n == 0) { latest = g_ext_c[idx]; latest_ms = g_ext_ms[idx]; }
        if (age < kExtHourMinMs || age > kExtHourMaxMs) continue;
        const unsigned long dist = age > 3600000UL ? age - 3600000UL : 3600000UL - age;
        if (dist < best) { best = dist; prev = g_ext_c[idx]; found = true; }
    }
    portEXIT_CRITICAL(&g_ext_mux);
    if (n_ext <= 0 || now - latest_ms > kExtFreshMs) return false;
    if (!found) {
        if (!g_ext_hold_ok) return false;
        prev = g_ext_hold_prev;
    }
    const float dn = g_ext_hold_now - latest;
    const float dp = g_ext_hold_prev - prev;
    if (!g_ext_hold_ok || dn > 0.05f || dn < -0.05f || dp > 0.05f || dp < -0.05f) {
        g_ext_hold_now = latest;
        g_ext_hold_prev = prev;
        g_ext_hold_ok = true;
        g_ext_hold_dirty = true;
    }
    *now_c = latest;
    *prev_c = prev;
    return true;
}

}  // namespace net
