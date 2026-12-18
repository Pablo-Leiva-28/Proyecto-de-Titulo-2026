/* Nodo ambiental: capa ESP32 (Arduino). Toda la decisión está en env_logic.
   AUTO: calefactor por pronóstico hacia 27 °C; enfriamiento con ambos ventiladores
   si el interior está sobre la consigna y el exterior fresco está más frío;
   CO2 > 1000 ppm fuerza ambos ventiladores. MANUAL: solo órdenes FAN/HEAT. */
#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <esp_arduino_version.h>
#include <esp_task_wdt.h>
#include <math.h>

#include "env_hal.h"
#include "env_logic.h"
#include "pins.h"
#include "net_link.h"

using namespace env;

/* Línea CSV periódica en el serie (uptime, T interior, T exterior, predicción).
   120000 = 2 min. Recomendado 60000..300000 (1–5 min). 0 la apaga. */
#ifndef PT_LOG_CSV_MS
#define PT_LOG_CSV_MS 120000UL
#endif

/* MODO POR NODO (27-11-2026): el AUTO/MANUAL de este nodo solo manda FAN1 (GPIO25), FAN2 (GPIO26)
   y el calefactor PTC (GPIO27). Se guarda en NVS ("env"/"modo") y se restaura al encender.
   Sin dato en NVS: PT_AMB_MODO_DEFAULT (0 = MANUAL, que era lo que quedaba al encender con el
   modo global: el acuático lo bajaba a MANUAL). El acuático ya no lo pisa: solo le llega un
   AUTO x cuando alguien lo pide (app, /api/modo, /api/amb/cmd o el /api/cmd de este nodo). */
#ifndef PT_AMB_MODO_DEFAULT
#define PT_AMB_MODO_DEFAULT 0
#endif

namespace {

class Esp32Hal : public Hal {
public:
    void begin() {
        /* LOW antes de OUTPUT: evita glitch de arranque en gates MOSFET. */
        const int pins[] = {kPinHeat, kPinFan, kPinFan2};
        for (int p : pins) { digitalWrite(p, LOW); pinMode(p, OUTPUT); digitalWrite(p, LOW); }
    }
    void write(Act a, bool on) override {
        static const int map[] = {kPinFan, kPinFan2, kPinHeat};
        digitalWrite(map[static_cast<int>(a)], on ? HIGH : LOW);
    }
};

Esp32Hal g_hal;
Controller g_ctl;
SemaphoreHandle_t g_ctl_mx = nullptr;   // Controller compartido entre loop() y la tarea de red
struct CtlLock { CtlLock() { xSemaphoreTake(g_ctl_mx, portMAX_DELAY); } ~CtlLock() { xSemaphoreGive(g_ctl_mx); } };
Preferences g_prefs;
AirSample g_air{ModState::Offline, false, 0, 0};
Co2Sample g_co2{ModState::Offline, false, 0, 0, 0};
bool g_sht_wait = false;
unsigned long g_sht_ms = 0;
unsigned long g_scd_ms = 0;
bool g_scd_started = false;

char g_line[80];
int g_line_n = 0;
unsigned long g_tick_ms = 0;
unsigned long g_csv_ms = 0;
bool g_csv_hdr = false;

bool i2c_cmd(uint8_t addr, uint16_t cmd) {
    Wire.beginTransmission(addr);
    Wire.write(cmd >> 8);
    Wire.write(cmd & 0xFF);
    return Wire.endTransmission() == 0;
}

bool i2c_read(uint8_t addr, uint8_t *buf, uint8_t n) {
    if (Wire.requestFrom(addr, n) != n) return false;
    for (int i = 0; i < n; ++i) buf[i] = static_cast<uint8_t>(Wire.read());
    return true;
}

void sht_start() {
    if (!i2c_cmd(kSht30Addr, 0x2400)) { g_air = AirSample{ModState::Error, false, 0, 0}; g_sht_wait = false; return; }
    g_sht_wait = true;
    g_sht_ms = millis();
}

void sht_poll() {
    if (!g_sht_wait) { sht_start(); return; }
    if (millis() - g_sht_ms < kShtWaitMs) return;
    g_sht_wait = false;
    uint8_t raw[6];
    AirSample s;
    if (i2c_read(kSht30Addr, raw, 6) && sht30_decode(raw, &s)) g_air = s;
    else g_air = AirSample{ModState::Error, false, 0, 0};
    sht_start();
}

void scd_poll() {
    if (!g_scd_started) {
        g_scd_started = i2c_cmd(kScd41Addr, 0x21B1);   // start_periodic_measurement
        if (!g_scd_started) g_co2.state = ModState::Error, g_co2.valid = false;
        g_scd_ms = millis();
        return;
    }
    if (millis() - g_scd_ms < kScdPollMs) return;
    g_scd_ms = millis();
    uint8_t rdy[3];
    if (!i2c_cmd(kScd41Addr, 0xE4B8)) { g_co2 = Co2Sample{ModState::Error, false, 0, 0, 0}; g_scd_started = false; return; }
    delay(1);
    if (!i2c_read(kScd41Addr, rdy, 3) || sensirion_crc8(rdy, 2) != rdy[2]) { g_co2 = Co2Sample{ModState::Error, false, 0, 0, 0}; return; }
    if ((((rdy[0] << 8) | rdy[1]) & 0x07FF) == 0) return;
    uint8_t raw[9];
    Co2Sample s;
    if (i2c_cmd(kScd41Addr, 0xEC05) && (delay(1), i2c_read(kScd41Addr, raw, 9)) && scd41_decode(raw, &s)) g_co2 = s;
    else g_co2 = Co2Sample{ModState::Error, false, 0, 0, 0};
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

void persist_load() {
    if (!g_prefs.begin("env", true)) return;  // read-only
    PersistConfig cfg{};
    cfg.fan_set = g_prefs.getBool("fan_set", false);
    cfg.fan_on_c = g_prefs.getFloat("fan_on", 0);
    cfg.fan_off_c = g_prefs.getFloat("fan_off", 0);
    cfg.heat_set = g_prefs.getBool("heat_set", false);
    cfg.heat_on_c = g_prefs.getFloat("heat_on", 0);
    cfg.heat_off_c = g_prefs.getFloat("heat_off", 0);
    cfg.co2_on_ppm = static_cast<uint16_t>(g_prefs.getUShort("co2_on", kCo2OnPpmDefault));
    cfg.co2_off_ppm = static_cast<uint16_t>(g_prefs.getUShort("co2_off", kCo2OffPpmDefault));
    cfg.set_c = g_prefs.getFloat("set_c", kTempSetDefaultC);
    cfg.hum_set = g_prefs.getFloat("hum_set", kHumSetDefault);
    cfg.track_ext = g_prefs.getBool("track_ext", false);
    const bool ext_ok = g_prefs.getBool("ext_ok", false);
    const float ext_now = g_prefs.getFloat("ext_now", 0);
    const float ext_prev = g_prefs.getFloat("ext_prev", 0);
    g_prefs.end();
    g_ctl.import_persist(cfg);
    if (ext_ok) net::ext_hold_seed(ext_now, ext_prev);
    Serial.printf("nvs: fan_set=%d heat_set=%d co2=%u/%u ext_par=%d track_ext=%d\n",
                  cfg.fan_set ? 1 : 0, cfg.heat_set ? 1 : 0, cfg.co2_on_ppm, cfg.co2_off_ppm, ext_ok ? 1 : 0,
                  cfg.track_ext ? 1 : 0);
}

void ext_persist_save_if_due() {
    float now_c = 0, prev_c = 0;
    if (!net::ext_hold_pending(&now_c, &prev_c)) return;
    if (!g_prefs.begin("env", false)) return;
    g_prefs.putBool("ext_ok", true);
    g_prefs.putFloat("ext_now", now_c);
    g_prefs.putFloat("ext_prev", prev_c);
    g_prefs.end();
    net::ext_hold_mark_saved();
    Serial.printf("nvs: par exterior ahora=%.2f hace_1h=%.2f\n", now_c, prev_c);
}

void persist_save_if_dirty() {
    PersistConfig cfg;
    { CtlLock l; if (!g_ctl.take_persist_dirty()) return; cfg = g_ctl.export_persist(); }
    if (!g_prefs.begin("env", false)) {
        Serial.println("nvs: error al abrir para escritura");
        return;
    }
    g_prefs.putBool("fan_set", cfg.fan_set);
    g_prefs.putFloat("fan_on", cfg.fan_on_c);
    g_prefs.putFloat("fan_off", cfg.fan_off_c);
    g_prefs.putBool("heat_set", cfg.heat_set);
    g_prefs.putFloat("heat_on", cfg.heat_on_c);
    g_prefs.putFloat("heat_off", cfg.heat_off_c);
    g_prefs.putUShort("co2_on", cfg.co2_on_ppm);
    g_prefs.putUShort("co2_off", cfg.co2_off_ppm);
    g_prefs.putFloat("set_c", cfg.set_c);
    g_prefs.putFloat("hum_set", cfg.hum_set);
    g_prefs.putBool("track_ext", cfg.track_ext);
    g_prefs.end();
    Serial.println("nvs: umbrales guardados");
}

int g_modo_saved = -1;

void persist_mode_load() {
    int m = -1;
    if (g_prefs.begin("env", true)) {
        m = g_prefs.getChar("modo", -1);
        g_prefs.end();
    }
    const int use = m < 0 ? (PT_AMB_MODO_DEFAULT ? 1 : 0) : m;
    { char r[32]; CtlLock l; g_ctl.on_line(use ? "AUTO 1" : "AUTO 0", r, sizeof r); }
    g_modo_saved = m;
    Serial.printf("nvs: modo ambiental=%s%s\n", use ? "AUTO" : "MANUAL", m < 0 ? " (sin dato, default)" : "");
}

void persist_mode_if_changed() {
    bool a = false;
    { CtlLock l; a = g_ctl.auto_on(); }
    const int m = a ? 1 : 0;
    if (m == g_modo_saved) return;
    if (!g_prefs.begin("env", false)) return;
    g_prefs.putChar("modo", static_cast<int8_t>(m));
    g_prefs.end();
    g_modo_saved = m;
    Serial.printf("nvs: modo ambiental guardado %s\n", m ? "AUTO" : "MANUAL");
}

void poll_console() {
    while (Serial.available() > 0) {
        const char ch = static_cast<char>(Serial.read());
        if (ch == '\r') continue;
        if (ch == '\n') {
            g_line[g_line_n] = '\0';
            if (g_line_n > 0) {
                char reply[400];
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
    g_hal.begin();   // HEAT y ventiladores en LOW antes que nada
    Serial.begin(kLogBaud);
    Wire.begin(kPinSda, kPinScl);
    Wire.setClock(100000);
    Serial.println("nodo=ambiental pinout=PT_AMBIENTAL_FINAL_1 FAN1=25 FAN2=26 HEAT=27 I2C=21/22");
    Serial.println("pronostico: par t_ext (ahora y ~1 h) en NVS; sin trama fresca de 3 min el calefactor queda apagado");
    Serial.println("calefactor: 70 % de cada 10 s en GPIO27, junto con el ventilador de entrada");
    Serial.println("enfriamiento AUTO: ambos ventiladores si t_int >= set+1.0 C, t_ext fresca (<3 min) y t_ext < t_int-0.5 C; apaga si t_int <= set+0.5 C, si t_int-t_ext < 0.2 C o si t_ext no esta fresca; nunca junto con el calefactor (si el interior medido pide enfriar, el calefactor queda apagado)");
    Serial.println("track ext AUTO: TRACK EXT 1 no calienta y acerca t_int a t_ext (fresca) con ambos ventiladores hasta t_int-t_ext < 0.2 C; si t_ext no esta fresca apaga el enfriamiento; SET TEMP <c> lo desactiva y se guarda en NVS");
    Serial.println("pronostico: en MANUAL se calcula y publica t_hat_c, t_ext_prev_c y t_ext_hat_c; no manda FAN/HEAT");
#if PT_LOG_CSV_MS > 0
    Serial.printf("csv: cada %lu s  csv,uptime_ms,t_int_c,t_ext_c,t_ext_prev_c,t_ext_hat_c,t_hat_c,auto  (PT_LOG_CSV_MS=0 lo apaga)\n",
                  PT_LOG_CSV_MS / 1000UL);
#endif
    Serial.println("cmd: SET TEMP <c> | TRACK EXT <0|1> | SET HUM <pct> | AUTO <0|1> | STATUS | FAN <1|2> <0|1> | HEAT <0|1> (FAN/HEAT pasan a MANUAL: sin automatico; SET TEMP apaga TRACK EXT)");
    persist_load();
    sht_start();
    g_ctl_mx = xSemaphoreCreateMutex();
    persist_mode_load();
    wdt_begin();
    net::begin([](const char *line, char *r, size_t n) { CtlLock l; g_ctl.on_line(line, r, n); },
               [](char *b, size_t n) { CtlLock l; g_ctl.status_json(b, n); });
    Serial.println("red: cliente de PT-ACUATICO con IP fija 192.168.4.2 · lecturas por ESP-NOW");
    g_tick_ms = millis();
}

void loop() {
    poll_console();
    /* La red corre en su propia tarea: el control no depende del Wi-Fi ni del acuático. */
    esp_task_wdt_reset();
    if (millis() - g_tick_ms < kControlMs) return;
    g_tick_ms = millis();
    sht_poll();
    scd_poll();
    ExtSample ext{};
    ext.fresh = net::ext_latest(&ext.t_ext_c, nullptr);
    float prev = 0;
    float now_pair = 0;
    ext.valid = net::ext_pair(&now_pair, &prev);
    if (ext.valid) {
        if (!ext.fresh) ext.t_ext_c = now_pair;
        ext.t_prev_c = prev;
    }
    Outputs o;
    { CtlLock l; o = g_ctl.step(g_air, g_co2, ext, millis()); apply(g_hal, o); }
    persist_save_if_dirty();       // también guarda SET llegados por red (antes solo por serie)
    persist_mode_if_changed();     // modo propio en NVS (solo si cambió)
    ext_persist_save_if_due();     // par de temperatura exterior, como máximo una vez por minuto
    Serial.printf("ms=%lu modo=%s run=%s health=%s air=%s tc=%.2f rh=%.1f co2=%s ppm=%u fan=%d ext=%d heat=%d cool=%d track=%d dem_f=%d dem_h=%d pwm=%d\n",
                  millis(), g_ctl.auto_on() ? "AUTO" : "MANUAL", run_name(o.run), health_name(o.health), mod_name(g_air.state),
                  g_air.valid ? g_air.temperature_c : NAN, g_air.valid ? g_air.humidity_pct : NAN,
                  mod_name(g_co2.state), g_co2.valid ? g_co2.ppm : 0,
                  digitalRead(kPinFan), digitalRead(kPinFan2), digitalRead(kPinHeat),
                  o.cool ? 1 : 0, g_ctl.track_ext() ? 1 : 0, o.fan_demand, o.heat_demand, o.heat_pwm_pct);
#if PT_LOG_CSV_MS > 0
    if (g_csv_ms == 0 || millis() - g_csv_ms >= PT_LOG_CSV_MS) {
        g_csv_ms = millis();
        if (!g_csv_hdr) {
            Serial.println("csv,uptime_ms,t_int_c,t_ext_c,t_ext_prev_c,t_ext_hat_c,t_hat_c,auto");
            g_csv_hdr = true;
        }
        char line[160];
        { CtlLock l; g_ctl.csv_line(line, sizeof line, millis()); }
        Serial.println(line);
    }
#endif
}
