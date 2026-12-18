#pragma once
#include <stdint.h>
/* Copiado de /workspace/pt/x/firmware/terrestre/src/pins.h
   AMB-V1, GPIO propuestos (TECH-005). PENDIENTE_VERIFICACION hasta el silkscreen del lote. */
constexpr int kPinSda = 21;
constexpr int kPinScl = 22;
constexpr int kPinFan = 25;    // P0 ventilador
constexpr int kPinFan2 = 26;   // P1 extracción
constexpr int kPinHeat = 27;   // P2 PTC 12 V 50 W, solo con P0 encendido
constexpr uint8_t kSht30Addr = 0x44;
constexpr uint8_t kScd41Addr = 0x62;   // dirección fija del SCD4x (datasheet)

constexpr unsigned long kLogBaud = 115200;
constexpr unsigned long kControlMs = 1000;
constexpr unsigned long kShtWaitMs = 20;
constexpr unsigned long kScdPollMs = 5000;  // periodo de medición periódica del SCD4x (datasheet)
constexpr int kWdtSeconds = 8;
