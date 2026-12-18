#pragma once
/* Capa de interfaz de hardware. La lógica solo ve esta clase:
   - ESP32: src/hal_esp32.cpp (digitalWrite sobre los GPIO de pins.h)
   - native: FakeHal en test/ */
#include "aqua_logic.h"

namespace aqua {

enum class Act { Pump1, Pump2, Pump3, Valve };

class Hal {
public:
    virtual ~Hal() {}
    virtual void write(Act a, bool on) = 0;
};

inline void apply(Hal &hal, const Outputs &o) {
    hal.write(Act::Pump1, o.pump[0]);
    hal.write(Act::Pump2, o.pump[1]);
    hal.write(Act::Pump3, o.pump[2]);
    hal.write(Act::Valve, o.valve);  // GPIO14: humidificador de 12 V
}

inline void all_off(Hal &hal) {
    Outputs o{};
    apply(hal, o);
}

}  // namespace aqua
