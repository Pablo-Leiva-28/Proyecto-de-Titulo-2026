/* Nodo NODO_EXT: segunda placa PT_ACUATICO FINAL_1, solo DS18B20
   midiendo la temperatura FUERA de la cápsula acrílica.
   Sin bomba, válvula, turbidez ni ultrasonido. No controla el circuito. */
#include <Arduino.h>
#include <esp_arduino_version.h>
#include <esp_task_wdt.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <OneWire.h>
#include <DallasTemperature.h>

#include "pins.h"
#include "ds18.h"
#include "net_link.h"

namespace {

OneWire g_ow(kPinDs18);
DallasTemperature g_dallas(&g_ow);

enum class DsPhase { Start, Wait };
DsPhase g_ds = DsPhase::Start;
unsigned long g_ds_ms = 0;
unsigned long g_sample_ms = 0;

bool g_temp_valid = false;
const char *g_temp_state = "OFFLINE";
float g_temp_c = 0.0f;

void actuators_off() {
    /* LOW antes de OUTPUT: evita un glitch de arranque en las compuertas
       si los MOSFET llegaran a estar soldados. */
    const int pins[] = {kPinPump1, kPinPump2, kPinPump3, kPinValve};
    for (int p : pins) { digitalWrite(p, LOW); pinMode(p, OUTPUT); digitalWrite(p, LOW); }
}

void ds_error() { g_temp_valid = false; g_temp_state = "ERROR"; }

void ds_begin() {
    g_dallas.begin();
    g_dallas.setResolution(12);
    g_dallas.setWaitForConversion(false);
}

void poll_temp() {
    if (g_ds == DsPhase::Wait) {
        if (millis() - g_ds_ms < kDsWaitMs) return;
        uint8_t pad[9];
        float c;
        if (g_ow.reset() == 0) {
            ds_error();
        } else {
            g_ow.skip();
            g_ow.write(0xBE);  // READ SCRATCHPAD
            for (int i = 0; i < 9; ++i) pad[i] = g_ow.read();
            if (ds18_decode(pad, &c) && ds18_reading_plausible(c)) {
                g_temp_valid = true;
                g_temp_state = "OK";
                g_temp_c = c;
            } else {
                ds_error();
            }
        }
        g_ds = DsPhase::Start;
        return;
    }
    /* Primera conversión al arrancar; después, una cada kSampleMs. */
    if (g_sample_ms != 0 && millis() - g_sample_ms < kSampleMs) return;
    if (g_ow.reset() == 0) { ds_error(); g_sample_ms = millis(); return; }
    g_dallas.requestTemperatures();
    g_ds = DsPhase::Wait;
    g_ds_ms = millis();
    g_sample_ms = millis();
}

void status_json(char *buf, size_t n) {
    if (!buf || !n) return;
    snprintf(buf, n,
             "{\"node\":\"exterior\",\"id\":\"NODO_EXT\",\"temp_c\":%.2f,\"temp\":\"%s\"}",
             g_temp_valid ? static_cast<double>(g_temp_c) : -999.0, g_temp_state);
}

void wdt_begin() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    esp_task_wdt_config_t cfg = {};
    cfg.timeout_ms = kWdtSeconds * 1000;
    cfg.trigger_panic = true;
    esp_task_wdt_reconfigure(&cfg);
#else
    esp_task_wdt_init(kWdtSeconds, true);
#endif
    esp_task_wdt_add(nullptr);
}

}  // namespace

void setup() {
    actuators_off();
    Serial.begin(kLogBaud);
    ds_begin();
    Serial.println("nodo=exterior id=NODO_EXT pinout=PT_ACUATICO_FINAL_1 DS=4");
    Serial.println("actuadores forzados OFF (GPIO 25/26/27/14 en LOW). Sin bomba, valvula, turbidez ni A02.");
    Serial.println("cmd serie: STATUS");
    wdt_begin();
    net::begin(status_json, [](float *c) { if (!g_temp_valid) return false; *c = g_temp_c; return true; });
    Serial.println("red: cliente de PT-ACUATICO con IP fija 192.168.4.3 (sigue su canal) · PTE1 por ESP-NOW al ambiental cada 5 s");
}

void loop() {
    while (Serial.available() > 0) {
        static char line[40];
        static int n = 0;
        const char ch = static_cast<char>(Serial.read());
        if (ch == '\r') continue;
        if (ch == '\n') {
            line[n] = '\0';
            n = 0;
            if (strcmp(line, "STATUS") == 0) {
                char buf[240];
                status_json(buf, sizeof buf);
                Serial.println(buf);
            }
            continue;
        }
        if (n < static_cast<int>(sizeof(line)) - 1) line[n++] = ch;
    }
    esp_task_wdt_reset();
    poll_temp();
    static unsigned long log_ms = 0;
    if (millis() - log_ms >= kSampleMs) {
        log_ms = millis();
        Serial.printf("ms=%lu temp=%s tc=%.2f wifi=%s report_ok_ms=%lu\n",
                      millis(), g_temp_state,
                      g_temp_valid ? g_temp_c : NAN,
                      net::linked() ? "ok" : "sin_enlace",
                      net::last_report_ok());
    }
}
