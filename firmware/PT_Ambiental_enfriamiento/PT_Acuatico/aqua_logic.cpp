#include "aqua_logic.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace aqua {

void A02Parser::feed(uint8_t byte, unsigned long now_ms) {
    if (n_ == 0 && byte != 0xFF) return;
    frame_[n_++] = byte;
    if (n_ < 4) return;
    n_ = 0;
    const uint8_t expect = static_cast<uint8_t>((0xFFu + frame_[1] + frame_[2]) & 0xFFu);
    if (frame_[3] != expect) return;
    mm_ = (static_cast<int>(frame_[1]) << 8) | frame_[2];
    seen_ = true;
    if (mm_ < kBlindMm) {           // zona ciega (incluye 0): error, no refresca ok_ms_
        valid_ = false; state_ = ModState::Error; return;
    }
    valid_ = true;
    state_ = ModState::Ok;
    seen_ = true;
    ok_ms_ = now_ms;
}

void A02Parser::age(unsigned long now_ms) {
    if (!seen_ || (now_ms - ok_ms_) > kLevelTimeoutMs) {
        valid_ = false;
        state_ = seen_ ? ModState::Error : ModState::Offline;
        mm_ = 0;
    }
}

uint8_t dallas_crc(const uint8_t *data, int length) {
    uint8_t crc = 0;
    for (int i = 0; i < length; ++i) {
        uint8_t in = data[i];
        for (int bit = 0; bit < 8; ++bit) {
            const uint8_t mix = (crc ^ in) & 0x01;
            crc >>= 1;
            if (mix) crc ^= 0x8C;
            in >>= 1;
        }
    }
    return crc;
}

bool ds18_decode(const uint8_t pad[9], float *celsius) {
    if (dallas_crc(pad, 8) != pad[8]) return false;
    const int16_t raw = static_cast<int16_t>(pad[0] | (pad[1] << 8));
    const float c = static_cast<float>(raw) / 16.0f;
    if (c < -55.0f || c > 125.0f) return false;
    *celsius = c;
    return true;
}

namespace {
bool parse_int(const char *text, int *out) {
    char *end = nullptr;
    const long v = strtol(text, &end, 10);
    if (end == text || *end != '\0') return false;
    *out = static_cast<int>(v);
    return true;
}
bool level_span_ok(int high_mm, int low_mm) {
    return high_mm > low_mm && low_mm > 0 && high_mm <= 10000;
}
void reply_set(char *r, size_t n, const char *s) { if (r && n) { strncpy(r, s, n - 1); r[n - 1] = '\0'; } }
void json_word(char *dst, size_t n, const char *word) {
    if (!dst || !n) return;
    if (word) snprintf(dst, n, "\"%s\"", word);
    else snprintf(dst, n, "null");
}
enum class TurbBand { Ninguna, Limpia, Media, Turbia };
/* ≤764 es turbia, incluidas 0–49 cuentas. Sin lectura no se inventa banda. */
TurbBand turb_band_of(bool read, int counts) {
    if (!read) return TurbBand::Ninguna;
    if (counts >= kTurbLimpiaMin) return TurbBand::Limpia;
    if (counts >= kTurbMediaMin) return TurbBand::Media;
    return TurbBand::Turbia;
}
}  // namespace

const char *cycle_name(Cycle c) {
    switch (c) {
        case Cycle::Idle: return "IDLE";
        case Cycle::Filtering: return "FILTERING";
        case Cycle::Draining: return "DRAINING";
        case Cycle::Refilling: return "REFILLING";
    }
    return "?";
}

/* Nivel y turbidez salen del banco. Limpia no bombea; media y turbia filtran.
   El agua pide filtro bajo 24 °C o sobre 26 °C. SET TEMP no corre esa banda.
   Turbia pasa a vaciado si se sostiene y en 10 min no sale de turbia.
   Con el estanque en vacío (≥ kLevelEmptyMm, 99 mm) primero se llena; el filtro espera.
   El vaciado sigue hasta ≥ kLevelEmptyMm y el relleno hasta lleno (kLevelFullMm, 45 mm):
   el tope de 10 min no los corta. */
Controller::Controller()
    : manual_{}, valve_manual_(false), fill_pump_(1), filter_pump_(0), drain_pump_(2),
      level_set_(true), fill_above_mm_(kLevelEmptyMm), fill_below_mm_(kLevelFullMm), filling_(false),
      turb_mild_(kTurbCleanCounts), turb_high_(0), filter_ms_(300000UL), drain_empty_mm_(kLevelEmptyMm),
      cycle_max_ms_(600000UL), cycle_(Cycle::Idle), cycle_t0_(0), cycle_fault_(false),
      turb_level_(0), turb_since_(0), turb_tracking_(false), out_{} {
    out_.run = NodeRun::SelfTest;   // todo OFF hasta la primera lectura válida
    out_.health = NodeHealth::Critico;
}

bool Controller::take_humid_dirty() {
    const bool d = humid_dirty_;
    humid_dirty_ = false;
    return d;
}

bool Controller::role_set(int which, int idx) {
    int *r[3] = {&fill_pump_, &filter_pump_, &drain_pump_};
    for (int k = 0; k < 3; ++k)            // roles siempre distintos: si choca, se intercambian
        if (k != which && *r[k] == idx) *r[k] = *r[which];
    *r[which] = idx;
    return true;
}

/* Paso a MANUAL. true solo si venía de automático: se aborta el ciclo y se apaga todo. */
bool Controller::enter_manual() {
    if (!auto_) return false;
    auto_ = false;
    cycle_ = Cycle::Idle; filling_ = false; turb_tracking_ = false; turb_wait_ = false;
    for (bool &m : manual_) m = false;
    valve_manual_ = false;
    humid_manual_ = false;
    return true;
}

void Controller::on_line(const char *line, char *reply, size_t n) {
    reply_set(reply, n, "");
    const char *roles[3] = {"ROLE FILL ", "ROLE FILTER ", "ROLE DRAIN "};
    for (int k = 0; k < 3; ++k) {
        const size_t L = strlen(roles[k]);
        if (strncmp(line, roles[k], L) == 0) {
            int idx = 0;
            if (cycle_ != Cycle::Idle || !parse_int(line + L, &idx) || idx < 1 || idx > 3 || !role_set(k, idx - 1)) {
                reply_set(reply, n, "rechazo role"); return;
            }
            reply_set(reply, n, "role ok"); return;
        }
    }
    if (strncmp(line, "SET LEVEL ", 10) == 0) {
        int hi = 0, lo = 0;
        if (sscanf(line + 10, "%d %d", &hi, &lo) != 2 || !level_span_ok(hi, lo) || lo < kBlindMm || hi > drain_empty_mm_) { reply_set(reply, n, "rechazo level"); return; }
        fill_above_mm_ = hi; fill_below_mm_ = lo; level_set_ = true;
        reply_set(reply, n, "level ok");
    } else if (strncmp(line, "SET TURB ", 9) == 0) {
        int mild = 0, high = 0;
        if (sscanf(line + 9, "%d %d", &mild, &high) != 2 || !(high < mild) || high <= kTurbMinValid || mild > 4095) { reply_set(reply, n, "rechazo turb"); return; }
        turb_mild_ = mild; turb_high_ = high; turb_tracking_ = false; turb_bands_set_ = true;
        reply_set(reply, n, "turb ok");
    } else if (strncmp(line, "SET FILTER ", 11) == 0) {
        int s = 0;
        if (!parse_int(line + 11, &s) || s < 1 || s > 86400) { reply_set(reply, n, "rechazo filter"); return; }
        filter_ms_ = static_cast<unsigned long>(s) * 1000UL;
        reply_set(reply, n, "filter ok");
    } else if (strncmp(line, "SET DRAIN ", 10) == 0) {
        int mm = 0, s = static_cast<int>(cycle_max_ms_ / 1000UL);
        const int got = sscanf(line + 10, "%d %d", &mm, &s);
        if (got < 1 || mm > 10000 || mm <= kBlindMm || (level_set_ && mm < fill_above_mm_) || s < 1 || s > 86400) { reply_set(reply, n, "rechazo drain"); return; }
        drain_empty_mm_ = mm; cycle_max_ms_ = static_cast<unsigned long>(s) * 1000UL;
        reply_set(reply, n, "drain ok");
    } else if (strncmp(line, "SET TEMP ", 9) == 0) {
        float c = 0;
        if (sscanf(line + 9, "%f", &c) != 1 || c < 10.0f || c > 40.0f) { reply_set(reply, n, "rechazo temp"); return; }
        set_c_ = c;   // se guarda; la banda del agua sigue fija en 24–26
        reply_set(reply, n, "temp ok");
    } else if (strcmp(line, "AUTO 0") == 0) {
        /* MODO MANUAL: ciclo abortado y todo apagado. Idempotente: un AUTO 0 repetido
           (la app y la sincronización lo mandan) no apaga lo que ya se encendió a mano. */
        enter_manual();
        reply_set(reply, n, "auto ok 0");
    } else if (strcmp(line, "AUTO 1") == 0) {
        if (!auto_) {
            auto_ = true;            // vuelve el ciclo automático; se borran mandos manuales
            for (bool &m : manual_) m = false;
            valve_manual_ = false;
            humid_manual_ = false;
        }
        reply_set(reply, n, "auto ok 1");
    } else if (strcmp(line, "STATUS") == 0) {
        status_json(reply, n);
    } else if (strcmp(line, "CLEAR") == 0) {
        cycle_fault_ = false;
        reply_set(reply, n, "clear ok");
    } else if (strncmp(line, "PUMP ", 5) == 0) {
        int idx = 0, on = 0;
        if (sscanf(line + 5, "%d %d", &idx, &on) != 2 || idx < 1 || idx > 3 || (on != 0 && on != 1)) { reply_set(reply, n, "rechazo pump"); return; }
        /* Antes: "rechazo pump auto". Ahora una orden manual pasa a MANUAL. */
        const bool switched = enter_manual();
        /* Manual de banco: el GPIO sigue la orden aunque no haya A02 ni DS18.
           Si otra bomba estaba pedida, se apaga. Nunca quedan dos. */
        if (on == 1) {
            for (int i = 0; i < kPumpCount; ++i) if (i != idx - 1) manual_[i] = false;
        }
        manual_[idx - 1] = on == 1;
        reply_set(reply, n, switched ? "pump ok (modo manual)" : "pump ok");
    } else if (strncmp(line, "VALVE ", 6) == 0) {
        valve_manual_ = false;       // banco: electroválvula descartada
        reply_set(reply, n, "rechazo valve");
    } else if (strcmp(line, "HUMID 0") == 0 || strcmp(line, "HUMID 1") == 0) {
        const bool switched = enter_manual();   // antes: "rechazo humid auto"
        humid_manual_ = line[6] == '1';
        reply_set(reply, n, switched ? "humid ok (modo manual)" : "humid ok");
    } else if (strncmp(line, "HUMIDEN ", 8) == 0) {
        /* Habilita el humidificador en automático y en manual. No es el botón HUMID. */
        if ((line[8] != '0' && line[8] != '1') || line[9] != '\0') {
            reply_set(reply, n, "rechazo humiden");
            return;
        }
        const bool on = line[8] == '1';
        if (humid_en_ != on) {
            humid_en_ = on;
            humid_dirty_ = true;
        }
        reply_set(reply, n, on ? "humiden ok 1" : "humiden ok 0");
    }
}

Outputs Controller::step(const Inputs &in) {
    Outputs o{};
    last_in_ = in;
    const unsigned long now = in.now_ms;
    /* Bajo 30 mm no es nivel. Sin nivel válido el automático no mueve bombas.
       Si cae el DS18 y el nivel sigue válido, el nivel manda llenado y vaciado. */
    const bool level_ok = in.level_valid && in.level_state == ModState::Ok && in.level_mm >= kBlindMm;
    const bool level_bad = !level_ok;
    const bool temp_bad = !in.temp_valid || in.temp_state == ModState::Error;
    const bool turb_read = in.turb_state == ModState::Ok && in.turb_counts >= 0;
    const TurbBand band = turb_band_of(turb_read, in.turb_counts);
    /* Un analogRead no enciende la bomba. Media y limpia no comparten marca:
       si compartieran, cruzar 1415 no reinicia el tiempo y el filtro pulsa cada tick. */
    bool media_hold = false;
    bool turbia_hold = false;
    bool not_turbia_hold = false;
    if (band == TurbBand::Ninguna) {
        turb_tracking_ = false;
    } else {
        const int flag = band == TurbBand::Turbia ? 2 : (band == TurbBand::Media ? 1 : 0);
        if (!turb_tracking_ || turb_level_ != flag) {
            turb_tracking_ = true;
            turb_level_ = flag;
            turb_since_ = now;
        }
        if (now - turb_since_ >= kTurbPersistMs) {
            turbia_hold = flag == 2;
            media_hold = flag == 1;
            not_turbia_hold = flag != 2;
        }
    }
    const float cota = (in.amb_hum_set >= 0.0f && in.amb_hum_set <= 100.0f)
        ? in.amb_hum_set : kHumOnBelowPct;
    const bool hum_low = in.amb_hum_valid && in.amb_hum_pct < cota;

    if (!auto_) {
        /* MANUAL (demostración): sin ciclo, sin turbidez, sin nivel, sin temperatura y sin
           fail-safe de sensor. GPIO 25/26/27 siguen a PUMP; única protección que queda:
           nunca dos bombas a la vez. El humidificador sigue a HUMID. */
        o.run = NodeRun::Run;
        filling_ = false;
        cycle_ = Cycle::Idle;
        turb_wait_ = false;
        int count = 0;
        for (int i = 0; i < kPumpCount; ++i) {
            if (manual_[i] && count < kMaxPumpsOn) {
                o.pump[i] = true;
                ++count;
            }
        }
        /* GPIO 14 en manual sigue directo a HUMID 0/1: sin cota de humedad ni HUMIDEN
           (esos dos son del automático). */
        (void)hum_low;
        o.valve = humid_manual_;
        o.filling = false;
        o.cycle = Cycle::Idle;
        o.cycle_fault = cycle_fault_;
        o.health = (level_bad || temp_bad || cycle_fault_) ? NodeHealth::Critico
                 : (turb_read ? NodeHealth::Normal : NodeHealth::Degradado);
        out_ = o;
        return o;
    }

    if (level_bad) {
        o.run = (out_.run == NodeRun::SelfTest && in.level_state != ModState::Error)
                ? NodeRun::SelfTest : NodeRun::FailSafe;
        filling_ = false;
        cycle_ = Cycle::Idle;            // sin nivel el ciclo se aborta; las bombas quedan apagadas
        turb_wait_ = false;
        empty_on_ = false;               // una caída del nivel no deja el llenado armado
        cota_on_ = false;
        valve_reset();
        if (o.run == NodeRun::FailSafe) {
            for (bool &m : manual_) m = false;
            valve_manual_ = false;       // no reabrir al recuperar sin comando nuevo
            /* AUTO 0/1 no se reescribe en la falla. Si cada tick lo devolviera a 1,
               el tablero no podría apagar el control automático. */
        }
    } else if (cycle_fault_) {
        o.run = NodeRun::FailSafe;
        filling_ = false; cycle_ = Cycle::Idle; turb_wait_ = false;
        empty_on_ = false;
        cota_on_ = false;
        for (bool &m : manual_) m = false;
        valve_manual_ = false;
        valve_reset();
    } else {
        o.run = NodeRun::Run;
        bool any_manual = manual_[0] || manual_[1] || manual_[2];
        /* Sin temperatura válida no se pide filtro por temperatura. Un sample no alcanza:
           la bomba queda en LOW hasta que la lectura se sostiene, o hasta un PUMP manual. */
        const bool temp_out = in.temp_valid &&
            (in.temp_c < kWaterColdBelowC || in.temp_c > kWaterHotAboveC);
        if (!temp_out) temp_out_on_ = false;
        else if (!temp_out_on_) { temp_out_on_ = true; temp_out_since_ = now; }
        const bool temp_hold = temp_out_on_ && (now - temp_out_since_) >= kTurbPersistMs;
        const bool want_filter = media_hold || turbia_hold || temp_hold;
        const bool empty = in.level_mm >= kLevelEmptyMm;
        if (!empty) empty_on_ = false;
        else if (!empty_on_) { empty_on_ = true; empty_since_ = now; }
        const bool empty_hold = empty_on_ && (now - empty_since_) >= kTurbPersistMs;
        const bool sobre_cota = level_set_ && in.level_mm >= fill_above_mm_;
        if (!sobre_cota) cota_on_ = false;
        else if (!cota_on_) { cota_on_ = true; cota_since_ = now; }
        const bool cota_hold = cota_on_ && (now - cota_since_) >= kTurbPersistMs;
        switch (cycle_) {
            case Cycle::Idle:
                if (!auto_) { filling_ = false; break; }
                if (filling_) {          // el relleno se completa antes de otra bomba
                    if (in.level_mm <= fill_below_mm_) filling_ = false;
                } else if (!any_manual && empty_hold && (want_filter || sobre_cota)) {
                    filling_ = true; valve_manual_ = false;   // vacío sostenido: primero llena; el filtro espera
                } else if (!any_manual && want_filter) {
                    cycle_ = Cycle::Filtering; cycle_t0_ = now; valve_manual_ = false;
                    if (turb_wait_) turb_wait_t0_ = now;     // el tiempo en vacío no cuenta como filtrado
                } else if (!any_manual && cota_hold) {
                    filling_ = true; valve_manual_ = false;
                }
                if (!level_set_ && !want_filter) filling_ = false;
                break;
            case Cycle::Filtering:
                if (empty_hold) {
                    cycle_ = Cycle::Idle; filling_ = true; valve_manual_ = false;
                    break;
                }
                /* Un sample no empieza ni borra los 10 min: hace falta kTurbPersistMs. */
                if (turbia_hold) {
                    if (!turb_wait_) { turb_wait_ = true; turb_wait_t0_ = now; }
                } else if (not_turbia_hold) {
                    turb_wait_ = false;
                }
                if (turb_wait_ && now - turb_wait_t0_ >= kTurbMediaWaitMs) {
                    cycle_ = Cycle::Draining; cycle_t0_ = now; turb_wait_ = false; valve_manual_ = false;
                } else if (!(want_filter || turb_wait_)) {
                    cycle_ = Cycle::Idle; turb_wait_ = false;
                }
                break;
            case Cycle::Draining:
                /* Sigue hasta la cota de vacío sostenida. cycle_max_ms_ no lo corta.
                   Una trama suelta no pasa a relleno: eso encendería el llenado y pulsarían las dos. */
                if (empty_hold) { cycle_ = Cycle::Refilling; cycle_t0_ = now; }
                break;
            case Cycle::Refilling:
                /* Sigue hasta lleno. cycle_max_ms_ no lo corta. */
                if (in.level_mm <= fill_below_mm_) cycle_ = Cycle::Idle;
                break;
        }
        if (o.run == NodeRun::Run) {
            int active = -1;
            if (cycle_ == Cycle::Filtering) active = filter_pump_;
            else if (cycle_ == Cycle::Draining) active = drain_pump_;
            else if (cycle_ == Cycle::Refilling || filling_) active = fill_pump_;
            /* Secuencia válvula/bomba de llenado: abrir -> (lead) -> bomba ON;
               bomba OFF -> (lag) -> cerrar. */
            const bool fill_req = (active >= 0 && active == fill_pump_ && cycle_ != Cycle::Filtering && cycle_ != Cycle::Draining) ||
                                  (active < 0 && manual_[fill_pump_]);   // manual: la válvula sigue a la bomba de llenado
            bool valve_auto = false, fill_hold = false;
            if (fill_req) {
                if (!fill_req_prev_) fill_req_t0_ = now;
                valve_lag_ = false;
                valve_auto = true;
                fill_hold = (now - fill_req_t0_) < kValveLeadMs;
            } else {
                if (fill_req_prev_) { valve_lag_ = true; valve_lag_t0_ = now; }
                if (valve_lag_ && (now - valve_lag_t0_) >= kValveLagMs) valve_lag_ = false;
                if (cycle_ == Cycle::Filtering || cycle_ == Cycle::Draining) valve_lag_ = false;  // cerrada al instante
                valve_auto = valve_lag_;
            }
            fill_req_prev_ = fill_req;
            for (int i = 0; i < kPumpCount; ++i) o.pump[i] = (active >= 0) ? (i == active && !fill_hold) : (manual_[i] && !(i == fill_pump_ && fill_hold));
            int count = 0;   // red de seguridad: máximo kMaxPumpsOn
            for (int i = 0; i < kPumpCount; ++i) { if (o.pump[i]) { if (count >= kMaxPumpsOn) o.pump[i] = false; else ++count; } }
            const bool manual_ok = cycle_ == Cycle::Idle && !filling_;
            if (!manual_ok) valve_manual_ = false;
            o.valve = valve_auto || valve_manual_;
        }
    }
    o.filling = filling_ || cycle_ == Cycle::Refilling;
    o.cycle = cycle_;
    o.cycle_fault = cycle_fault_;
    o.health = (level_bad || cycle_fault_) ? NodeHealth::Critico
             : ((temp_bad || !turb_read) ? NodeHealth::Degradado : NodeHealth::Normal);
    /* GPIO 14: apagado del todo si HUMIDEN está en 0. Si está en 1, solo con humedad válida bajo hum_set. */
    o.valve = humid_en_ && hum_low;
    out_ = o;
    return o;
}

void Controller::status_json(char *b, size_t n) const {
    if (!b || !n) return;
    const Outputs &o = out_;
    const Inputs &i = last_in_;
    const bool level_ok = i.level_valid && i.level_state == ModState::Ok && i.level_mm >= kBlindMm;
    const char *level_band = !level_ok ? nullptr
        : (i.level_mm <= kLevelFullMm ? "lleno" : (i.level_mm >= kLevelEmptyMm ? "vacio" : "medio"));
    const char *temp_band = !i.temp_valid ? nullptr
        : (i.temp_c < kWaterColdBelowC ? "fria" : (i.temp_c > kWaterHotAboveC ? "caliente" : "adecuada"));
    const bool turb_read = i.turb_state == ModState::Ok && i.turb_counts >= 0;
    const char *turb_band = nullptr;
    if (turb_read) {
        turb_band = i.turb_counts >= kTurbLimpiaMin ? "limpia"
            : (i.turb_counts >= kTurbMediaMin ? "media" : "turbia");
    }
    char level_json[16], temp_json[16], turb_json[16], pct_json[16];
    json_word(level_json, sizeof level_json, level_band);
    json_word(temp_json, sizeof temp_json, temp_band);
    json_word(turb_json, sizeof turb_json, turb_band);
    if (level_ok) snprintf(pct_json, sizeof pct_json, "%d", level_percent(i.level_mm));
    else snprintf(pct_json, sizeof pct_json, "null");
    snprintf(b, n,
             "{\"node\":\"acuatico\",\"auto\":%d,\"cycle\":\"%s\",\"cycle_fault\":%d,\"filling\":%d,"
             "\"pumps\":[%d,%d,%d],\"valve\":%d,\"roles\":{\"fill\":%d,\"filter\":%d,\"drain\":%d},"
             "\"level_mm\":%d,\"level_pct\":%s,\"level\":\"%s\",\"level_band\":%s,\"temp_c\":%.2f,\"temp\":\"%s\",\"temp_band\":%s,"
             "\"turb_counts\":%d,\"turb_band\":%s,\"run\":\"%s\",\"health\":\"%s\",\"level_set\":%d,\"set_c\":%.1f,\"humid_en\":%d}",
             auto_ ? 1 : 0, cycle_name(o.cycle), o.cycle_fault ? 1 : 0, o.filling ? 1 : 0,
             o.pump[0] ? 1 : 0, o.pump[1] ? 1 : 0, o.pump[2] ? 1 : 0, o.valve ? 1 : 0,
             fill_pump_ + 1, filter_pump_ + 1, drain_pump_ + 1,
             level_ok ? i.level_mm : -1, pct_json, mod_name(i.level_state), level_json,
             i.temp_valid ? static_cast<double>(i.temp_c) : -999.0, mod_name(i.temp_state), temp_json,
             i.turb_counts, turb_json, run_name(o.run), health_name(o.health), level_set_ ? 1 : 0,
             static_cast<double>(set_c_), humid_en_ ? 1 : 0);
}

}  // namespace aqua
