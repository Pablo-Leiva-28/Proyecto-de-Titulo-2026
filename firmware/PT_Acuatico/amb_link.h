#pragma once
/* Caché del último reporte del nodo ambiental en el anfitrión acuático.
   Lógica pura (sin Arduino) para poder probarla en el PC. */
#include <stddef.h>
#include <stdint.h>

namespace aqua {

static const unsigned long kAmbStaleMs = 5000;   // > 5 s sin reporte => "sin_enlace"
static const size_t kAmbMaxJson = 480;

class AmbCache {
public:
    /* Guarda un reporte si es un JSON plano del nodo ambiental: empieza con
       {"node":"ambiental", termina en }, sin caracteres de control y < kAmbMaxJson. */
    bool store(const char *json, unsigned long now_ms);
    bool has() const { return has_; }
    uint32_t age_ms(unsigned long now_ms) const { return static_cast<uint32_t>(now_ms) - rx_ms_; }   // seguro ante desborde de millis()
    bool stale(unsigned long now_ms) const { return !has_ || age_ms(now_ms) > kAmbStaleMs; }
    /* Humedad del último reporte fresco, 0..100. Sin lectura, vieja o inválida: false. */
    bool humidity(float *pct, unsigned long now_ms) const;
    /* hum_set del mismo reporte fresco, 0..100. Sin campo o viejo: false. */
    bool hum_set(float *pct, unsigned long now_ms) const;
    /* Escribe el objeto "amb": último reporte + age_ms + link. Sin reporte: {"link":"sin_enlace","age_ms":-1}. */
    void to_json(char *buf, size_t n, unsigned long now_ms) const;
    /* Incorpora t_ext_prev_c, t_ext_hat_c y track_ext del anuncio corto PTF1 al
       último STATUS (PTA1). No refresca la edad. Si aún no hay STATUS, queda pendiente. */
    bool merge_forecast_json(const char *json, unsigned long now_ms);
private:
    char last_[kAmbMaxJson] = {0};
    char pending_fc_[96] = {0};
    uint32_t rx_ms_ = 0;   // millis() de 32 bits en el ESP32
    bool has_ = false;

    void apply_pending_forecast();
};

/* Lista blanca de órdenes reenviables al nodo ambiental (la misma del nodo). */
bool amb_cmd_allowed(const char *c);

}  // namespace aqua
