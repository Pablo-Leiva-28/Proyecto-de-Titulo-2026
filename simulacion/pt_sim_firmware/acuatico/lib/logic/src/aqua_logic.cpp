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

/* Valores por defecto: TODOS PENDIENTE_VERIFICACION (marcadores de posición). */
Controller::Controller()
    : manual_{}, valve_manual_(false), fill_pump_(0), filter_pump_(1), drain_pump_(2),
      level_set_(false), fill_above_mm_(0), fill_below_mm_(0), filling_(false),
      turb_mild_(3000), turb_high_(2000), filter_ms_(300000UL), drain_empty_mm_(400),
      cycle_max_ms_(600000UL), cycle_(Cycle::Idle), cycle_t0_(0), cycle_fault_(false),
      turb_level_(0), turb_since_(0), turb_tracking_(false), out_{} {
    out_.run = NodeRun::SelfTest;   // todo OFF hasta la primera lectura válida
    out_.health = NodeHealth::Critico;
}

bool Controller::role_set(int which, int idx) {
    int *r[3] = {&fill_pump_, &filter_pump_, &drain_pump_};
    for (int k = 0; k < 3; ++k)            // roles siempre distintos: si choca, se intercambian
        if (k != which && *r[k] == idx) *r[k] = *r[which];
    *r[which] = idx;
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
        if (sscanf(line + 10, "%d %d", &hi, &lo) != 2 || !level_span_ok(hi, lo) || lo < kBlindMm || hi >= drain_empty_mm_) { reply_set(reply, n, "rechazo level"); return; }
        fill_above_mm_ = hi; fill_below_mm_ = lo; level_set_ = true;
        reply_set(reply, n, "level ok");
    } else if (strncmp(line, "SET TURB ", 9) == 0) {
        int mild = 0, high = 0;
        if (sscanf(line + 9, "%d %d", &mild, &high) != 2 || !(high < mild) || high <= kTurbMinValid || mild > 4095) { reply_set(reply, n, "rechazo turb"); return; }
        turb_mild_ = mild; turb_high_ = high; turb_tracking_ = false;
        reply_set(reply, n, "turb ok");
    } else if (strncmp(line, "SET FILTER ", 11) == 0) {
        int s = 0;
        if (!parse_int(line + 11, &s) || s < 1 || s > 86400) { reply_set(reply, n, "rechazo filter"); return; }
        filter_ms_ = static_cast<unsigned long>(s) * 1000UL;
        reply_set(reply, n, "filter ok");
    } else if (strncmp(line, "SET DRAIN ", 10) == 0) {
        int mm = 0, s = static_cast<int>(cycle_max_ms_ / 1000UL);
        const int got = sscanf(line + 10, "%d %d", &mm, &s);
        if (got < 1 || mm > 10000 || mm <= kBlindMm || (level_set_ && mm <= fill_above_mm_) || s < 1 || s > 86400) { reply_set(reply, n, "rechazo drain"); return; }
        drain_empty_mm_ = mm; cycle_max_ms_ = static_cast<unsigned long>(s) * 1000UL;
        reply_set(reply, n, "drain ok");
    } else if (strcmp(line, "CLEAR") == 0) {
        cycle_fault_ = false;
        reply_set(reply, n, "clear ok");
    } else if (strncmp(line, "PUMP ", 5) == 0) {
        int idx = 0, on = 0;
        if (sscanf(line + 5, "%d %d", &idx, &on) != 2 || idx < 1 || idx > 3 || (on != 0 && on != 1)) { reply_set(reply, n, "rechazo pump"); return; }
        if (on == 1) {
            bool other = false;
            for (int i = 0; i < kPumpCount; ++i) if (i != idx - 1 && (manual_[i] || out_.pump[i])) other = true;
            if (cycle_ != Cycle::Idle || filling_ || other) { reply_set(reply, n, "rechazo pump ocupado"); return; }
        }
        manual_[idx - 1] = on == 1;
        reply_set(reply, n, "pump ok");
    } else if (strncmp(line, "VALVE ", 6) == 0) {
        int on = 0;
        if (!parse_int(line + 6, &on) || (on != 0 && on != 1)) { reply_set(reply, n, "rechazo valve"); return; }
        valve_manual_ = on == 1;
    }
}

Outputs Controller::step(const Inputs &in) {
    Outputs o{};
    const unsigned long now = in.now_ms;
    const bool critical = in.level_state == ModState::Error || in.temp_state == ModState::Error ||
                          !in.level_valid || !in.temp_valid;
    const bool turb_ok = in.turb_state == ModState::Ok && in.turb_counts >= kTurbMinValid;
    // Persistencia de turbidez (antirruido)
    int lvl = !turb_ok ? -1 : (in.turb_counts <= turb_high_ ? 2 : (in.turb_counts <= turb_mild_ ? 1 : 0));
    if (lvl != turb_level_ || !turb_tracking_) { turb_level_ = lvl; turb_since_ = now; turb_tracking_ = true; }
    const bool persisted = (now - turb_since_) >= kTurbPersistMs;

    if (critical) {
        o.run = (out_.run == NodeRun::SelfTest && in.level_state != ModState::Error &&
                 in.temp_state != ModState::Error) ? NodeRun::SelfTest : NodeRun::FailSafe;
        filling_ = false;
        cycle_ = Cycle::Idle;            // ciclo abortado; al recuperarse parte desde IDLE
        if (o.run == NodeRun::FailSafe) for (bool &m : manual_) m = false;  // manuales anulados
    } else if (cycle_fault_) {
        o.run = NodeRun::FailSafe;       // timeout de ciclo: todo apagado hasta CLEAR
        filling_ = false; cycle_ = Cycle::Idle;
        for (bool &m : manual_) m = false;
    } else {
        o.run = NodeRun::Run;
        bool any_manual = manual_[0] || manual_[1] || manual_[2];
        switch (cycle_) {
            case Cycle::Idle:
                if (filling_) {          // relleno normal: se completa antes de otra cosa
                    if (in.level_mm <= fill_below_mm_) filling_ = false;
                } else if (!any_manual && persisted && lvl == 2 && level_set_) {
                    cycle_ = Cycle::Draining; cycle_t0_ = now;
                } else if (!any_manual && persisted && lvl == 1) {
                    cycle_ = Cycle::Filtering; cycle_t0_ = now;
                } else if (!any_manual && level_set_ && in.level_mm >= fill_above_mm_) {
                    filling_ = true;
                }
                if (!level_set_) filling_ = false;
                break;
            case Cycle::Filtering:
                if (now - cycle_t0_ >= filter_ms_) {   // completa aunque se aclare
                    if (turb_ok && in.turb_counts <= turb_high_ && level_set_) { cycle_ = Cycle::Draining; cycle_t0_ = now; }
                    else { cycle_ = Cycle::Idle; turb_tracking_ = false; }
                }
                break;
            case Cycle::Draining:
                if (in.level_mm >= drain_empty_mm_) { cycle_ = Cycle::Refilling; cycle_t0_ = now; }
                else if (now - cycle_t0_ >= cycle_max_ms_) { cycle_fault_ = true; cycle_ = Cycle::Idle; o.run = NodeRun::FailSafe; }
                break;
            case Cycle::Refilling:
                if (in.level_mm <= fill_below_mm_) { cycle_ = Cycle::Idle; turb_tracking_ = false; }
                else if (now - cycle_t0_ >= cycle_max_ms_) { cycle_fault_ = true; cycle_ = Cycle::Idle; o.run = NodeRun::FailSafe; }
                break;
        }
        if (o.run == NodeRun::Run) {
            int active = -1;
            if (cycle_ == Cycle::Filtering) active = filter_pump_;
            else if (cycle_ == Cycle::Draining) active = drain_pump_;
            else if (cycle_ == Cycle::Refilling || filling_) active = fill_pump_;
            for (int i = 0; i < kPumpCount; ++i) o.pump[i] = (active >= 0) ? (i == active) : manual_[i];
            int count = 0;   // red de seguridad: máximo kMaxPumpsOn
            for (int i = 0; i < kPumpCount; ++i) { if (o.pump[i]) { if (count >= kMaxPumpsOn) o.pump[i] = false; else ++count; } }
            o.valve = valve_manual_;
        }
    }
    o.filling = filling_ || cycle_ == Cycle::Refilling;
    o.cycle = cycle_;
    o.cycle_fault = cycle_fault_;
    o.health = (critical || cycle_fault_) ? NodeHealth::Critico
             : (turb_ok ? NodeHealth::Normal : NodeHealth::Degradado);
    out_ = o;
    return o;
}

}  // namespace aqua
