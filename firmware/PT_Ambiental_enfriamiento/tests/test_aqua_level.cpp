/* Test host del mapeo distancia→% y de las cotas de vacío/lleno del acuático. */
#include "aqua_logic.h"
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
    CHECK(kLevelEmptyMm == 99, "vacío = 99 mm");
    CHECK(kLevelFullMm == 45, "lleno = 45 mm");
    CHECK(kBlindMm == 30, "zona ciega 30 mm no cambia");

    CHECK(level_percent(99) == 0, "99 mm = 0 %");
    CHECK(level_percent(45) == 100, "45 mm = 100 %");
    CHECK(level_percent(130) == 0, "130 mm (más vacío que 99) se recorta a 0 %");
    CHECK(level_percent(40) == 100, "40 mm (más lleno que 45) se recorta a 100 %");
    CHECK(level_percent(72) == 50, "72 mm = 50 % (mitad de 54 mm de span)");

    /* 99-27=72, 100*27/54=50; un mm bajo el vacío: 98 mm -> 100/54 ≈ 1.85 -> 2 % redondeado */
    CHECK(level_percent(98) == 2, "98 mm ≈ 2 %");
    /* un mm sobre el lleno: 46 mm -> 100*53/54 ≈ 98.15 -> 98 % */
    CHECK(level_percent(46) == 98, "46 mm ≈ 98 %");

    /* STATUS: 99 mm -> level_pct 0, banda vacio; 45 mm -> 100, lleno. */
    {
        Controller c;
        char r[32], js[800];
        c.on_line("AUTO 0", r, sizeof r);  // no necesitamos bombas; solo el JSON
        Inputs in{};
        in.level_valid = true;
        in.level_state = ModState::Ok;
        in.level_mm = 99;
        in.temp_valid = true;
        in.temp_state = ModState::Ok;
        in.temp_c = 25.0f;
        in.turb_counts = 2000;
        in.turb_state = ModState::Ok;
        in.now_ms = 0;
        c.step(in);
        c.status_json(js, sizeof js);
        CHECK(std::strstr(js, "\"level_mm\":99") != nullptr, "JSON level_mm 99");
        CHECK(std::strstr(js, "\"level_pct\":0") != nullptr, "JSON level_pct 0");
        CHECK(std::strstr(js, "\"level_band\":\"vacio\"") != nullptr, "banda vacio");

        in.level_mm = 45;
        in.now_ms = 1000;
        c.step(in);
        c.status_json(js, sizeof js);
        CHECK(std::strstr(js, "\"level_mm\":45") != nullptr, "JSON level_mm 45");
        CHECK(std::strstr(js, "\"level_pct\":100") != nullptr, "JSON level_pct 100");
        CHECK(std::strstr(js, "\"level_band\":\"lleno\"") != nullptr, "banda lleno");

        in.level_mm = 72;
        c.step(in);
        c.status_json(js, sizeof js);
        CHECK(std::strstr(js, "\"level_pct\":50") != nullptr, "JSON level_pct 50");
        CHECK(std::strstr(js, "\"level_band\":\"medio\"") != nullptr, "banda medio");

        in.level_valid = false;
        in.level_state = ModState::Error;
        in.level_mm = -1;
        c.step(in);
        c.status_json(js, sizeof js);
        CHECK(std::strstr(js, "\"level_pct\":null") != nullptr, "sin nivel: level_pct null");
    }

    /* Los defaults de cota de llenado/vaciado siguen a las constantes nuevas
       (fill_above / drain_empty = 99, fill_below = 45). Se ven en el arranque
       del Controller; no hay NVS de SET LEVEL. */
    CHECK(kLevelEmptyMm > kLevelFullMm, "span de nivel coherente");
    CHECK(kLevelFullMm > kBlindMm, "lleno queda sobre la zona ciega de 30 mm");

    std::printf("test_aqua_level: %d ok, %d fail\n", g_ok, g_fail);
    return g_fail ? 1 : 0;
}
