#pragma once
/* Copiado de /workspace/pt/x/firmware/acuatico/src/pins.h
   PT_ACUATICO rev 1.0 (TECH-009). No usar GPIO5/18 ni los pinouts A/B. */
constexpr int kPinPump1 = 25;   // bomba 1, riel 6 V, IRLZ44N
constexpr int kPinPump2 = 26;   // bomba 2
constexpr int kPinPump3 = 27;   // bomba 3
constexpr int kPinValve = 14;   // electroválvula 12 V, IRLZ44N
constexpr int kPinDs18 = 4;
constexpr int kPinTurbidity = 36;  // ADC1, divisor 10k/20k
constexpr int kPinLevelRx = 16;
constexpr int kPinLevelTx = 17;

constexpr unsigned long kLevelBaud = 9600;
constexpr unsigned long kLogBaud = 115200;
constexpr unsigned long kControlMs = 1000;
constexpr unsigned long kDsWaitMs = 800;
constexpr int kWdtSeconds = 8;

