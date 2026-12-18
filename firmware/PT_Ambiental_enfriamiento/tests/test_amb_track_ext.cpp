/* Test host: el acuático mezcla track_ext del PTF1 en el JSON amb de /api/state. */
#include "amb_link.h"
#include <cstdio>
#include <cstring>

using namespace aqua;

static int g_fail = 0;
static int g_ok = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++g_fail; } \
    else { ++g_ok; } \
} while (0)

int main() {
    CHECK(amb_cmd_allowed("TRACK EXT 1"), "TRACK EXT 1 en lista blanca");
    CHECK(amb_cmd_allowed("TRACK EXT 0"), "TRACK EXT 0 en lista blanca");
    CHECK(amb_cmd_allowed("SET TEMP 27"), "SET TEMP sigue permitido");
    CHECK(!amb_cmd_allowed("PUMP 1 1"), "PUMP no se reenvía al ambiental");

    /* PTA1 no trae track_ext; PTF1 sí, y to_json de /api/state (campo amb) lo incluye. */
    AmbCache cache;
    const char *pta1 =
        "{\"node\":\"ambiental\",\"auto\":1,\"fan\":1,\"fan2\":1,\"heater\":0,"
        "\"temp_c\":29.00,\"hum_pct\":40.0,\"air\":\"OK\",\"co2_ppm\":800,\"co2\":\"OK\","
        "\"t_ext_c\":22.00,\"t_hat_c\":26.20,\"set_c\":27.0,\"hum_set\":40.0,"
        "\"run\":\"RUN\",\"health\":\"NORMAL\"}";
    CHECK(cache.store(pta1, 1000), "guarda PTA1");
    char amb[kAmbMaxJson + 64];
    cache.to_json(amb, sizeof amb, 1000);
    CHECK(std::strstr(amb, "\"track_ext\"") == nullptr, "antes del PTF1 no hay track_ext");

    const char *ptf1 = "{\"t_ext_prev_c\":21.50,\"t_ext_hat_c\":20.80,\"track_ext\":1}";
    CHECK(std::strlen(ptf1) <= 96, "PTF1 de ejemplo cabe en 96 B");
    CHECK(cache.merge_forecast_json(ptf1, 1000), "mezcla PTF1");
    cache.to_json(amb, sizeof amb, 1000);
    CHECK(std::strstr(amb, "\"track_ext\":1") != nullptr, "amb de /api/state trae track_ext=1");
    CHECK(std::strstr(amb, "\"t_ext_prev_c\":21.50") != nullptr, "también mezcla t_ext_prev_c");
    CHECK(std::strstr(amb, "\"link\":\"ok\"") != nullptr, "link ok");

    /* Actualiza a 0 en un PTF1 siguiente. */
    const char *ptf0 = "{\"t_ext_prev_c\":21.50,\"t_ext_hat_c\":20.80,\"track_ext\":0}";
    CHECK(cache.merge_forecast_json(ptf0, 1100), "mezcla PTF1 con 0");
    cache.to_json(amb, sizeof amb, 1100);
    CHECK(std::strstr(amb, "\"track_ext\":0") != nullptr, "amb pasa a track_ext=0");
    CHECK(std::strstr(amb, "\"track_ext\":1") == nullptr, "ya no queda track_ext=1");

    /* PTF1 llega antes que PTA1: queda pendiente y se aplica al guardar el STATUS. */
    AmbCache late;
    CHECK(late.merge_forecast_json(ptf1, 2000), "PTF1 primero");
    CHECK(late.store(pta1, 2010), "PTA1 después");
    late.to_json(amb, sizeof amb, 2010);
    CHECK(std::strstr(amb, "\"track_ext\":1") != nullptr, "pendiente se aplica al llegar PTA1");

    std::printf("test_amb_track_ext: %d ok, %d fail\n", g_ok, g_fail);
    return g_fail ? 1 : 0;
}
