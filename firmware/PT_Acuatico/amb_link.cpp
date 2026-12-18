#include "amb_link.h"
#include <stdio.h>
#include <string.h>

namespace aqua {

bool AmbCache::store(const char *json, unsigned long now_ms) {
    if (!json) return false;
    static const char kHead[] = "{\"node\":\"ambiental\"";
    const size_t len = strlen(json);
    if (len < sizeof(kHead) || len >= kAmbMaxJson - 1) return false;
    if (strncmp(json, kHead, sizeof(kHead) - 1) != 0 || json[len - 1] != '}') return false;
    for (size_t i = 0; i < len; ++i) if (static_cast<unsigned char>(json[i]) < 0x20) return false;
    memcpy(last_, json, len + 1);
    rx_ms_ = static_cast<uint32_t>(now_ms);
    has_ = true;
    apply_pending_forecast();
    return true;
}

namespace {
/* Inserta o reemplaza "key":valor (valor ya escrito, p.ej. 12.34 o null) antes del } final. */
bool json_put_field(char *json, size_t cap, const char *key, const char *val) {
    if (!json || !key || !val || cap < 8) return false;
    const size_t len = strlen(json);
    if (len < 2 || json[len - 1] != '}') return false;
    const size_t klen = strlen(key);
    char *p = strstr(json, key);
    if (p) {
        char *vs = p + klen;
        while (*vs == ' ') ++vs;
        char *ve = vs;
        if (*ve == '-' || (*ve >= '0' && *ve <= '9')) {
            if (*ve == '-') ++ve;
            while (*ve >= '0' && *ve <= '9') ++ve;
            if (*ve == '.') { ++ve; while (*ve >= '0' && *ve <= '9') ++ve; }
        } else if (strncmp(ve, "null", 4) == 0) ve += 4;
        else return false;
        const size_t oldn = static_cast<size_t>(ve - vs);
        const size_t newn = strlen(val);
        const size_t tail = strlen(ve);
        if (len - oldn + newn + 1 > cap) return false;
        if (newn != oldn) memmove(vs + newn, ve, tail + 1);
        memcpy(vs, val, newn);
        return true;
    }
    const size_t add = 1 + klen + strlen(val);  // ,keyval
    if (len + add + 1 > cap) return false;
    json[len - 1] = ',';
    snprintf(json + len, cap - len, "%s%s}", key, val);
    return json[strlen(json) - 1] == '}';
}

bool json_take_val(const char *src, const char *key, char *dst, size_t n) {
    if (!src || !key || !dst || !n) return false;
    const char *p = strstr(src, key);
    if (!p) return false;
    p += strlen(key);
    while (*p == ' ') ++p;
    if (strncmp(p, "null", 4) == 0) { snprintf(dst, n, "null"); return true; }
    size_t i = 0;
    if (*p == '-' || (*p >= '0' && *p <= '9')) {
        if (*p == '-' && i + 1 < n) dst[i++] = *p++;
        while ((*p >= '0' && *p <= '9') || *p == '.') {
            if (i + 1 < n) dst[i++] = *p++;
            else break;
        }
        dst[i] = 0;
        return i > 0;
    }
    return false;
}
}  // namespace

void AmbCache::apply_pending_forecast() {
    if (!has_ || pending_fc_[0] == 0) return;
    char prevv[16], hatv[16], setv[16], trackv[8];
    const bool got_p = json_take_val(pending_fc_, "\"t_ext_prev_c\":", prevv, sizeof prevv);
    const bool got_h = json_take_val(pending_fc_, "\"t_ext_hat_c\":", hatv, sizeof hatv);
    const bool got_s = json_take_val(pending_fc_, "\"t_hat_set_c\":", setv, sizeof setv);
    const bool got_t = json_take_val(pending_fc_, "\"track_ext\":", trackv, sizeof trackv);
    bool ok = true;
    if (got_p) ok = json_put_field(last_, kAmbMaxJson, "\"t_ext_prev_c\":", prevv) && ok;
    if (got_h) ok = json_put_field(last_, kAmbMaxJson, "\"t_ext_hat_c\":", hatv) && ok;
    if (got_s) ok = json_put_field(last_, kAmbMaxJson, "\"t_hat_set_c\":", setv) && ok;
    if (got_t) ok = json_put_field(last_, kAmbMaxJson, "\"track_ext\":", trackv) && ok;
    if (ok) pending_fc_[0] = 0;
}

bool AmbCache::merge_forecast_json(const char *json, unsigned long now_ms) {
    (void)now_ms;
    if (!json) return false;
    const size_t len = strlen(json);
    if (len < 20 || len >= sizeof pending_fc_ || json[len - 1] != '}') return false;
    for (size_t i = 0; i < len; ++i) if (static_cast<unsigned char>(json[i]) < 0x20) return false;
    memcpy(pending_fc_, json, len + 1);
    if (has_) apply_pending_forecast();
    return true;
}

namespace {
bool json_unit(const char *json, const char *key, int key_len, float *out) {
    const char *p = strstr(json, key);
    if (!p) return false;
    p += key_len;
    while (*p == ' ') ++p;
    if (*p == '-') return false;
    bool any = false;
    float whole = 0.f, frac = 0.f, scale = 1.f;
    while (*p >= '0' && *p <= '9') { any = true; whole = whole * 10.f + static_cast<float>(*p - '0'); ++p; }
    if (*p == '.') {
        ++p;
        while (*p >= '0' && *p <= '9') {
            any = true;
            scale *= 10.f;
            frac = frac * 10.f + static_cast<float>(*p - '0');
            ++p;
        }
    }
    if (!any) return false;
    const float v = whole + frac / scale;
    if (v > 100.f) return false;
    *out = v;
    return true;
}
}  // namespace

bool AmbCache::humidity(float *pct, unsigned long now_ms) const {
    if (!pct || stale(now_ms)) return false;
    return json_unit(last_, "\"hum_pct\":", 10, pct);
}

bool AmbCache::hum_set(float *pct, unsigned long now_ms) const {
    if (!pct || stale(now_ms)) return false;
    return json_unit(last_, "\"hum_set\":", 10, pct);
}

void AmbCache::to_json(char *buf, size_t n, unsigned long now_ms) const {
    if (!buf || !n) return;
    if (!has_) { snprintf(buf, n, "{\"link\":\"sin_enlace\",\"age_ms\":-1}"); return; }
    const size_t len = strlen(last_);
    snprintf(buf, n, "%.*s,\"age_ms\":%lu,\"link\":\"%s\"}", static_cast<int>(len - 1), last_,
             static_cast<unsigned long>(age_ms(now_ms)), stale(now_ms) ? "sin_enlace" : "ok");
}

bool amb_cmd_allowed(const char *c) {
    if (!c) return false;
    static const char *ok[] = {"AUTO ", "CLEAR", "SET ", "STATUS", "FAN ", "HEAT ", "TRACK "};
    for (const char *p : ok) if (strncmp(c, p, strlen(p)) == 0) return true;
    return false;
}

}  // namespace aqua
