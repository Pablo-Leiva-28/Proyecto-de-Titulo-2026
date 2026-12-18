#pragma once
/* Enlace del nodo EXTERIOR (opcional, paquete red de casa 27-11-2026).
   - Se une como estación a PT-ACUATICO con IP fija 192.168.4.3. Así queda SIEMPRE en el
     canal del SoftAP del acuático, que ahora sigue al canal del router de casa.
     Si el acuático cambia de canal, este nodo pierde la asociación y al reintentar
     (2 s .. 30 s) barre todos los canales y lo encuentra en el nuevo.
   - Cada 5 s manda por ESP-NOW broadcast la marca PTE1 + huella FNV-1a de PT_API_TOKEN
     + {"t_ext_c":xx.xx}. El ambiental la recibe (mismo formato de siempre). Sin lectura
     válida del DS18B20 no se manda nada (el ambiental deja t_ext_c en null a los 3 min).
   - Expone GET /api/state (sin /api/cmd: este nodo no tiene actuadores).
   - La red corre en una tarea de baja prioridad; el lazo del sensor sigue aunque no haya Wi-Fi. */
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <stdio.h>
#include <string.h>
#include "wifi_secrets.h"

namespace net {

typedef void (*StateFn)(char *buf, size_t n);
typedef bool (*TempFn)(float *c);

static const char *kHostSsid = "PT-ACUATICO";
static const IPAddress kIp(192, 168, 4, 3), kGw(192, 168, 4, 1), kMask(255, 255, 255, 0);
static const unsigned long kReportMs = 5000;

static WebServer g_srv(80);
static StateFn g_state = nullptr;
static TempFn g_temp = nullptr;
static volatile bool g_link = false;
static volatile unsigned long g_last_report_ok = 0;
static uint8_t g_bcast[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
static bool g_now_on = false;
static int g_now_ch = -1;
static bool g_now_fail_said = false;

static bool token_set() { return strlen(PT_API_TOKEN) > 0 && strncmp(PT_API_TOKEN, "[PENDIENTE", 10) != 0; }

static uint32_t token_fnv() {
    uint32_t h = 2166136261u;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(PT_API_TOKEN); *p; ++p) {
        h ^= *p;
        h *= 16777619u;
    }
    return h;
}

static void cors() {
    g_srv.sendHeader("Access-Control-Allow-Origin", "*");
    g_srv.sendHeader("Access-Control-Allow-Methods", "GET, OPTIONS");
    g_srv.sendHeader("Access-Control-Allow-Headers", "Content-Type, X-PT-Key");
    g_srv.sendHeader("Cache-Control", "no-store");
}
static void reply_json(int code, const String &body) { cors(); g_srv.send(code, "application/json", body); }

static void h_state() {
    char buf[240];
    g_state(buf, sizeof buf);
    String b(buf);
    if (b.endsWith("}")) {
        b.remove(b.length() - 1);
        b += ",\"uptime_s\":" + String(millis() / 1000UL) + ",\"wifi\":\"sta\",\"rssi\":" + String(WiFi.RSSI()) + "}";
    }
    reply_json(200, b);
}

/* Peer broadcast en el canal de la asociación (se rehace si el canal cambia). */
static bool now_ready(int ch) {
    if (ch < 1 || ch > 13) return false;
    if (!g_now_on) {
        if (esp_now_init() != ESP_OK) {
            if (!g_now_fail_said) { g_now_fail_said = true; Serial.println("espnow: no inicio"); }
            return false;
        }
        g_now_on = true;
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
        if (!g_now_fail_said) { g_now_fail_said = true; Serial.println("espnow: sin peer"); }
        return false;
    }
    g_now_ch = ch;
    Serial.printf("espnow: PTE1 en broadcast, canal %d\n", ch);
    return true;
}

static void report() {
    float c = 0;
    if (!g_temp || !g_temp(&c) || c < -55.0f || c > 125.0f) return;
    if (!now_ready(WiFi.channel())) return;
    char json[32];
    const int jlen = snprintf(json, sizeof json, "{\"t_ext_c\":%.2f}", static_cast<double>(c));
    if (jlen < 12 || jlen >= static_cast<int>(sizeof json)) return;
    uint8_t pkt[8 + sizeof json];
    memcpy(pkt, "PTE1", 4);
    const uint32_t tok = token_fnv();
    memcpy(pkt + 4, &tok, 4);
    memcpy(pkt + 8, json, static_cast<size_t>(jlen));
    if (esp_now_send(g_bcast, pkt, 8 + jlen) == ESP_OK) {
        g_last_report_ok = millis();
        g_now_fail_said = false;
    } else if (!g_now_fail_said) {
        g_now_fail_said = true;
        Serial.println("espnow: no envia PTE1");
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
            if (up) Serial.printf("wifi: unido a %s ip=%s canal=%d\n", kHostSsid, WiFi.localIP().toString().c_str(), WiFi.channel());
            else Serial.printf("wifi: sin enlace con %s\n", kHostSsid);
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

inline void begin(StateFn st, TempFn temp) {
    g_state = st;
    g_temp = temp;
    g_srv.on("/api/state", HTTP_GET, h_state);
    g_srv.onNotFound([]() {
        if (g_srv.method() == HTTP_OPTIONS) { cors(); g_srv.send(204); return; }
        reply_json(404, "{\"ok\":false,\"reply\":\"no existe\"}");
    });
    if (strlen(PT_AP_PASS) < 8 || strncmp(PT_AP_PASS, "[PENDIENTE", 10) == 0) {
        Serial.println("wifi: PT_AP_PASS pendiente o < 8 caracteres; el nodo funciona sin red");
        return;
    }
    if (!token_set()) Serial.println("espnow: PT_API_TOKEN pendiente; no se manda PTE1");
    WiFi.persistent(false);
    WiFi.setSleep(false);
    WiFi.mode(WIFI_STA);
    WiFi.setHostname("pt-exterior");
    WiFi.config(kIp, kGw, kMask);
    xTaskCreatePinnedToCore(net_task, "net", 8192, nullptr, 1, nullptr, 0);
}

inline bool linked() { return g_link; }
inline unsigned long last_report_ok() { return g_last_report_ok; }

}  // namespace net
