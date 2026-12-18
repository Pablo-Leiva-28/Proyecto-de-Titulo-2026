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
constexpr int kTurbMinValid = 50;            // PENDIENTE_VERIFICACION: ADC < 50 = sensor desconectado/corto
constexpr unsigned long kTurbPersistMs = 10000; // PENDIENTE_VERIFICACION: condición sostenida 10 s

enum class Cycle { Idle, Filtering, Draining, Refilling };
const char *cycle_name(Cycle c);
constexpr unsigned long kLevelTimeoutMs = 2000; // PENDIENTE_VERIFICACION (AE-04): solo arma la máquina de estados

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
};

struct Outputs {
    bool pump[kPumpCount];
    bool valve;
    bool filling;
    Cycle cycle;
    bool cycle_fault;     // timeout de vaciado/llenado: bloqueado hasta CLEAR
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
    int turb_level_;            // 0 claro, 1 leve, 2 alta (instantáneo)
    unsigned long turb_since_;
    bool turb_tracking_;
    bool role_set(int which, int idx);
    bool level_set_;
    int fill_above_mm_;
    int fill_below_mm_;
    bool filling_;
    Outputs out_;
};

}  // namespace aqua
