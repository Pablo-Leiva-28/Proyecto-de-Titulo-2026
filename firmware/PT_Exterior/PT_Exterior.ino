/* PT_Exterior — tercera placa. PCB acuática solo con el DS18B20 (GPIO 4),
   el regulador y el ESP32. Lee la temperatura exterior y la envía al nodo
   terrestre. Sin bombas, sin SoftAP, sin Vercel y sin calefactor.
   El +1 h no entra en PTE1: va en PTH1 y no mueve el GPIO.
   El cruce de t_ext_c con la temperatura de la cápsula queda en el terrestre.

   El PT_Ambiental de banco recibe PTE1 y cruza t_ext_c con la cápsula.
   Este sketch no controla actuadores.

   Paquete ESP-NOW, broadcast FF:FF:FF:FF:FF:FF, encrypt=false. Misma huella
   y mismo canal que el PTA1 entre los dos nodos de banco:
     [0..3]  "PTE1"
     [4..7]  uint32 little-endian, FNV-1a 32 de PT_API_TOKEN
     [8..]   {"t_ext_c":23.56}    solo ese campo, en °C
   Si hay una lectura propia de hace 1 h ± 90 s, otro paquete, misma huella:
     [0..3]  "PTH1"
     [4..7]  el mismo token
     [8..]   {"t_ext_hat_c":24.10}
   Sin esa lectura no se envía PTH1 ni se rellena el hueco.
   Canal = el de la STA unida a PT-ACUATICO (el del anuncio PTA1).
   La magia es PTE1, no PTA1: el acuático descarta lo que no empieza por PTA1.
   PTH1 no es PTA1 ni PTE1.
   IP fija 192.168.4.6. El terrestre sigue en 192.168.4.2. Periodo 60 s.
   Serie 115200: t_ext_c=23.56 tx=ok ch=6 t_ext_hat_c=24.10
   Copiar aquí el wifi_secrets.h del banco. Este sketch no imprime la clave. */
#include <Arduino.h>
#include <DallasTemperature.h>
#include <OneWire.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <stdio.h>
#include <string.h>
#include "forecast_weights.h"
#include "wifi_secrets.h"

static const int kPinDs18 = 4;
static const unsigned long kBaud = 115200;
static const unsigned long kPeriodMs = 60000;
static const unsigned long kConvertMs = 800;
static const char *kSsid = "PT-ACUATICO";
static const IPAddress kIp(192, 168, 4, 6);
static const IPAddress kGw(192, 168, 4, 1);
static const IPAddress kMask(255, 255, 255, 0);

static OneWire g_ow(kPinDs18);
static DallasTemperature g_dallas(&g_ow);
static uint8_t g_bcast[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
static bool g_now = false;
static int g_ch = -1;
static unsigned long g_try = 0;
static unsigned long g_wait = 0;
static unsigned long g_mark = 0;
static unsigned long g_conv = 0;
static bool g_busy = false;
static bool g_sent = false;
static const int kHist = 80;
static const unsigned long kLagMs = 3600000UL;
static const unsigned long kLagTolMs = 90000UL;
static float g_hist_c[kHist];
static unsigned long g_hist_ms[kHist];
static int g_hist_n = 0;
static int g_hist_i = 0;

static bool pass_ok() {
    return strlen(PT_AP_PASS) >= 8 && strncmp(PT_AP_PASS, "[PENDIENTE", 10) != 0;
}

static bool token_ok() {
    return strlen(PT_API_TOKEN) > 0 && strncmp(PT_API_TOKEN, "[PENDIENTE", 10) != 0;
}

static uint32_t token_fnv() {
    uint32_t h = 2166136261u;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(PT_API_TOKEN); *p; ++p) {
        h ^= *p;
        h *= 16777619u;
    }
    return h;
}

static bool ds_decode(const uint8_t *p, float *c) {
    uint8_t crc = 0;
    for (int i = 0; i < 8; ++i) {
        uint8_t b = p[i];
        for (int bit = 0; bit < 8; ++bit) {
            uint8_t mix = (crc ^ b) & 1;
            crc >>= 1;
            if (mix) crc ^= 0x8C;
            b >>= 1;
        }
    }
    if (crc != p[8]) return false;
    *c = static_cast<int16_t>((p[1] << 8) | p[0]) / 16.0f;
    return true;
}

static bool now_ready(int ch) {
    if (ch < 1 || ch > 13) return false;
    if (!g_now) {
        if (esp_now_init() != ESP_OK) return false;
        g_now = true;
    }
    if (ch == g_ch) return true;
    esp_now_del_peer(g_bcast);
    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, g_bcast, 6);
    peer.channel = static_cast<uint8_t>(ch);
    peer.ifidx = WIFI_IF_STA;
    peer.encrypt = false;
    if (esp_now_add_peer(&peer) != ESP_OK) {
        g_ch = -1;
        return false;
    }
    g_ch = ch;
    return true;
}

static const char *send_ext(float c) {
    if (!token_ok()) return "sin_token";
    if (WiFi.status() != WL_CONNECTED || !now_ready(WiFi.channel())) return "sin_canal";
    char json[32];
    const int n = snprintf(json, sizeof json, "{\"t_ext_c\":%.2f}", static_cast<double>(c));
    if (n < 12 || n >= static_cast<int>(sizeof json)) return "fallo";
    uint8_t pkt[8 + sizeof json];
    memcpy(pkt, "PTE1", 4);
    const uint32_t mark = token_fnv();
    memcpy(pkt + 4, &mark, 4);
    memcpy(pkt + 8, json, static_cast<size_t>(n));
    return esp_now_send(g_bcast, pkt, 8 + n) == ESP_OK ? "ok" : "fallo";
}

static void hist_push(unsigned long ms, float c) {
    g_hist_c[g_hist_i] = c;
    g_hist_ms[g_hist_i] = ms;
    g_hist_i = (g_hist_i + 1) % kHist;
    if (g_hist_n < kHist) ++g_hist_n;
}

/* Lectura propia más cercana a hace 1 h, a ±90 s. No interpola. */
static bool hist_lag(unsigned long now, float *c) {
    bool found = false;
    unsigned long best = kLagTolMs + 1;
    float best_c = 0;
    for (int n = 0; n < g_hist_n; ++n) {
        const int i = (g_hist_i - 1 - n + kHist * 2) % kHist;
        const unsigned long age = now - g_hist_ms[i];
        const unsigned long dist = age > kLagMs ? age - kLagMs : kLagMs - age;
        if (dist > kLagTolMs || dist >= best) continue;
        best = dist;
        best_c = g_hist_c[i];
        found = true;
    }
    if (!found) return false;
    *c = best_c;
    return true;
}

static const char *send_hat(float c) {
    if (!token_ok()) return "sin_token";
    if (WiFi.status() != WL_CONNECTED || !now_ready(WiFi.channel())) return "sin_canal";
    char json[40];
    const int n = snprintf(json, sizeof json, "{\"t_ext_hat_c\":%.2f}", static_cast<double>(c));
    if (n < 18 || n >= static_cast<int>(sizeof json)) return "fallo";
    uint8_t pkt[8 + 40];
    memcpy(pkt, "PTH1", 4);
    const uint32_t mark = token_fnv();
    memcpy(pkt + 4, &mark, 4);
    memcpy(pkt + 8, json, static_cast<size_t>(n));
    return esp_now_send(g_bcast, pkt, 8 + n) == ESP_OK ? "ok" : "fallo";
}

static void link_poll() {
    if (!pass_ok()) return;
    if (WiFi.status() == WL_CONNECTED) {
        g_wait = 2000;
        return;
    }
    if (millis() - g_try < g_wait) return;
    WiFi.disconnect();
    WiFi.begin(kSsid, PT_AP_PASS);
    g_try = millis();
    g_wait = g_wait * 2 > 30000 ? 30000 : (g_wait < 2000 ? 2000 : g_wait * 2);
}

static void publish(float c, bool ok) {
    g_sent = true;
    g_mark = millis();
    if (!ok) {
        Serial.println("t_ext_c=-- tx=sin_sensor");
        return;
    }
    const unsigned long stamp = g_mark;
    float prev = 0;
    const bool has = hist_lag(stamp, &prev);
    hist_push(stamp, c);
    const char *tx = send_ext(c);
    const bool link = WiFi.status() == WL_CONNECTED;
    if (!has) {
        if (link) Serial.printf("t_ext_c=%.2f tx=%s ch=%d t_ext_hat_c=--\n", c, tx, WiFi.channel());
        else Serial.printf("t_ext_c=%.2f tx=%s t_ext_hat_c=--\n", c, tx);
        return;
    }
    const float hat = extforecast::forecast_c(c, prev);
    const char *hx = send_hat(hat);
    if (link) {
        Serial.printf("t_ext_c=%.2f tx=%s ch=%d t_ext_hat_c=%.2f hat_tx=%s\n", c, tx, WiFi.channel(), hat, hx);
    } else {
        Serial.printf("t_ext_c=%.2f tx=%s t_ext_hat_c=%.2f hat_tx=%s\n", c, tx, hat, hx);
    }
}

void setup() {
    Serial.begin(kBaud);
    g_dallas.begin();
    g_dallas.setResolution(12);
    g_dallas.setWaitForConversion(false);
    WiFi.persistent(false);
    WiFi.setSleep(false);
    WiFi.mode(WIFI_STA);
    WiFi.setHostname("pt-exterior");
    WiFi.config(kIp, kGw, kMask);
    Serial.println("nodo=exterior DS=GPIO4 t_ext_c cada 60s");
    Serial.println("pronostico: PTH1 t_ext_hat_c a +1 h si hay lectura de hace 1 h");
    if (!pass_ok()) Serial.println("wifi: PT_AP_PASS pendiente; sin canal");
}

void loop() {
    link_poll();
    const unsigned long now = millis();
    if (g_busy) {
        if (now - g_conv < kConvertMs) return;
        g_busy = false;
        float c = 0;
        bool ok = false;
        if (g_ow.reset() != 0) {
            uint8_t pad[9];
            g_ow.skip();
            g_ow.write(0xBE);
            for (int i = 0; i < 9; ++i) pad[i] = g_ow.read();
            ok = ds_decode(pad, &c);
        }
        publish(c, ok);
        return;
    }
    if (g_sent && now - g_mark < kPeriodMs) return;
    if (g_ow.reset() == 0) {
        publish(0, false);
        return;
    }
    g_dallas.requestTemperatures();
    g_conv = now;
    g_busy = true;
}
