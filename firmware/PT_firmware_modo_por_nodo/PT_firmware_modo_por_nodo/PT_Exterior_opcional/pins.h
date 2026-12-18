#pragma once
/* Segunda placa PT_ACUATICO FINAL_1, usada solo como nodo de temperatura exterior.
   Mismos pines de la PCB: el DS18B20 sigue en GPIO 4. Las salidas de actuador
   se fuerzan a LOW al arrancar por si alguien soldó los MOSFET por error. */
constexpr int kPinPump1 = 25;
constexpr int kPinPump2 = 26;
constexpr int kPinPump3 = 27;
constexpr int kPinValve = 14;
constexpr int kPinDs18 = 4;
constexpr int kPinDs = kPinDs18;

constexpr unsigned long kLogBaud = 115200;
constexpr unsigned long kDsWaitMs = 800;     // conversión 12 bits ~750 ms
constexpr unsigned long kSampleMs = 5000;    // leer y reportar cada 5 s
constexpr int kWdtSeconds = 8;
