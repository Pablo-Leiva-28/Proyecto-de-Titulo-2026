/* Nodo acuático de banco, copia con publicación.
   Lecturas del sketch que ya mide (DS18 por scratchpad, turbidez ADC, A02YYUW).
   WIFI_AP_STA: SoftAP PT-ACUATICO en 192.168.4.1, un solo arranque, antes de la STA.
   STA: la alterna si el barrido la ve (o si el barrido falla); si no, la de casa. Sin bloquear el arranque;
   si no asocia o se cae, se reintenta sola (ver net_link.h). Nunca se corta una STA asociada.
   Con la red de casa: http://pt-acuatico.local/api/state o la IP que imprime el serie.
   Cada pocos segundos publica el JSON de /api/state en PT_INGEST_URL.
   Las claves están solo en wifi_secrets.h.
   GPIO14 es el humidificador de 12 V. Arranca apagado (HUMIDEN 0 en NVS).
   Automático: con HUMIDEN 1, HIGH solo si la humedad válida del ambiental está bajo hum_set (default 40 %).
   Manual: GPIO14 sigue directo a HUMID 0/1.
   Nivel A02YYUW: 99 mm = vacío (0 %). El lleno lo fija SET LEVEL 99 <mm> y queda en NVS.
   Esa distancia puede ser menor de 30 mm; al guardarla no cuenta como zona ciega.
   MODO POR NODO (27-11-2026): el AUTO/MANUAL de este nodo solo manda bombas (GPIO25/26/27) y
   humidificador (GPIO14). Se guarda en NVS ("aqua"/"modo") y se restaura al encender; sin dato,
   MANUAL como siempre. PT_ACU_MODO_NVS 0 vuelve a arrancar siempre en MANUAL.
   El modo del ambiental es aparte (ver net_link.h). Texto de antes, válido solo con PT_MODO_GLOBAL 1:
   MODO GLOBAL: este nodo manda el modo. AUTO 0/1 (por /api/cmd o /api/amb/cmd) vale para los dos
   nodos y se reenvía al ambiental; cada ~1 s se corrige si el ambiental quedó distinto.
   La consigna y el modo manual entran desde la app en la red de casa.
   El control no se publica en la página. */
#include <Arduino.h>
#include <Preferences.h>
#include <esp_arduino_version.h>
#include <esp_task_wdt.h>
#include <OneWire.h>
#include <DallasTemperature.h>

#include "aqua_hal.h"
#include "aqua_logic.h"
#include "pins.h"
#include "net_link.h"

using namespace aqua;

namespace {

class Esp32Hal : public Hal {
public:
    void begin() {
        const int pins[] = {kPinPump1, kPinPump2, kPinPump3};
        for (int p : pins) { digitalWrite(p, LOW); pinMode(p, OUTPUT); digitalWrite(p, LOW); }
        digitalWrite(kPinValve, LOW);
        pinMode(kPinValve, OUTPUT);
        digitalWrite(kPinValve, LOW);
    }
    void write(Act a, bool on) override {
        const int pin = (a == Act::Valve) ? kPinValve
            : (a == Act::Pump1) ? kPinPump1
            : (a == Act::Pump2) ? kPinPump2
            : (a == Act::Pump3) ? kPinPump3
            : -1;
        if (pin < 0) return;
        const int level = on ? HIGH : LOW;
        /* Mismo nivel que ya está clavado: no se reescribe. Reescribir cada tick
           pulsa la compuerta y la bomba carga la fuente a rachas. */
        if (digitalRead(pin) == level) return;
        digitalWrite(pin, level);
    }
};

Esp32Hal g_hal;
Controller g_ctl;
Preferences g_prefs;
SemaphoreHandle_t g_ctl_mx = nullptr;
struct CtlLock { CtlLock() { xSemaphoreTake(g_ctl_mx, portMAX_DELAY); } ~CtlLock() { xSemaphoreGive(g_ctl_mx); } };

OneWire g_ow(kPinDs18);
DallasTemperature g_dallas(&g_ow);
uint8_t g_frm[4];
int g_n = 0;
int g_mm = -1;
bool g_ok = false;
unsigned long g_seen = 0;
bool g_wait = false;
unsigned long g_ds_ms = 0;
bool g_temp_ok = false;
bool g_temp_tried = false;
float g_tc = 0;
unsigned long g_temp_sample_ms = 0;

char g_line[80];
int g_line_n = 0;
unsigned long g_tick_ms = 0;

void feed(uint8_t b) {
    if (g_n == 0 && b != 0xFF) return;
    g_frm[g_n++] = b;
    if (g_n < 4) return;
    g_n = 0;
    if (((0xFFu + g_frm[1] + g_frm[2]) & 0xFF) != g_frm[3]) return;
    const int mm = (g_frm[1] << 8) | g_frm[2];
    if (mm <= 0) {
        g_ok = false;   // 0 no es distancia. Bajo 30 mm puede ser el estanque lleno.
        return;
    }
    g_mm = mm;
    g_ok = true;
    g_seen = millis();
}

bool ds_decode(const uint8_t *p, float *c) {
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
    int16_t raw = (int16_t)((p[1] << 8) | p[0]);
    *c = raw / 16.0f;
    return true;
}

void poll_temp() {
    if (g_wait) {
        if (millis() - g_ds_ms < 800) return;
        g_temp_ok = false;
        if (g_ow.reset()) {
            uint8_t pad[9];
            g_ow.skip();
            g_ow.write(0xBE);
            for (int i = 0; i < 9; ++i) pad[i] = g_ow.read();
            g_temp_ok = ds_decode(pad, &g_tc);
            if (g_temp_ok) g_temp_sample_ms = millis();
        }
        g_temp_tried = true;
        g_wait = false;
    }
    if (!g_ow.reset()) { g_temp_ok = false; return; }
    g_dallas.requestTemperatures();
    g_wait = true;
    g_ds_ms = millis();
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

#ifndef PT_ACU_MODO_NVS
#define PT_ACU_MODO_NVS 1
#endif
int g_modo_saved = -1;

/* Modo propio desde NVS. 1 = AUTO; 0 o sin dato = MANUAL (el default de siempre). */
void persist_mode_load() {
#if PT_ACU_MODO_NVS
    int m = -1;
    if (g_prefs.begin("aqua", true)) {
        m = g_prefs.getChar("modo", -1);
        g_prefs.end();
    }
    if (m == 1) { char r[32]; CtlLock l; g_ctl.on_line("AUTO 1", r, sizeof r); }
    g_modo_saved = m;
    Serial.printf("nvs: modo acuatico=%s\n", m == 1 ? "AUTO" : (m == 0 ? "MANUAL" : "sin dato -> MANUAL"));
#else
    Serial.println("nvs: modo acuatico no se restaura (PT_ACU_MODO_NVS 0) -> MANUAL");
#endif
}

void persist_mode_if_changed() {
#if PT_ACU_MODO_NVS
    bool a = false;
    { CtlLock l; a = g_ctl.auto_on(); }
    const int m = a ? 1 : 0;
    if (m == g_modo_saved) return;
    if (!g_prefs.begin("aqua", false)) return;
    g_prefs.putChar("modo", static_cast<int8_t>(m));
    g_prefs.end();
    g_modo_saved = m;
    Serial.printf("nvs: modo acuatico guardado %s\n", m ? "AUTO" : "MANUAL");
#endif
}

void persist_lleno_load() {
    int mm = -1;
    if (g_prefs.begin("aqua", true)) {
        mm = g_prefs.getInt("lleno_mm", -1);
        g_prefs.end();
    }
    if (mm > 0 && mm < kLevelEmptyMm) {
        CtlLock l;
        g_ctl.set_full_mm(mm);
    }
    Serial.printf("nvs: lleno_mm=%d\n", mm);
}

void persist_lleno_if_dirty() {
    int mm = 0;
    {
        CtlLock l;
        if (!g_ctl.take_full_dirty()) return;
        mm = g_ctl.full_mm();
    }
    if (!g_prefs.begin("aqua", false)) {
        Serial.println("nvs: error al abrir lleno");
        CtlLock l;
        g_ctl.mark_full_dirty();
        return;
    }
    g_prefs.putInt("lleno_mm", mm);
    g_prefs.end();
    Serial.printf("nvs: lleno_mm=%d\n", mm);
}

void persist_humid_load() {
    bool on = false;
    if (g_prefs.begin("aqua", true)) {
        on = g_prefs.getBool("humid_en", false);
        g_prefs.end();
    }
    g_ctl.set_humid_enabled(on);
    Serial.printf("nvs: humid_en=%d\n", on ? 1 : 0);
}

void persist_humid_if_dirty() {
    bool en = false;
    {
        CtlLock l;
        if (!g_ctl.take_humid_dirty()) return;
        en = g_ctl.humid_enabled();
    }
    if (!g_prefs.begin("aqua", false)) {
        Serial.println("nvs: error al abrir humidificador");
        CtlLock l;
        g_ctl.mark_humid_dirty();
        return;
    }
    g_prefs.putBool("humid_en", en);
    g_prefs.end();
    Serial.printf("nvs: humid_en=%d\n", en ? 1 : 0);
}

void persist_turbwait_load() {
    int minutes = kTurbDrainMinDefault;
    if (g_prefs.begin("aqua", true)) {
        minutes = g_prefs.getInt("turb_wait", kTurbDrainMinDefault);
        g_prefs.end();
    }
    if (minutes < kTurbDrainMinLo || minutes > kTurbDrainMinHi) minutes = kTurbDrainMinDefault;
    g_ctl.set_turb_drain_min(minutes);
    Serial.printf("nvs: turb_wait=%d min\n", minutes);
}

void persist_turbwait_if_dirty() {
    int minutes = kTurbDrainMinDefault;
    {
        CtlLock l;
        if (!g_ctl.take_turb_drain_dirty()) return;
        minutes = g_ctl.turb_drain_min();
    }
    if (!g_prefs.begin("aqua", false)) {
        Serial.println("nvs: error al abrir turb_wait");
        CtlLock l;
        g_ctl.mark_turb_drain_dirty();
        return;
    }
    g_prefs.putInt("turb_wait", minutes);
    g_prefs.end();
    Serial.printf("nvs: turb_wait=%d min\n", minutes);
}

void poll_console() {
    while (Serial.available() > 0) {
        const char ch = static_cast<char>(Serial.read());
        if (ch == '\r') continue;
        if (ch == '\n') {
            g_line[g_line_n] = '\0';
            if (g_line_n > 0) {
                char reply[512];
                { CtlLock l; g_ctl.on_line(g_line, reply, sizeof reply); }
                if (reply[0]) Serial.println(reply);
            }
            g_line_n = 0;
            continue;
        }
        if (g_line_n < static_cast<int>(sizeof(g_line)) - 1) g_line[g_line_n++] = ch;
    }
}

}  // namespace

void setup() {
    g_hal.begin();
    Serial.begin(kLogBaud);
    Serial2.begin(kLevelBaud, SERIAL_8N1, kPinLevelRx, kPinLevelTx);
    g_dallas.begin();
    g_dallas.setResolution(12);
    g_dallas.setWaitForConversion(false);
    analogReadResolution(12);
    analogSetPinAttenuation(kPinTurbidity, ADC_11db);
    Serial.printf("sensores: ds_count=%d\n", g_dallas.getDeviceCount());
    Serial.println("nodo=acuatico banco DS=GPIO4 scratchpad UART2=GPIO16/17 turb=GPIO36 valvula=GPIO14 LOW");
    Serial.println("roles: GPIO25 filtro, GPIO26 llenado, GPIO27 vaciado");
    Serial.println("cmd: SET TEMP <c> | SET TURBWAIT <min> | AUTO <0|1> | PUMP <1-3> <0|1> | HUMID <0|1> | HUMIDEN <0|1> | STATUS (PUMP/HUMID pasan a MANUAL)");
    Serial.println("bombas: una a la vez; manual enciende sin distancia; automatico no");
    Serial.println("nivel: vacio fijo 99 mm; lleno = SET LEVEL 99 <mm> (puede ser < 30 mm)");
    g_ctl_mx = xSemaphoreCreateMutex();
    persist_humid_load();
    persist_lleno_load();
    persist_turbwait_load();
    persist_mode_load();
    wdt_begin();
    net::begin([](const char *line, char *r, size_t n) { CtlLock l; g_ctl.on_line(line, r, n); },
               [](char *b, size_t n) { CtlLock l; g_ctl.status_json(b, n); });
    Serial.println("red: WIFI_AP_STA anfitrion PT-ACUATICO 192.168.4.1 · red de casa con reintento · modo por nodo (/api/modo) · lecturas del ambiental por ESP-NOW");
    g_tick_ms = millis();
}

void loop() {
    poll_console();
    persist_humid_if_dirty();
    persist_lleno_if_dirty();
    persist_turbwait_if_dirty();
    while (Serial2.available()) feed(static_cast<uint8_t>(Serial2.read()));
    if (g_ok && millis() - g_seen > kLevelTimeoutMs) g_ok = false;
    poll_temp();
    esp_task_wdt_reset();
    if (millis() - g_tick_ms < kControlMs) return;
    g_tick_ms = millis();

    Inputs in{};
    in.level_valid = g_ok;
    in.level_state = g_ok ? ModState::Ok : (g_seen ? ModState::Error : ModState::Offline);
    in.level_mm = g_ok ? g_mm : -1;
    in.temp_valid = g_temp_ok;
    in.temp_state = g_temp_ok ? ModState::Ok : (g_temp_tried ? ModState::Error : ModState::Offline);
    in.temp_c = g_tc;
    in.temp_sample_ms = g_temp_ok ? g_temp_sample_ms : 0;
    in.turb_counts = analogRead(kPinTurbidity);
    in.turb_state = ModState::Ok;
    in.now_ms = millis();
    in.amb_hum_valid = net::amb_humidity(&in.amb_hum_pct);
    in.amb_hum_set = kHumOnBelowPct;
    {
        float guardada = 0.0f;
        if (net::amb_hum_set(&guardada)) in.amb_hum_set = guardada;
    }
    Outputs o;
    float shown_c = g_tc;
    bool shown_ok = g_temp_ok;
    {
        CtlLock l;
        o = g_ctl.step(in);
        apply(g_hal, o);
        float held = 0;
        if (g_ctl.shown_temp(&held)) { shown_c = held; shown_ok = true; }
    }
    persist_mode_if_changed();
    Serial.printf("modo=%s temp=%s%.2f C  turb_adc=%d  dist=%s%d mm (%s%d %%)  run=%s p=%d%d%d v=%d\n",
                  g_ctl.auto_on() ? "AUTO" : "MANUAL",
                  shown_ok ? "" : "sin ", shown_ok ? shown_c : -127.0f,
                  in.turb_counts, g_ok ? "" : "sin ", g_ok ? g_mm : -1,
                  g_ok ? "" : "sin ", (g_ok && g_ctl.full_set()) ? level_percent(g_mm, g_ctl.full_mm()) : -1,
                  run_name(o.run),
                  digitalRead(kPinPump1), digitalRead(kPinPump2), digitalRead(kPinPump3),
                  digitalRead(kPinValve));
}
