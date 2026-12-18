/* Nodo ambiental: capa ESP32 (Arduino). Toda la decisión está en lib/logic. */
#include <Arduino.h>
#include <Wire.h>
#include <esp_arduino_version.h>
#include <esp_task_wdt.h>
#include <math.h>

#include "env_hal.h"
#include "env_logic.h"
#include "pins.h"

using namespace env;

namespace {

class Esp32Hal : public Hal {
public:
    void begin() {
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
AirSample g_air{ModState::Offline, false, 0, 0};
Co2Sample g_co2{ModState::Offline, false, 0, 0, 0};
bool g_sht_wait = false;
unsigned long g_sht_ms = 0;
unsigned long g_scd_ms = 0;
bool g_scd_started = false;

char g_line[80];
int g_line_n = 0;
unsigned long g_tick_ms = 0;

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
    if ((((rdy[0] << 8) | rdy[1]) & 0x07FF) == 0) return;   // sin dato nuevo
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

void poll_console() {
    while (Serial.available() > 0) {
        const char ch = static_cast<char>(Serial.read());
        if (ch == '\r') continue;
        if (ch == '\n') {
            g_line[g_line_n] = '\0';
            if (g_line_n > 0) {
                char reply[48];
                g_ctl.on_line(g_line, reply, sizeof reply);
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
    g_hal.begin();   // PTC y ventiladores en LOW antes que nada
    Serial.begin(kLogBaud);
    Wire.begin(kPinSda, kPinScl);
    Wire.setClock(100000);
    Serial.println("nodo=terrestre pinout=AMB-V1 propuesto PENDIENTE_VERIFICACION");
    Serial.println("cmd: SET FAN <on_c> <off_c> | SET HEAT <on_c> <off_c> | SET CO2 <on_ppm> <off_ppm> | HEAT OFF");
    sht_start();
    wdt_begin();
    g_tick_ms = millis();
}

void loop() {
    poll_console();
    esp_task_wdt_reset();
    if (millis() - g_tick_ms < kControlMs) return;
    g_tick_ms = millis();
    sht_poll();
    scd_poll();
    const Outputs o = g_ctl.step(g_air, g_co2, millis());
    apply(g_hal, o);
    Serial.printf("ms=%lu run=%s health=%s air=%s tc=%.2f rh=%.1f co2=%s ppm=%u fan=%d ext=%d heat=%d dem_f=%d dem_h=%d\n",
                  millis(), run_name(o.run), health_name(o.health), mod_name(g_air.state),
                  g_air.valid ? g_air.temperature_c : NAN, g_air.valid ? g_air.humidity_pct : NAN,
                  mod_name(g_co2.state), g_co2.valid ? g_co2.ppm : 0,
                  digitalRead(kPinFan), digitalRead(kPinFan2), digitalRead(kPinHeat), o.fan_demand, o.heat_demand);
}
