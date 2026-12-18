#pragma once
/* Lógica pura del nodo ambiental/terrestre (sin Arduino). Compila para ESP32 y native.
   Base: /workspace/pt/x/firmware/terrestre/src/control.cpp (histéresis del ventilador).
   NUEVO en este entorno: lazo del PTC con enclavamiento "PTC solo con ventilador". */
#include <stdint.h>
#include <stddef.h>
#include "types.h"

namespace env {

/* ===== PLACEHOLDERS (no salen del informe ni del firmware; definir en banco) =====
   kHeatFanLeadMs: el ventilador P0 debe llevar este tiempo encendido antes de
   energizar el PTC.  kHeatFanPostMs: el ventilador sigue después de apagar el PTC
   para sacar el calor residual. Ambos PLACEHOLDER / PENDIENTE_VERIFICACION. */
constexpr unsigned long kHeatFanLeadMs = 2000;   // PLACEHOLDER
constexpr unsigned long kHeatFanPostMs = 30000;  // PLACEHOLDER
/* Antigüedad máxima de una lectura del SHT30 antes de declararla inválida. PLACEHOLDER. */
/* Umbrales CO2 del extractor (P1). PENDIENTE_VERIFICACION: valores provisorios. */
constexpr uint16_t kCo2OnPpmDefault = 1200;   // PENDIENTE_VERIFICACION
constexpr uint16_t kCo2OffPpmDefault = 1000;  // PENDIENTE_VERIFICACION
constexpr unsigned long kAirStaleMs = 5000;      // PLACEHOLDER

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

uint8_t sensirion_crc8(const uint8_t *data, int length);
/* Decodifica la respuesta de 6 bytes del SHT30 (T, CRC, RH, CRC). */
bool sht30_decode(const uint8_t raw[6], AirSample *out);
/* Decodifica los 9 bytes de read_measurement (0xEC05) del SCD41. */
bool scd41_decode(const uint8_t raw[9], Co2Sample *out);

struct Outputs {
    bool fan;        // P0, GPIO25
    bool fan2;       // P1 extracción, GPIO26, activo en HIGH; histéresis CO2 (SET CO2)
    bool heater;     // P2 PTC 50 W, GPIO27
    bool fan_demand;   // demanda de enfriamiento (histéresis)
    bool heat_demand;  // demanda de calefacción (histéresis)
    NodeRun run;
    NodeHealth health;
};

class Controller {
public:
    Controller();
    void on_line(const char *line, char *reply, size_t reply_len);
    Outputs step(const AirSample &air, const Co2Sample &co2, unsigned long now_ms);
    const Outputs &last() const { return out_; }
private:
    bool fan_set_, heat_set_;
    float fan_on_c_, fan_off_c_;
    float heat_on_c_, heat_off_c_;
    uint16_t co2_on_ppm_, co2_off_ppm_;
    bool co2_demand_;
    bool fan_demand_, heat_demand_;
    bool fan_was_on_;
    unsigned long fan_on_since_ms_;
    bool post_run_;
    unsigned long post_until_ms_;
    Outputs out_;
};

}  // namespace env
