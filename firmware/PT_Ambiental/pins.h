#pragma once
#include <stdint.h>
/* PT_AMBIENTAL FINAL_1 (pedido JLCPCB). Nombres de red IPC: GPIO_25/26/27/21/22.
   FAN1=25, FAN2=26, HEAT=27, SHT30/SCD41 en I²C 21/22. */
constexpr int kPinSda = 21;
constexpr int kPinScl = 22;
constexpr int kPinFan = 25;    // FAN 1 ventilador principal, Q1
constexpr int kPinFan2 = 26;   // FAN 2 extracción, Q2
constexpr int kPinHeat = 27;   // HEAT PTC 12 V 50 W, Q3; solo con FAN1 y PWM ≤70 %
constexpr uint8_t kSht30Addr = 0x44;
constexpr uint8_t kScd41Addr = 0x62;   // dirección fija del SCD4x (datasheet)

constexpr unsigned long kLogBaud = 115200;
constexpr unsigned long kControlMs = 1000;
constexpr unsigned long kShtWaitMs = 20;
constexpr unsigned long kScdPollMs = 5000;  // periodo de medición periódica del SCD4x (datasheet)
constexpr int kWdtSeconds = 8;
