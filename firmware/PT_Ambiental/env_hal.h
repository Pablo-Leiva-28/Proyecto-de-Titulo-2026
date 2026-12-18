#pragma once
/* Capa de interfaz de hardware del nodo ambiental. ESP32: src/main.cpp; native: FakeHal. */
#include "env_logic.h"

namespace env {

enum class Act { Fan, Fan2, Heater };

class Hal {
public:
    virtual ~Hal() {}
    virtual void write(Act a, bool on) = 0;
};

/* Orden de escritura seguro: al apagar, PTC primero; al encender, ventilador primero.
   Además vuelve a imponer el enclavamiento por si alguien arma Outputs a mano. */
inline void apply(Hal &hal, const Outputs &o) {
    const bool heater = o.heater && o.fan;
    if (!heater) hal.write(Act::Heater, false);
    hal.write(Act::Fan, o.fan);
    hal.write(Act::Fan2, o.fan2);
    if (heater) hal.write(Act::Heater, true);
}

inline void all_off(Hal &hal) {
    hal.write(Act::Heater, false);
    hal.write(Act::Fan, false);
    hal.write(Act::Fan2, false);
}

}  // namespace env
