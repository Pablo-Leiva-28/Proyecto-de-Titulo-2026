#pragma once
/* Lógica pura del nodo acuático (sin Arduino). Compila para ESP32 y native.
   Portada de /workspace/pt/x/firmware/acuatico/src/control.cpp + sensors.cpp. */
#include <stdint.h>
#include <stddef.h>
#include "types.h"

namespace aqua {

constexpr int kPumpCount = 3;
constexpr int kMaxPumpsOn = 1;               // requisito: nunca 2 bombas a la vez
constexpr int kBlindMm = 30;                 // zona ciega A02YYUW: < 30 mm = lectura inválida
/* 0–49 cuentas entran en turbia (≤764). No se descartan como sensor caído. */
constexpr int kTurbMinValid = 50;
/* Distancia del sensor al agua, banco de Pablo (28-11-2026): vacío 99 mm = 0 %,
   lleno 45 mm = 100 %. Antes era 130 mm / 50 mm. El % es lineal y se recorta a 0–100. */
constexpr int kLevelEmptyMm = 99;
constexpr int kLevelFullMm = 45;

/* Mapeo distancia → % de nivel. 99 mm o más = 0 %; 45 mm o menos = 100 %. */
inline int level_percent(int mm) {
    if (kLevelEmptyMm <= kLevelFullMm) return 0;
    if (mm >= kLevelEmptyMm) return 0;
    if (mm <= kLevelFullMm) return 100;
    const int span = kLevelEmptyMm - kLevelFullMm;
    return (100 * (kLevelEmptyMm - mm) + span / 2) / span;
}
/* Banda fija del filtro de agua. SET TEMP no la mueve. Al reiniciar sigue 24–26.
   Fría <24, adecuada 24–26, caliente >26. La consigna de 27 °C es solo de la cápsula. */
constexpr float kWaterColdBelowC = 24.0f;
constexpr float kWaterHotAboveC = 26.0f;
constexpr float kTempSetDefaultC = 25.0f;   // SET TEMP se guarda; no corre esta banda
/* Cota si el reporte del ambiental no trae hum_set. El pin no se mueve
   mientras HUMIDEN esté en 0. */
constexpr float kHumOnBelowPct = 40.0f;
/* Extremos medidos: agua limpia 2064 cuentas, bolsa antiestática 115.
   Más cuentas es más limpio. Tres tercios iguales.
   Limpia no bombea. Media filtra. Turbia filtra y, si no llega a media en 10 min, vacía. */
constexpr int kTurbCleanCounts = 2064;
constexpr int kTurbDirtyCounts = 115;
constexpr int kTurbLimpiaMin = 1415;  // limpia: 1415 o más
constexpr int kTurbMediaMin = 765;    // media: 765..1414; turbia: 764 o menos
constexpr unsigned long kTurbMediaWaitMs = 600000UL;  // 10 min en turbia, filtrando
/* El adelanto de llenado sigue en la lógica. GPIO14 no es esa válvula:
   es el humidificador y solo copia la humedad si HUMIDEN está en 1. */
constexpr unsigned long kValveLeadMs = 500;  // [PENDIENTE] afinar en banco
constexpr unsigned long kValveLagMs = 500;   // [PENDIENTE] afinar en banco
constexpr unsigned long kTurbPersistMs = 10000; // la espera de 10 min no empieza ni se borra antes de esto

enum class Cycle { Idle, Filtering, Draining, Refilling };
const char *cycle_name(Cycle c);
constexpr unsigned long kLevelTimeoutMs = 2000; // sin trama válida más de 2 s el automático apaga las bombas

/* Decodificador de trama A02YYUW: 0xFF, H, L, SUM con SUM = (0xFF+H+L)&0xFF. */
class A02Parser {
public:
    void feed(uint8_t byte, unsigned long now_ms);
    void age(unsigned long now_ms);
    bool valid() const { return valid_; }
    int mm() const { return mm_; }
    ModState state() const { return state_; }
private:
    uint8_t frame_[4] = {};
    int n_ = 0;
    bool seen_ = false;
    bool valid_ = false;
    int mm_ = 0;
    unsigned long ok_ms_ = 0;
    ModState state_ = ModState::Offline;
};

/* Validación de scratchpad DS18B20 (CRC Dallas + rango del datasheet -55..125). */
uint8_t dallas_crc(const uint8_t *data, int length);
bool ds18_decode(const uint8_t pad[9], float *celsius);

struct Inputs {
    bool level_valid;
    ModState level_state;
    int level_mm;
    bool temp_valid;
    ModState temp_state;
    float temp_c;
    int turb_counts;      // cuentas ADC crudas, sin NTU (como el original)
    ModState turb_state;
    unsigned long now_ms; // reloj (millis) para tiempos de ciclo
    bool amb_hum_valid;   // humedad fresca del ambiental, 0..100
    float amb_hum_pct;
    float amb_hum_set;    // hum_set del reporte; si no llega, el .ino pone 40
};

struct Outputs {
    bool pump[kPumpCount];
    bool valve;
    bool filling;
    Cycle cycle;
    bool cycle_fault;     // el tope de 10 min ya no arma falla en vaciado ni en relleno
    NodeRun run;
    NodeHealth health;
};

class Controller {
public:
    Controller();
    /* Procesa una línea de consola; escribe respuesta (puede quedar vacía). */
    void on_line(const char *line, char *reply, size_t reply_len);
    Outputs step(const Inputs &in);
    const Outputs &last() const { return out_; }
    int fill_pump() const { return fill_pump_; }
    int filter_pump() const { return filter_pump_; }
    int drain_pump() const { return drain_pump_; }
    Cycle cycle() const { return cycle_; }
    bool auto_on() const { return auto_; }
    /* AUTO 0 o primera orden PUMP/HUMID: pasa a MANUAL. true si venía de automático. */
    bool enter_manual();
    bool humid_enabled() const { return humid_en_; }
    /* Carga de NVS. No marca el flag para volver a guardar. */
    void set_humid_enabled(bool on) { humid_en_ = on; }
    void mark_humid_dirty() { humid_dirty_ = true; }
    bool take_humid_dirty();
    /* Estado en una línea JSON (para STATUS y /api/state). */
    void status_json(char *buf, size_t len) const;
private:
    bool manual_[kPumpCount];
    bool valve_manual_;
    int fill_pump_, filter_pump_, drain_pump_;
    int turb_mild_, turb_high_;
    unsigned long filter_ms_;
    int drain_empty_mm_;
    unsigned long cycle_max_ms_;
    Cycle cycle_;
    unsigned long cycle_t0_;
    bool cycle_fault_;
    int turb_level_;            // 0 limpia, 1 media, 2 turbia
    unsigned long turb_since_;
    bool turb_tracking_;
    bool temp_out_on_ = false;          // temperatura fuera de 24–26, para no encender con un sample
    unsigned long temp_out_since_ = 0;
    bool empty_on_ = false;             // distancia ≥ vacío, sostenida
    unsigned long empty_since_ = 0;
    bool cota_on_ = false;              // distancia ≥ cota de llenado, sostenida
    unsigned long cota_since_ = 0;
    bool turb_bands_set_ = false;   // SET TURB ya no mueve bombas; las cotas fijas mandan
    bool turb_wait_ = false;        // cuenta de 10 min solo mientras la banda es turbia
    unsigned long turb_wait_t0_ = 0;
    bool role_set(int which, int idx);
    bool level_set_;
    int fill_above_mm_;
    int fill_below_mm_;
    bool filling_;
    bool fill_req_prev_ = false;   // pedido de llenado en el ciclo anterior
    unsigned long fill_req_t0_ = 0; // inicio del pedido (válvula abierta)
    bool valve_lag_ = false;       // bomba apagada, válvula aún abierta
    unsigned long valve_lag_t0_ = 0;
    void valve_reset() { fill_req_prev_ = false; valve_lag_ = false; }
    bool auto_ = false;            // AUTO 0 en cada encendido y cada reset. Solo RAM: NVS no lo restaura.
    float set_c_ = kTempSetDefaultC;
    bool humid_manual_ = false;
    bool humid_en_ = false;       // HUMIDEN: default apagado; sobrevive en NVS
    bool humid_dirty_ = false;
    Inputs last_in_{};
    Outputs out_;
};

}  // namespace aqua
