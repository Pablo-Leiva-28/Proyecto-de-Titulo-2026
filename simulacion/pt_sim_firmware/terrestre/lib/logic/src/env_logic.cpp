#include "env_logic.h"
#include <stdio.h>
#include <string.h>

namespace env {

uint8_t sensirion_crc8(const uint8_t *d, int n) {
    uint8_t c = 0xFF;
    for (int i = 0; i < n; ++i) {
        c ^= d[i];
        for (int b = 0; b < 8; ++b) c = (c & 0x80) ? static_cast<uint8_t>((c << 1) ^ 0x31) : static_cast<uint8_t>(c << 1);
    }
    return c;
}

bool sht30_decode(const uint8_t raw[6], AirSample *out) {
    if (sensirion_crc8(raw, 2) != raw[2] || sensirion_crc8(raw + 3, 2) != raw[5]) return false;
    const float t = -45.0f + 175.0f * static_cast<float>((raw[0] << 8) | raw[1]) / 65535.0f;
    const float h = 100.0f * static_cast<float>((raw[3] << 8) | raw[4]) / 65535.0f;
    if (t < -40.0f || t > 125.0f || h < 0.0f || h > 100.0f) return false;
    *out = AirSample{ModState::Ok, true, t, h};
    return true;
}

bool scd41_decode(const uint8_t raw[9], Co2Sample *out) {
    for (int w = 0; w < 3; ++w)
        if (sensirion_crc8(raw + 3 * w, 2) != raw[3 * w + 2]) return false;
    const uint16_t co2 = static_cast<uint16_t>((raw[0] << 8) | raw[1]);
    const float t = -45.0f + 175.0f * static_cast<float>((raw[3] << 8) | raw[4]) / 65535.0f;
    const float h = 100.0f * static_cast<float>((raw[6] << 8) | raw[7]) / 65535.0f;
    if (co2 == 0) return false;   // el SCD4x entrega 0 cuando la medición no es válida
    *out = Co2Sample{ModState::Ok, true, co2, t, h};
    return true;
}

namespace {
void reply_set(char *r, size_t n, const char *s) { if (r && n) { strncpy(r, s, n - 1); r[n - 1] = '\0'; } }
bool fan_span_ok(float on_c, float off_c) { return off_c < on_c && off_c >= -40.0f && on_c <= 125.0f; }
bool heat_span_ok(float on_c, float off_c) { return on_c < off_c && on_c >= -40.0f && off_c <= 125.0f; }
}  // namespace

Controller::Controller()
    : fan_set_(false), heat_set_(false), fan_on_c_(0), fan_off_c_(0), heat_on_c_(0), heat_off_c_(0),
      co2_on_ppm_(kCo2OnPpmDefault), co2_off_ppm_(kCo2OffPpmDefault), co2_demand_(false),
      fan_demand_(false), heat_demand_(false), fan_was_on_(false), fan_on_since_ms_(0),
      post_run_(false), post_until_ms_(0), out_{} {
    out_.run = NodeRun::SelfTest;
    out_.health = NodeHealth::Critico;
}

void Controller::on_line(const char *line, char *reply, size_t n) {
    reply_set(reply, n, "");
    if (strncmp(line, "SET FAN ", 8) == 0) {
        float on_c = 0, off_c = 0;
        if (sscanf(line + 8, "%f %f", &on_c, &off_c) != 2 || !fan_span_ok(on_c, off_c) ||
            (heat_set_ && heat_off_c_ >= off_c)) {
            reply_set(reply, n, "rechazo fan");
            return;
        }
        fan_on_c_ = on_c; fan_off_c_ = off_c; fan_set_ = true;
        reply_set(reply, n, "fan ok");
    } else if (strncmp(line, "SET HEAT ", 9) == 0) {
        /* SET HEAT <on_c> <off_c>: calefacción si T <= on_c, se corta si T >= off_c.
           Debe quedar bajo la banda del ventilador (heat_off < fan_off). */
        float on_c = 0, off_c = 0;
        if (sscanf(line + 9, "%f %f", &on_c, &off_c) != 2 || !heat_span_ok(on_c, off_c) ||
            (fan_set_ && off_c >= fan_off_c_)) {
            reply_set(reply, n, "rechazo heat");
            return;
        }
        heat_on_c_ = on_c; heat_off_c_ = off_c; heat_set_ = true;
        reply_set(reply, n, "heat ok");
    } else if (strncmp(line, "SET CO2 ", 8) == 0) {
        /* SET CO2 <on_ppm> <off_ppm>: extractor si ppm >= on, se corta si ppm <= off (on > off). */
        unsigned on_p = 0, off_p = 0;
        if (sscanf(line + 8, "%u %u", &on_p, &off_p) != 2 || off_p >= on_p || off_p < 400 || on_p > 40000) {
            reply_set(reply, n, "rechazo co2");
            return;
        }
        co2_on_ppm_ = static_cast<uint16_t>(on_p); co2_off_ppm_ = static_cast<uint16_t>(off_p);
        reply_set(reply, n, "co2 ok");
    } else if (strcmp(line, "HEAT OFF") == 0) {
        heat_set_ = false;
        reply_set(reply, n, "heat off");
    }
}

Outputs Controller::step(const AirSample &air, const Co2Sample &co2, unsigned long now) {
    Outputs o{};
    const bool critical = !air.valid || air.state == ModState::Error;
    if (critical) {
        o.run = (out_.run == NodeRun::SelfTest && air.state != ModState::Error) ? NodeRun::SelfTest : NodeRun::FailSafe;
        fan_demand_ = false;
        heat_demand_ = false;
        co2_demand_ = false;
        post_run_ = false;   // fail-safe: todo LOW, como el original (ver README: post-ventilación)
    } else {
        o.run = NodeRun::Run;
        const float t = air.temperature_c;
        if (!fan_set_) fan_demand_ = false;
        else if (fan_demand_) { if (t <= fan_off_c_) fan_demand_ = false; }
        else if (t >= fan_on_c_) fan_demand_ = true;

        const bool was_heating = heat_demand_;
        if (!heat_set_) heat_demand_ = false;
        else if (heat_demand_) { if (t >= heat_off_c_) heat_demand_ = false; }
        else if (t <= heat_on_c_) heat_demand_ = true;
        if (was_heating && !heat_demand_) { post_run_ = true; post_until_ms_ = now + kHeatFanPostMs; }
        if (post_run_ && static_cast<long>(now - post_until_ms_) >= 0) post_run_ = false;

        /* La calefacción necesita aire: la demanda de calor enciende P0. PENDIENTE_VERIFICACION. */
        o.fan = fan_demand_ || heat_demand_ || post_run_;

        /* Extractor P1 por CO2 con histéresis. CO2 inválido/error => apagado. */
        if (!co2.valid || co2.state != ModState::Ok) co2_demand_ = false;
        else if (co2_demand_) { if (co2.ppm <= co2_off_ppm_) co2_demand_ = false; }
        else if (co2.ppm >= co2_on_ppm_) co2_demand_ = true;
    }
    if (o.fan && !fan_was_on_) fan_on_since_ms_ = now;
    fan_was_on_ = o.fan;

    /* ENCLAVAMIENTO: el PTC solo con P0 encendido y con P0 llevando kHeatFanLeadMs. */
    o.heater = heat_demand_ && o.fan && (now - fan_on_since_ms_) >= kHeatFanLeadMs;
    o.fan2 = !critical && co2_demand_;
    o.fan_demand = fan_demand_;
    o.heat_demand = heat_demand_;
    o.health = critical ? NodeHealth::Critico
             : (co2.valid && co2.state == ModState::Ok ? NodeHealth::Normal : NodeHealth::Degradado);
    out_ = o;
    return o;
}

}  // namespace env
