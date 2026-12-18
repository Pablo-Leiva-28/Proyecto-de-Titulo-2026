/* Test host de env_logic: enfriamiento AUTO, interlock, CO2, MANUAL y tope PTA1. */
#include "env_logic.h"
#include "forecast_weights.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace env;

static int g_fail = 0;
static int g_ok = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++g_fail; } \
    else { ++g_ok; } \
} while (0)

static AirSample air_ok(float t, float h = 40.0f) {
    return AirSample{ModState::Ok, true, t, h};
}
static Co2Sample co2_ok(uint16_t ppm) {
    return Co2Sample{ModState::Ok, true, ppm, 25.0f, 40.0f};
}
static ExtSample ext_of(float now_c, float prev_c, bool fresh = true, bool valid = true) {
    return ExtSample{valid, fresh, now_c, prev_c};
}

static Outputs step_auto(Controller &c, float t_int, float t_ext, float t_prev,
                         uint16_t ppm = 800, bool fresh = true, unsigned long now = 0) {
    char r[32];
    c.on_line("AUTO 1", r, sizeof r);
    return c.step(air_ok(t_int), co2_ok(ppm), ext_of(t_ext, t_prev, fresh), now);
}

int main() {
    /* Caso pedido: interior 29 / exterior 22 -> cool on, ambos fans, sin calefactor. */
    {
        Controller c;
        Outputs o = step_auto(c, 29.0f, 22.0f, 22.0f);
        CHECK(o.run == NodeRun::Run, "run en 29/22");
        CHECK(o.cool, "29/22 cool on");
        CHECK(o.fan && o.fan2, "29/22 ambos ventiladores");
        CHECK(!o.heater && !o.heat_demand, "29/22 sin calefactor");
    }

    /* Interior 27.4 -> off (umbral de apagado set+0.5 = 27.5), incluso si venía encendido. */
    {
        Controller c;
        Outputs o = step_auto(c, 29.0f, 22.0f, 22.0f);
        CHECK(o.cool, "pre 27.4: cool estaba on");
        o = step_auto(c, 27.4f, 22.0f, 22.0f);
        CHECK(!o.cool, "27.4 cool off");
        CHECK(!o.fan && !o.fan2, "27.4 ventiladores off (sin CO2)");
    }

    /* Histéresis: 27.6 sigue on; 27.8 no reenciende si ya apagó. */
    {
        Controller c;
        Outputs o = step_auto(c, 29.0f, 22.0f, 22.0f);
        o = step_auto(c, 27.6f, 22.0f, 22.0f);
        CHECK(o.cool, "27.6 sigue on (sobre 27.5)");
        o = step_auto(c, 27.4f, 22.0f, 22.0f);
        CHECK(!o.cool, "apaga en 27.4");
        o = step_auto(c, 27.8f, 22.0f, 22.0f);
        CHECK(!o.cool, "27.8 no reenciende (hace falta 28.0)");
        o = step_auto(c, 28.0f, 22.0f, 22.0f);
        CHECK(o.cool, "28.0 reenciende");
    }

    /* Exterior 28.9 con interior 29: delta 0.1 < 0.5, no enciende. */
    {
        Controller c;
        Outputs o = step_auto(c, 29.0f, 28.9f, 28.9f);
        CHECK(!o.cool, "29 vs 28.9 cool off");
        CHECK(!o.fan && !o.fan2, "29 vs 28.9 fans off");
    }

    /* t_ext no fresca: no enfría. */
    {
        Controller c;
        char r[32];
        c.on_line("AUTO 1", r, sizeof r);
        Outputs o = c.step(air_ok(29.0f), co2_ok(800), ext_of(22.0f, 22.0f, false, true), 0);
        CHECK(!o.cool, "t_ext no fresca: cool off");
        /* Si estaba on y deja de estar fresca, apaga. */
        o = step_auto(c, 29.0f, 22.0f, 22.0f, 800, true);
        CHECK(o.cool, "fresca: on");
        o = c.step(air_ok(29.0f), co2_ok(800), ext_of(22.0f, 22.0f, false, true), 0);
        CHECK(!o.cool, "deja de estar fresca: off");
    }

    /* CO2 alto fuerza ambos fans en AUTO, aunque no haya enfriamiento. */
    {
        Controller c;
        Outputs o = step_auto(c, 27.0f, 22.0f, 22.0f, 1100);
        CHECK(!o.cool, "CO2 alto sin sobrepasar set+1: cool off");
        CHECK(o.fan && o.fan2, "CO2 alto: ambos ventiladores");
        /* Con t_ext=27 (cerca del interior) el pronóstico no debería pedir calor. */
        o = step_auto(c, 27.0f, 27.0f, 27.0f, 1100);
        CHECK(!o.cool, "27/27 + CO2: cool off");
        CHECK(o.fan && o.fan2, "27/27 + CO2: ambos ventiladores");
        CHECK(!o.heat_demand, "27/27 no pide calefactor");
    }

    /* CO2 alto junto con enfriamiento: cool on y ambos fans. */
    {
        Controller c;
        Outputs o = step_auto(c, 29.0f, 22.0f, 22.0f, 1500);
        CHECK(o.cool, "cool + CO2");
        CHECK(o.fan && o.fan2, "cool + CO2 ambos fans");
        CHECK(!o.heater && !o.heat_demand, "cool + CO2 sin heat");
    }

    /* MANUAL: 29/22 no mueve nada; FAN/HEAT sí. */
    {
        Controller c;
        char r[48];
        c.on_line("AUTO 0", r, sizeof r);
        Outputs o = c.step(air_ok(29.0f), co2_ok(1500), ext_of(22.0f, 22.0f), 0);
        CHECK(!c.auto_on(), "queda en MANUAL");
        CHECK(!o.cool && !o.fan && !o.fan2 && !o.heater, "MANUAL no actúa solo");
        c.on_line("FAN 2 1", r, sizeof r);
        o = c.step(air_ok(29.0f), co2_ok(1500), ext_of(22.0f, 22.0f), 0);
        CHECK(o.fan2 && !o.fan && !o.cool && !o.heater, "MANUAL FAN 2 solamente");
    }

    /* Calefactor (interior fresco) no simultáneo con cool. */
    {
        Controller c;
        /* t_int bajo: debe pedir calor, no enfriar. now=0 cae en la fase ON del PWM. */
        Outputs o = step_auto(c, 25.0f, 18.0f, 18.0f, 800, true, 0);
        CHECK(o.heat_demand, "25 C pide calefactor");
        CHECK(o.fan && !o.fan2, "calor: solo FAN1 (sin CO2)");
        CHECK(!o.cool, "calor: cool off");
        CHECK(o.heater, "PWM fase 0: heater on");
    }

    /* Si el pronóstico pide calor pero t_int ya está en zona de enfriamiento, gana el cool. */
    {
        Controller c;
        const float t_int = 29.0f;
        const float t_ext = 22.0f;
        bool locked = false;
        for (float prev = 10.0f; prev <= 50.0f; prev += 0.5f) {
            const float hat_ext = forecast_c(t_ext, prev);
            const float t_hat = t_int + (hat_ext - t_ext);
            if (t_hat < 27.0f - 0.3f) {
                Outputs o = step_auto(c, t_int, t_ext, prev, 800, true, 0);
                CHECK(o.cool, "conflicto: cool gana (interior medido caliente)");
                CHECK(!o.heat_demand && !o.heater, "conflicto: calefactor apagado");
                CHECK(o.fan && o.fan2, "conflicto: ambos ventiladores");
                locked = true;
                std::printf("  interlock con t_prev=%.1f t_hat=%.2f (gana cool)\n", prev, t_hat);
                break;
            }
        }
        CHECK(locked, "se encontro un t_prev que arma conflicto t_hat vs t_int");
    }

    /* STATUS HTTP trae cool; el wire PTA1 no, y cabe en 240 B. */
    {
        Controller c;
        Outputs o = step_auto(c, 29.0f, 22.0f, 22.0f);
        (void)o;
        char full[480], wire[480];
        c.status_json(full, sizeof full);
        c.status_json_wire(wire, sizeof wire);
        CHECK(std::strstr(full, "\"cool\":1") != nullptr, "STATUS HTTP tiene cool=1");
        CHECK(std::strstr(wire, "\"cool\"") == nullptr, "status_json_wire no incluye cool");
        const size_t wlen = std::strlen(wire);
        CHECK(wlen <= 240, "wire típico <= 240");
        std::printf("  JSON HTTP %zu B, wire %zu B (tope 240)\n", std::strlen(full), wlen);

        /* Peor caso artificial: lecturas inválidas / nombres largos. */
        Controller d;
        d.on_line("AUTO 1", full, sizeof full);
        AirSample hi{ModState::Warning, true, -40.0f, 100.0f};
        Co2Sample chi{ModState::Warning, true, 40000, 0, 0};
        ExtSample e{true, true, -55.0f, -55.0f};
        d.step(hi, chi, e, 0);
        char w2[480], f2[480];
        d.status_json(f2, sizeof f2);
        d.status_json_wire(w2, sizeof w2);
        const size_t w2len = std::strlen(w2);
        CHECK(w2len <= 240, "wire peor caso <= 240");
        CHECK(std::strstr(w2, "\"cool\"") == nullptr, "wire peor caso sin cool");
        CHECK(std::strstr(f2, "\"cool\":") != nullptr, "HTTP peor caso con cool");
        std::printf("  peor caso HTTP %zu B, wire %zu B\n", std::strlen(f2), w2len);
    }


    /* TRACK EXT 1: ventila hacia el exterior aunque t_int no supere set+1 (27.2 vs 22). */
    {
        Controller c;
        char r[48];
        c.on_line("AUTO 1", r, sizeof r);
        c.on_line("TRACK EXT 1", r, sizeof r);
        CHECK(c.track_ext(), "TRACK EXT 1 deja el flag on");
        CHECK(std::strstr(r, "track ext ok 1") != nullptr, "respuesta track ext ok 1");
        Outputs o = c.step(air_ok(27.2f), co2_ok(800), ext_of(22.0f, 22.0f), 0);
        CHECK(o.cool && o.fan && o.fan2, "track: 27.2 vs 22 enciende ambos fans");
        CHECK(!o.heat_demand && !o.heater, "track: no calienta");
        char full[480], wire[480], extra[96];
        c.status_json(full, sizeof full);
        c.status_json_wire(wire, sizeof wire);
        c.forecast_extra_json(extra, sizeof extra);
        CHECK(std::strstr(full, "\"track_ext\":1") != nullptr, "HTTP STATUS trae track_ext=1");
        CHECK(std::strstr(wire, "\"track_ext\"") == nullptr, "wire PTA1 no incluye track_ext");
        CHECK(std::strstr(wire, "\"cool\"") == nullptr, "wire PTA1 no incluye cool");
        CHECK(std::strlen(wire) <= 240, "wire con track activo <= 240");
        CHECK(std::strstr(extra, "\"track_ext\":1") != nullptr, "PTF1 trae track_ext=1");
        CHECK(std::strlen(extra) <= 96, "PTF1 cabe en 96 B");
    }

    /* Histéresis hacia el exterior: enciende con delta >= 0.5, apaga si delta < 0.2. */
    {
        Controller c;
        char r[48];
        c.on_line("AUTO 1", r, sizeof r);
        c.on_line("TRACK EXT 1", r, sizeof r);
        Outputs o = c.step(air_ok(22.4f), co2_ok(800), ext_of(22.0f, 22.0f), 0);
        CHECK(!o.cool, "track: delta 0.4 no arranca (hace falta 0.5)");
        o = c.step(air_ok(22.5f), co2_ok(800), ext_of(22.0f, 22.0f), 0);
        CHECK(o.cool, "track: delta 0.5 arranca");
        o = c.step(air_ok(22.25f), co2_ok(800), ext_of(22.0f, 22.0f), 0);
        CHECK(o.cool, "track: delta 0.25 sigue (umbral off 0.2)");
        o = c.step(air_ok(22.15f), co2_ok(800), ext_of(22.0f, 22.0f), 0);
        CHECK(!o.cool && !o.fan && !o.fan2, "track: delta 0.15 apaga");
    }

    /* t_ext no fresca: apaga fans de enfriamiento y no calienta. */
    {
        Controller c;
        char r[48];
        c.on_line("AUTO 1", r, sizeof r);
        c.on_line("TRACK EXT 1", r, sizeof r);
        Outputs o = c.step(air_ok(29.0f), co2_ok(800), ext_of(22.0f, 22.0f, true), 0);
        CHECK(o.cool, "track fresco: on");
        o = c.step(air_ok(29.0f), co2_ok(800), ext_of(22.0f, 22.0f, false, true), 0);
        CHECK(!o.cool && !o.fan && !o.heater && !o.heat_demand, "track sin t_ext fresca: fans y heat off");
        CHECK(c.track_ext(), "el flag sigue on aunque t_ext no esté fresca");
    }

    /* SET TEMP numérico desactiva TRACK EXT; vuelve la lógica de consigna. */
    {
        Controller c;
        char r[48];
        c.on_line("AUTO 1", r, sizeof r);
        c.on_line("TRACK EXT 1", r, sizeof r);
        CHECK(c.track_ext(), "pre SET TEMP: track on");
        c.on_line("SET TEMP 27", r, sizeof r);
        CHECK(!c.track_ext(), "SET TEMP 27 apaga track_ext");
        CHECK(std::strstr(r, "temp ok") != nullptr, "SET TEMP responde temp ok");
        /* 27.2 ya no alcanza para enfriar por consigna (hace falta 28.0). */
        Outputs o = c.step(air_ok(27.2f), co2_ok(800), ext_of(22.0f, 22.0f), 0);
        CHECK(!o.cool, "tras SET TEMP, 27.2 no enfría por consigna");
    }

    /* TRACK EXT 0 apaga el modo. Persistencia export/import. */
    {
        Controller c;
        char r[48];
        c.on_line("TRACK EXT 1", r, sizeof r);
        PersistConfig cfg = c.export_persist();
        CHECK(cfg.track_ext, "export_persist trae track_ext");
        c.on_line("TRACK EXT 0", r, sizeof r);
        CHECK(!c.track_ext(), "TRACK EXT 0 apaga");
        Controller d;
        d.import_persist(cfg);
        CHECK(d.track_ext(), "import_persist restaura track_ext");
    }

    /* MANUAL: TRACK EXT no mueve actuadores. CO2 en AUTO+track sigue forzando fans. */
    {
        Controller c;
        char r[48];
        c.on_line("AUTO 0", r, sizeof r);
        c.on_line("TRACK EXT 1", r, sizeof r);
        Outputs o = c.step(air_ok(29.0f), co2_ok(1500), ext_of(22.0f, 22.0f), 0);
        CHECK(c.track_ext(), "flag se puede dejar on en MANUAL");
        CHECK(!o.cool && !o.fan && !o.fan2, "MANUAL + track no actúa solo");
        c.on_line("AUTO 1", r, sizeof r);
        o = c.step(air_ok(22.1f), co2_ok(1100), ext_of(22.0f, 22.0f), 0);
        CHECK(!o.cool, "track con delta 0.1 no pide cool");
        CHECK(o.fan && o.fan2, "CO2 alto fuerza ambos fans con track activo");
        CHECK(!o.heat_demand, "track activo: no calienta aunque haya CO2");
    }

    /* track_ext en HTTP peor caso sigue dejando el wire bajo 240 B. */
    {
        Controller d;
        char r[32], f2[480], w2[480];
        d.on_line("AUTO 1", r, sizeof r);
        d.on_line("TRACK EXT 1", r, sizeof r);
        AirSample hi{ModState::Warning, true, -40.0f, 100.0f};
        Co2Sample chi{ModState::Warning, true, 40000, 0, 0};
        ExtSample e{true, true, -55.0f, -55.0f};
        d.step(hi, chi, e, 0);
        d.status_json(f2, sizeof f2);
        d.status_json_wire(w2, sizeof w2);
        CHECK(std::strlen(w2) <= 240, "wire peor caso con track_ext strip <= 240");
        CHECK(std::strstr(w2, "\"track_ext\"") == nullptr, "wire peor caso sin track_ext");
        CHECK(std::strstr(f2, "\"track_ext\":1") != nullptr, "HTTP peor caso con track_ext");
        std::printf("  track peor caso HTTP %zu B, wire %zu B, PTF1 se arma aparte\n",
                    std::strlen(f2), std::strlen(w2));
    }


    std::printf("test_env_logic_cool: %d ok, %d fail\n", g_ok, g_fail);
    return g_fail ? 1 : 0;
}
