#pragma once
/* Lógica pura del nodo ambiental (sin Arduino). Compila para ESP32 y native.
   Base: histéresis del ventilador + PTC con enclavamiento "HEAT solo con FAN1".
   NUEVO: umbrales exportables (NVS en la capa ESP32), PWM blando HEAT ≤70 % en
   ventana de ~10 s.
   En AUTO, enfriamiento por ventilación: FAN1+FAN2 acercan el interior al exterior
   si el interior está sobre la consigna y el exterior (fresco, < 3 min) está más
   frío. Nunca junto con el calefactor: si el interior medido pide enfriar, el calefactor queda apagado.
   TRACK EXT 1: en AUTO, no calienta y ventila hacia t_ext (fresca) hasta t_int - t_ext
   <= kCoolStopDeltaC. SET TEMP <c> numérico lo apaga. Se guarda en NVS.
   El CO2 > 1000 ppm sigue forzando ambos ventiladores. MANUAL no cambia. */
#include <stdint.h>
#include <stddef.h>
#include "types.h"

namespace env {

/* ===== PLACEHOLDERS / PENDIENTE_VERIFICACION (definir en banco) ===== */
constexpr unsigned long kHeatFanLeadMs = 2000;   // [PENDIENTE] adelanto FAN antes de HEAT
constexpr unsigned long kHeatFanPostMs = 30000;  // [PENDIENTE] post-ventilación tras HEAT
constexpr unsigned long kAirStaleMs = 5000;       // [PENDIENTE] aún sin uso
/* Por encima de 1000 ppm el CO2 pide los dos ventiladores, solo en automático. En manual no. */
constexpr uint16_t kCo2FansAbovePpm = 1000;
/* Consigna de la cápsula. El calefactor sigue el pronóstico hacia este valor. */
constexpr float kTempSetDefaultC = 27.0f;
/* Se guarda y sale en el STATUS. El acuático la usa como cota solo si el humidificador está habilitado. */
constexpr float kHumSetDefault = 40.0f;
/* Banda para no parpadear el calefactor. No es una cota de especie. */
constexpr float kForecastHystC = 0.3f;
/* Enfriamiento AUTO (t_int medido, no el pronóstico). [AJUSTAR con prueba manual de Pablo] */
constexpr float kCoolOnAboveSetC = 1.0f;   // [AJUSTAR con prueba manual de Pablo] ON si t_int >= set + esto
constexpr float kCoolOffAboveSetC = 0.5f;  // [AJUSTAR con prueba manual de Pablo] OFF si t_int <= set + esto
constexpr float kCoolMinDeltaC = 0.5f;     // [AJUSTAR con prueba manual de Pablo] ON solo si t_ext < t_int - esto
constexpr float kCoolStopDeltaC = 0.2f;    // [AJUSTAR con prueba manual de Pablo] OFF si t_int - t_ext < esto
constexpr uint16_t kCo2OnPpmDefault = 1200;   // queda en NVS; el lazo usa kCo2FansAbovePpm
constexpr uint16_t kCo2OffPpmDefault = 1000;
/* Límite opcional de potencia HEAT: PWM blando por ventana (mitigación pista/Q3). */
constexpr int kHeatPwmMaxPct = 70;                 // ≤70 % (PENDIENTES_nuevo)
constexpr unsigned long kHeatPwmWindowMs = 10000;  // [PENDIENTE] ventana ~10 s

struct AirSample {
    ModState state;
    bool valid;
    float temperature_c;
    float humidity_pct;
};

struct Co2Sample {
    ModState state;
    bool valid;
    uint16_t ppm;
    float temperature_c;
    float humidity_pct;
};

/* Snapshot de umbrales para NVS (Preferences) en la capa ESP32. Sin consignas
   de fábrica para FAN/HEAT: fan_set/heat_set empiezan en false. CO2 sí trae
   defaults provisorios. */
struct PersistConfig {
    bool fan_set;
    float fan_on_c;
    float fan_off_c;
    bool heat_set;
    float heat_on_c;
    float heat_off_c;
    uint16_t co2_on_ppm;
    uint16_t co2_off_ppm;
    float set_c;
    float hum_set;
    bool track_ext;   // seguir temperatura exterior (TRACK EXT)
};

struct ExtSample {
    bool valid;    // par ahora + ~1 h, para el pronóstico
    bool fresh;    // última trama < 3 min, para mostrar t_ext_c
    float t_ext_c;
    float t_prev_c;
};

uint8_t sensirion_crc8(const uint8_t *data, int length);
bool sht30_decode(const uint8_t raw[6], AirSample *out);
bool scd41_decode(const uint8_t raw[9], Co2Sample *out);

struct Outputs {
    bool fan;        // FAN1 entrada, GPIO25: en auto, CO2 > 1000, calefactor o enfriamiento; en manual, FAN 1 o HEAT
    bool fan2;       // FAN2, GPIO26: en auto, CO2 > 1000 o enfriamiento; en manual, solo FAN 2
    bool heater;     // HEAT PTC, GPIO27: HIGH junto con la entrada si el pronóstico se va de la consigna
    bool cool;       // AUTO: enfriamiento por ambos ventiladores (no se anuncia en PTA1, sí en STATUS HTTP)
    bool fan_demand;
    bool heat_demand;
    int heat_pwm_pct;  // 0 o kHeatPwmMaxPct cuando demanda+enclavamiento
    NodeRun run;
    NodeHealth health;
};

class Controller {
public:
    Controller();
    void on_line(const char *line, char *reply, size_t reply_len);
    Outputs step(const AirSample &air, const Co2Sample &co2, const ExtSample &ext, unsigned long now_ms);
    const Outputs &last() const { return out_; }

    PersistConfig export_persist() const;
    void import_persist(const PersistConfig &cfg);
    /* true una sola vez tras un SET/HEAT OFF que cambió umbrales. */
    bool take_persist_dirty();
    bool auto_on() const { return auto_; }
    bool track_ext() const { return track_ext_; }
    /* AUTO 0 o primera orden FAN/HEAT: pasa a MANUAL. true si venía de automático. */
    bool enter_manual();
    /* STATUS completo (HTTP): incluye t_ext_prev_c y t_ext_hat_c. */
    void status_json(char *buf, size_t len) const;
    /* Sin t_ext_prev_c ni t_ext_hat_c: cabe en los 240 B del anuncio ESP-NOW PTA1. */
    void status_json_wire(char *buf, size_t len) const;
    /* t_ext_prev_c, t_ext_hat_c y track_ext, para el anuncio corto ESP-NOW PTF1. */
    void forecast_extra_json(char *buf, size_t len) const;
    /* Línea csv,uptime_ms,t_int_c,t_ext_c,t_ext_prev_c,t_ext_hat_c,t_hat_c,auto */
    void csv_line(char *buf, size_t len, unsigned long uptime_ms) const;

private:
    bool fan_set_, heat_set_;
    float fan_on_c_, fan_off_c_;
    float heat_on_c_, heat_off_c_;
    uint16_t co2_on_ppm_, co2_off_ppm_;
    bool co2_demand_;
    bool fan_demand_, heat_demand_, cool_demand_;
    bool fan_was_on_;
    unsigned long fan_on_since_ms_;
    bool post_run_;
    unsigned long post_until_ms_;
    bool persist_dirty_;
    bool auto_ = true;
    bool man_fan_ = false, man_fan2_ = false, man_heat_ = false;
    float set_c_ = kTempSetDefaultC;
    float hum_set_ = kHumSetDefault;
    bool track_ext_ = false;
    bool t_ext_ok_ = false;
    float t_ext_ = 0;
    bool t_ext_prev_ok_ = false;
    float t_ext_prev_ = 0;
    bool t_ext_hat_ok_ = false;
    float t_ext_hat_ = 0;
    bool t_hat_ok_ = false;
    float t_hat_ = 0;
    bool t_hat_set_ok_ = false;
    float t_hat_set_ = 0;
    AirSample last_air_{};
    Co2Sample last_co2_{};
    Outputs out_;

    void status_json_ex(char *buf, size_t len, bool with_extra) const;
    static void json_or_null(char *dst, size_t n, bool ok, float v);
};

}  // namespace env
