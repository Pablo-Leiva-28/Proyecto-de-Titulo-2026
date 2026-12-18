#include "env_logic.h"
#include "forecast_weights.h"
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
    if (co2 == 0) return false;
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
      fan_demand_(false), heat_demand_(false), cool_demand_(false), fan_was_on_(false), fan_on_since_ms_(0),
      post_run_(false), post_until_ms_(0), persist_dirty_(false), out_{} {
    out_.run = NodeRun::SelfTest;
    out_.health = NodeHealth::Critico;
}

PersistConfig Controller::export_persist() const {
    PersistConfig p{};
    p.fan_set = fan_set_;
    p.fan_on_c = fan_on_c_;
    p.fan_off_c = fan_off_c_;
    p.heat_set = heat_set_;
    p.heat_on_c = heat_on_c_;
    p.heat_off_c = heat_off_c_;
    p.co2_on_ppm = co2_on_ppm_;
    p.co2_off_ppm = co2_off_ppm_;
    p.set_c = set_c_;
    p.hum_set = hum_set_;
    p.track_ext = track_ext_;
    return p;
}

void Controller::import_persist(const PersistConfig &cfg) {
    /* No inventa consignas: solo aplica FAN/HEAT si el flag set viene true. */
    if (cfg.fan_set && fan_span_ok(cfg.fan_on_c, cfg.fan_off_c) &&
        (!cfg.heat_set || cfg.heat_off_c < cfg.fan_off_c)) {
        fan_on_c_ = cfg.fan_on_c; fan_off_c_ = cfg.fan_off_c; fan_set_ = true;
    } else {
        fan_set_ = false;
    }
    if (cfg.heat_set && heat_span_ok(cfg.heat_on_c, cfg.heat_off_c) &&
        (!fan_set_ || cfg.heat_off_c < fan_off_c_)) {
        heat_on_c_ = cfg.heat_on_c; heat_off_c_ = cfg.heat_off_c; heat_set_ = true;
    } else {
        heat_set_ = false;
    }
    if (cfg.co2_off_ppm < cfg.co2_on_ppm && cfg.co2_off_ppm >= 400 && cfg.co2_on_ppm <= 40000) {
        co2_on_ppm_ = cfg.co2_on_ppm; co2_off_ppm_ = cfg.co2_off_ppm;
    }
    if (cfg.set_c >= 10.0f && cfg.set_c <= 40.0f) set_c_ = cfg.set_c;
    if (cfg.hum_set >= 0.0f && cfg.hum_set <= 100.0f) hum_set_ = cfg.hum_set;
    track_ext_ = cfg.track_ext;
    persist_dirty_ = false;
}

bool Controller::take_persist_dirty() {
    const bool d = persist_dirty_;
    persist_dirty_ = false;
    return d;
}

/* Paso a MANUAL. Devuelve true solo si venía de automático. Al entrar se apaga
   todo lo que había pedido el automático; desde ahí solo mandan FAN/HEAT. */
bool Controller::enter_manual() {
    if (!auto_) return false;
    auto_ = false;
    man_fan_ = man_fan2_ = man_heat_ = false;
    co2_demand_ = false;
    heat_demand_ = false;
    cool_demand_ = false;
    t_hat_ok_ = false;
    t_hat_set_ok_ = false;
    return true;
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
        fan_on_c_ = on_c; fan_off_c_ = off_c; fan_set_ = true; persist_dirty_ = true;
        reply_set(reply, n, "fan ok");
    } else if (strncmp(line, "SET HEAT ", 9) == 0) {
        float on_c = 0, off_c = 0;
        if (sscanf(line + 9, "%f %f", &on_c, &off_c) != 2 || !heat_span_ok(on_c, off_c) ||
            (fan_set_ && off_c >= fan_off_c_)) {
            reply_set(reply, n, "rechazo heat");
            return;
        }
        heat_on_c_ = on_c; heat_off_c_ = off_c; heat_set_ = true; persist_dirty_ = true;
        reply_set(reply, n, "heat ok");
    } else if (strncmp(line, "SET TEMP ", 9) == 0) {
        float c = 0;
        if (sscanf(line + 9, "%f", &c) != 1 || c < 10.0f || c > 40.0f) {
            reply_set(reply, n, "rechazo temp");
            return;
        }
        set_c_ = c;
        track_ext_ = false;   // una consigna numérica cancela el seguimiento del exterior
        persist_dirty_ = true;
        reply_set(reply, n, "temp ok");
    } else if (strncmp(line, "SET HUM ", 8) == 0) {
        float h = 0;
        if (sscanf(line + 8, "%f", &h) != 1 || h < 0.0f || h > 100.0f) {
            reply_set(reply, n, "rechazo hum");
            return;
        }
        hum_set_ = h; persist_dirty_ = true;   // se guarda; el acuático la lee como cota si HUMIDEN está en 1
        reply_set(reply, n, "hum ok");
    } else if (strncmp(line, "SET CO2 ", 8) == 0) {
        unsigned on_p = 0, off_p = 0;
        if (sscanf(line + 8, "%u %u", &on_p, &off_p) != 2 || off_p >= on_p || off_p < 400 || on_p > 40000) {
            reply_set(reply, n, "rechazo co2");
            return;
        }
        co2_on_ppm_ = static_cast<uint16_t>(on_p); co2_off_ppm_ = static_cast<uint16_t>(off_p);
        persist_dirty_ = true;
        reply_set(reply, n, "co2 ok");
    } else if (strcmp(line, "TRACK EXT 0") == 0 || strcmp(line, "TRACK EXT 1") == 0) {
        const bool on = line[10] == '1';
        if (track_ext_ != on) {
            track_ext_ = on;
            persist_dirty_ = true;
        }
        reply_set(reply, n, on ? "track ext ok 1" : "track ext ok 0");
    } else if (strcmp(line, "AUTO 0") == 0) {
        /* MODO MANUAL: se suspende todo lo automático (pronóstico/calefactor, CO2 de
           los dos ventiladores, histéresis). Idempotente: si ya estaba en manual no
           borra lo que se encendió a mano (el acuático reenvía AUTO 0 al sincronizar). */
        enter_manual();
        reply_set(reply, n, "auto ok 0");
    } else if (strcmp(line, "AUTO 1") == 0) {
        /* Vuelve el automático: se borran los mandos manuales y el lazo retoma. */
        if (!auto_) {
            auto_ = true; man_fan_ = man_fan2_ = man_heat_ = false;
            co2_demand_ = false; heat_demand_ = false; cool_demand_ = false;
        }
        reply_set(reply, n, "auto ok 1");
    } else if (strcmp(line, "STATUS") == 0) {
        status_json(reply, n);
    } else if (strcmp(line, "FAN 1 1") == 0 || strcmp(line, "FAN 1 0") == 0 ||
               strcmp(line, "FAN 2 1") == 0 || strcmp(line, "FAN 2 0") == 0) {
        /* Antes: "rechazo fan auto" (409). Ahora una orden manual pasa el nodo a MANUAL. */
        const bool switched = enter_manual();
        const bool on = line[6] == '1';
        if (line[4] == '1') { man_fan_ = on; if (!on) man_heat_ = false; }   // sin FAN1 no hay HEAT
        else man_fan2_ = on;
        reply_set(reply, n, switched ? "fan ok (modo manual)" : "fan ok");
    } else if (strcmp(line, "HEAT 1") == 0 || strcmp(line, "HEAT 0") == 0) {
        const bool on = line[5] == '1';
        bool switched = false;
        if (on) switched = enter_manual();   // antes: "rechazo heat auto"
        man_heat_ = on;                      // HEAT 1 enciende también FAN1 (enclavamiento)
        reply_set(reply, n, switched ? "heat ok (modo manual)" : "heat ok");
    } else if (strcmp(line, "HEAT OFF") == 0) {
        heat_set_ = false; persist_dirty_ = true;
        reply_set(reply, n, "heat off");
    }
}

namespace {

constexpr int kAirHist = 80;
constexpr unsigned long kAirStepMs = 60000UL;
constexpr unsigned long kAirHourMinMs = 50UL * 60000UL;
constexpr unsigned long kAirHourMaxMs = 70UL * 60000UL;

float g_air_c[kAirHist];
unsigned long g_air_ms[kAirHist];
int g_air_i = 0;
int g_air_n = 0;
unsigned long g_air_last_ms = 0;

void air_note(float t_c, unsigned long now_ms) {
    if (g_air_n > 0 && now_ms - g_air_last_ms < kAirStepMs) return;
    g_air_c[g_air_i] = t_c;
    g_air_ms[g_air_i] = now_ms;
    g_air_i = (g_air_i + 1) % kAirHist;
    if (g_air_n < kAirHist) ++g_air_n;
    g_air_last_ms = now_ms;
}

bool air_hour(float *prev_c, unsigned long now_ms) {
    if (!prev_c) return false;
    bool found = false;
    float prev = 0.f;
    unsigned long best = 0xFFFFFFFFUL;
    for (int n = 0; n < g_air_n; ++n) {
        const int idx = (g_air_i - 1 - n + kAirHist * 2) % kAirHist;
        const unsigned long age = now_ms - g_air_ms[idx];
        if (age < kAirHourMinMs || age > kAirHourMaxMs) continue;
        const unsigned long dist = age > 3600000UL ? age - 3600000UL : 3600000UL - age;
        if (dist < best) { best = dist; prev = g_air_c[idx]; found = true; }
    }
    if (!found) return false;
    *prev_c = prev;
    return true;
}

}  // namespace

Outputs Controller::step(const AirSample &air, const Co2Sample &co2, const ExtSample &ext, unsigned long now) {
    Outputs o{};
    last_air_ = air;
    last_co2_ = co2;
    const bool air_bad = !air.valid || air.state == ModState::Error;
    const bool co2_on = co2.valid && co2.state == ModState::Ok && co2.ppm > kCo2FansAbovePpm;
    bool heat_want = false;

    /* El pronóstico se calcula también en MANUAL, pero no manda actuadores.
       t_hat_c es la MLP de la cápsula a +1 h. t_ext_prev_c sigue siendo el par exterior. */
    t_ext_ok_ = ext.fresh;
    t_ext_ = ext.fresh ? ext.t_ext_c : 0;
    t_ext_prev_ok_ = ext.valid;
    t_ext_prev_ = ext.valid ? ext.t_prev_c : 0;
    t_ext_hat_ok_ = false;
    t_hat_ok_ = false;
    t_hat_set_ok_ = false;
    if (!air_bad) air_note(air.temperature_c, now);
    float t_int_prev = 0.f;
    if (ext.valid && !air_bad && air_hour(&t_int_prev, now)) {
        t_hat_ = forecast_c(air.temperature_c, t_int_prev, ext.t_ext_c, ext.t_prev_c);
        t_hat_ok_ = true;
        t_hat_set_ = forecast_set_c(air.temperature_c, t_int_prev, ext.t_ext_c, ext.t_prev_c);
        t_hat_set_ok_ = true;
    }

    if (!auto_) {
        /* MANUAL (demostración): sin control automático. El pronóstico ya se calculó
           arriba solo para publicarlo. Sin CO2, sin histéresis y sin fail-safe de
           sensor. Solo FAN 1, FAN 2 y HEAT de la app. Únicas protecciones que se
           conservan (hardware): HEAT enciende FAN1 y va al 70 % de cada 10 s. */
        o.run = NodeRun::Run;
        heat_want = man_heat_;
        co2_demand_ = false;
        o.fan = man_fan_ || man_heat_;
        o.fan2 = man_fan2_;
    } else if (air_bad && out_.run == NodeRun::SelfTest && air.state != ModState::Error) {
        o.run = NodeRun::SelfTest;
        co2_demand_ = false;
        cool_demand_ = false;
    } else {
        o.run = air_bad ? NodeRun::FailSafe : NodeRun::Run;
        bool cool_want = false;
        if (track_ext_) {
            /* Seguir el exterior: no calentar. Ventilar hacia t_ext mientras
               t_int - t_ext esté por encima de kCoolStopDeltaC (histéresis
               de arranque kCoolMinDeltaC). Si t_ext no está fresca, fans off. */
            heat_want = false;
            if (!air_bad && o.run == NodeRun::Run && ext.fresh) {
                const float delta = air.temperature_c - ext.t_ext_c;
                if (cool_demand_) cool_want = (delta >= kCoolStopDeltaC);
                else cool_want = (delta >= kCoolMinDeltaC);
            }
        } else {
            /* El calefactor sigue al pronóstico, pero no enciende si el interior
               medido ya está en o sobre la consigna: t_hat suele quedar varios °C
               bajo t_int aunque el recinto esté caliente, y pelearía con el enfriamiento. */
            if (t_hat_ok_ && air.temperature_c < set_c_) {
                if (heat_demand_) heat_want = t_hat_ < set_c_;
                else heat_want = t_hat_ < set_c_ - kForecastHystC;
            }
            /* Enfriamiento con t_int medido (air.temperature_c), no con el pronóstico.
               Requiere t_ext fresca (< 3 min). */
            if (!air_bad && o.run == NodeRun::Run) {
                const float t_int = air.temperature_c;
                if (ext.fresh) {
                    if (cool_demand_) {
                        cool_want = (t_int > set_c_ + kCoolOffAboveSetC)
                                 && ((t_int - ext.t_ext_c) >= kCoolStopDeltaC);
                    } else {
                        cool_want = (t_int >= set_c_ + kCoolOnAboveSetC)
                                 && (ext.t_ext_c < t_int - kCoolMinDeltaC);
                    }
                }
            }
            /* Excluyentes. Si el interior medido ya pide enfriar, el calefactor no
               enciende. */
            if (cool_want) heat_want = false;
            else if (heat_want) cool_want = false;
        }
        cool_demand_ = cool_want;
        o.cool = cool_want;
        co2_demand_ = co2_on;
        o.fan = heat_want || co2_on || cool_want;
        o.fan2 = co2_on || cool_want;
    }
    /* Alto el 70 % de cada ventana de 10 s. No queda en HIGH continuo. */
    bool heat_gate = false;
    if (heat_want && o.fan && kHeatPwmMaxPct > 0 && kHeatPwmWindowMs > 0) {
        const unsigned long phase = now % kHeatPwmWindowMs;
        const unsigned long on_ms = (kHeatPwmWindowMs * static_cast<unsigned long>(kHeatPwmMaxPct)) / 100UL;
        heat_gate = phase < on_ms;
    }
    heat_demand_ = heat_want;
    o.heater = heat_gate;
    o.fan_demand = o.fan;
    o.heat_demand = heat_want;
    o.heat_pwm_pct = heat_want ? kHeatPwmMaxPct : 0;
    o.health = air_bad ? NodeHealth::Critico
             : (co2.valid && co2.state == ModState::Ok ? NodeHealth::Normal : NodeHealth::Degradado);
    out_ = o;
    return o;
}

void Controller::json_or_null(char *dst, size_t n, bool ok, float v) {
    if (!dst || !n) return;
    if (ok) snprintf(dst, n, "%.2f", static_cast<double>(v));
    else snprintf(dst, n, "null");
}

void Controller::status_json_ex(char *b, size_t n, bool with_extra) const {
    if (!b || !n) return;
    const Outputs &o = out_;
    char ext_json[16], prev_json[16], ext_hat_json[16], hat_json[16], set_hat_json[16];
    json_or_null(ext_json, sizeof ext_json, t_ext_ok_, t_ext_);
    json_or_null(prev_json, sizeof prev_json, t_ext_prev_ok_, t_ext_prev_);
    json_or_null(ext_hat_json, sizeof ext_hat_json, t_ext_hat_ok_, t_ext_hat_);
    json_or_null(hat_json, sizeof hat_json, t_hat_ok_, t_hat_);
    json_or_null(set_hat_json, sizeof set_hat_json, t_hat_set_ok_, t_hat_set_);
    if (with_extra) {
        snprintf(b, n,
                 "{\"node\":\"ambiental\",\"auto\":%d,\"fan\":%d,\"fan2\":%d,\"heater\":%d,\"cool\":%d,\"track_ext\":%d,"
                 "\"temp_c\":%.2f,\"hum_pct\":%.1f,\"air\":\"%s\",\"co2_ppm\":%d,\"co2\":\"%s\","
                 "\"t_ext_c\":%s,\"t_ext_prev_c\":%s,\"t_ext_hat_c\":%s,\"t_hat_c\":%s,\"t_hat_set_c\":%s,"
                 "\"set_c\":%.1f,\"hum_set\":%.1f,\"run\":\"%s\",\"health\":\"%s\"}",
                 auto_ ? 1 : 0, o.fan ? 1 : 0, o.fan2 ? 1 : 0, o.heater ? 1 : 0, o.cool ? 1 : 0, track_ext_ ? 1 : 0,
                 last_air_.valid ? static_cast<double>(last_air_.temperature_c) : -999.0,
                 last_air_.valid ? static_cast<double>(last_air_.humidity_pct) : -1.0, mod_name(last_air_.state),
                 last_co2_.valid ? static_cast<int>(last_co2_.ppm) : -1, mod_name(last_co2_.state),
                 ext_json, prev_json, ext_hat_json, hat_json, set_hat_json,
                 static_cast<double>(set_c_), static_cast<double>(hum_set_),
                 run_name(o.run), health_name(o.health));
    } else {
        snprintf(b, n,
                 "{\"node\":\"ambiental\",\"auto\":%d,\"fan\":%d,\"fan2\":%d,\"heater\":%d,"
                 "\"temp_c\":%.2f,\"hum_pct\":%.1f,\"air\":\"%s\",\"co2_ppm\":%d,\"co2\":\"%s\","
                 "\"t_ext_c\":%s,\"t_hat_c\":%s,\"set_c\":%.1f,\"hum_set\":%.1f,"
                 "\"run\":\"%s\",\"health\":\"%s\"}",
                 auto_ ? 1 : 0, o.fan ? 1 : 0, o.fan2 ? 1 : 0, o.heater ? 1 : 0,
                 last_air_.valid ? static_cast<double>(last_air_.temperature_c) : -999.0,
                 last_air_.valid ? static_cast<double>(last_air_.humidity_pct) : -1.0, mod_name(last_air_.state),
                 last_co2_.valid ? static_cast<int>(last_co2_.ppm) : -1, mod_name(last_co2_.state),
                 ext_json, hat_json, static_cast<double>(set_c_), static_cast<double>(hum_set_),
                 run_name(o.run), health_name(o.health));
    }
}

void Controller::status_json(char *b, size_t n) const { status_json_ex(b, n, true); }
void Controller::status_json_wire(char *b, size_t n) const { status_json_ex(b, n, false); }

void Controller::forecast_extra_json(char *b, size_t n) const {
    if (!b || !n) return;
    char prev_json[16], ext_hat_json[16], set_hat_json[16];
    json_or_null(prev_json, sizeof prev_json, t_ext_prev_ok_, t_ext_prev_);
    json_or_null(ext_hat_json, sizeof ext_hat_json, t_ext_hat_ok_, t_ext_hat_);
    json_or_null(set_hat_json, sizeof set_hat_json, t_hat_set_ok_, t_hat_set_);
    snprintf(b, n, "{\"t_ext_prev_c\":%s,\"t_ext_hat_c\":%s,\"t_hat_set_c\":%s,\"track_ext\":%d}",
             prev_json, ext_hat_json, set_hat_json, track_ext_ ? 1 : 0);
}

void Controller::csv_line(char *b, size_t n, unsigned long uptime_ms) const {
    if (!b || !n) return;
    char ti[16], te[16], tp[16], thx[16], th[16];
    json_or_null(ti, sizeof ti, last_air_.valid, last_air_.temperature_c);
    json_or_null(te, sizeof te, t_ext_ok_, t_ext_);
    json_or_null(tp, sizeof tp, t_ext_prev_ok_, t_ext_prev_);
    json_or_null(thx, sizeof thx, t_ext_hat_ok_, t_ext_hat_);
    json_or_null(th, sizeof th, t_hat_ok_, t_hat_);
    snprintf(b, n, "csv,%lu,%s,%s,%s,%s,%s,%d",
             uptime_ms, ti, te, tp, thx, th, auto_ ? 1 : 0);
}

}  // namespace env
