/* Nodo acuático: capa ESP32 (Arduino). Toda la decisión está en lib/logic. */
#include <Arduino.h>
#include <esp_arduino_version.h>
#include <esp_task_wdt.h>
#include <math.h>
#include <OneWire.h>
#include <DallasTemperature.h>

#include "aqua_hal.h"
#include "aqua_logic.h"
#include "pins.h"

using namespace aqua;

namespace {

class Esp32Hal : public Hal {
public:
    void begin() {
        const int pins[] = {kPinPump1, kPinPump2, kPinPump3, kPinValve};
        for (int p : pins) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
    }
    void write(Act a, bool on) override {
        static const int map[] = {kPinPump1, kPinPump2, kPinPump3, kPinValve};
        digitalWrite(map[static_cast<int>(a)], on ? HIGH : LOW);
    }
};

Esp32Hal g_hal;
Controller g_ctl;
A02Parser g_level;
bool g_temp_valid = false;
ModState g_temp_state = ModState::Offline;
float g_temp_c = 0.0f;

char g_line[80];
int g_line_n = 0;
unsigned long g_tick_ms = 0;

/* ---- DS18B20 con librerías OneWire + DallasTemperature (tiempos con
 * interrupciones deshabilitadas, más robusto que el bit-bang original) ---- */
OneWire g_ow(kPinDs18);
DallasTemperature g_dallas(&g_ow);

enum class DsPhase { Start, Wait };
DsPhase g_ds = DsPhase::Start;
unsigned long g_ds_ms = 0;

void ds_error() { g_temp_valid = false; g_temp_state = ModState::Error; }

void ds_begin() {
    g_dallas.begin();
    g_dallas.setResolution(12);
    g_dallas.setWaitForConversion(false);  // no bloqueante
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
            if (ds18_decode(pad, &c)) { g_temp_valid = true; g_temp_state = ModState::Ok; g_temp_c = c; }
            else ds_error();
        }
        g_ds = DsPhase::Start;
    }
    if (g_ow.reset() == 0) { ds_error(); return; }
    g_dallas.requestTemperatures();  // CONVERT T a todos (skip ROM), no espera
    g_ds = DsPhase::Wait; g_ds_ms = millis();
}

void poll_level() {
    while (Serial2.available() > 0) g_level.feed(static_cast<uint8_t>(Serial2.read()), millis());
    g_level.age(millis());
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
    g_hal.begin();                 // potencia en LOW antes que nada
    Serial.begin(kLogBaud);
    Serial2.begin(kLevelBaud, SERIAL_8N1, kPinLevelRx, kPinLevelTx);
    ds_begin();
    analogReadResolution(12);
    analogSetPinAttenuation(kPinTurbidity, ADC_11db);
    Serial.println("nodo=acuatico pinout=PT_ACUATICO_rev1 UART2=16/17");
    Serial.println("cmd: ROLE FILL|FILTER|DRAIN <1-3> | SET LEVEL <lejos_mm> <cerca_mm> | SET TURB <leve_adc> <alta_adc> | SET FILTER <s> | SET DRAIN <vacio_mm> [max_s] | CLEAR | PUMP <1-3> <0|1> | VALVE <0|1>");
    Serial.println("def: roles fill=1 filter=2 drain=3, TURB 3000 2000, FILTER 300, DRAIN 400 600 (PENDIENTE_VERIFICACION)");
    wdt_begin();
    g_tick_ms = millis();
}

void loop() {
    poll_console();
    poll_level();
    esp_task_wdt_reset();
    if (millis() - g_tick_ms < kControlMs) return;
    g_tick_ms = millis();
    poll_temp();
    Inputs in{};
    in.level_valid = g_level.valid();
    in.level_state = g_level.state();
    in.level_mm = g_level.mm();
    in.temp_valid = g_temp_valid;
    in.temp_state = g_temp_state;
    in.temp_c = g_temp_c;
    in.turb_counts = analogRead(kPinTurbidity);
    in.turb_state = ModState::Ok;   // la lógica marca inválido si adc < kTurbMinValid
    in.now_ms = millis();
    const Outputs o = g_ctl.step(in);
    apply(g_hal, o);
    Serial.printf("ms=%lu run=%s health=%s level=%s mm=%d temp=%s tc=%.2f adc=%d cyc=%s%s fill=%d roles=%d/%d/%d p=%d%d%d v=%d\n",
                  millis(), run_name(o.run), health_name(o.health), mod_name(in.level_state),
                  in.level_valid ? in.level_mm : -1, mod_name(in.temp_state),
                  in.temp_valid ? in.temp_c : NAN, in.turb_counts, cycle_name(o.cycle), o.cycle_fault ? "(FAULT)" : "", o.filling,
                  g_ctl.fill_pump() + 1, g_ctl.filter_pump() + 1, g_ctl.drain_pump() + 1,
                  digitalRead(kPinPump1), digitalRead(kPinPump2), digitalRead(kPinPump3), digitalRead(kPinValve));
}
