#pragma once
/* PT_ACUATICO FINAL_1 (pedido JLCPCB). Nombres de red IPC: GPIO_25/26/27/14/4/16/17/36.
   No usar GPIO5/18 ni los pinouts A/B. */
constexpr int kPinPump1 = 25;   // filtrado, riel 6 V, IRLZ44N Q1
constexpr int kPinPump2 = 26;   // llenado, Q2
constexpr int kPinPump3 = 27;   // vaciado, Q3
constexpr int kPinValve = 14;   // humidificador 12 V: HIGH solo con HUMIDEN 1 y humedad válida bajo hum_set
constexpr int kPinDs18 = 4;     // DS18B20 OneWire
constexpr int kPinDs = kPinDs18;  // alias: el firmware original (sensors.cpp) usaba kPinDs
constexpr int kPinTurbidity = 36;  // ADC1 CH0, divisor 10k/15k (FINAL_1; no 10k/20k)
constexpr int kPinLevelRx = 16;    // A02YYUW UART2 RX
constexpr int kPinLevelTx = 17;    // A02YYUW UART2 TX

constexpr unsigned long kLevelBaud = 9600;
constexpr unsigned long kLogBaud = 115200;
constexpr unsigned long kControlMs = 1000;
constexpr unsigned long kDsWaitMs = 800;
constexpr int kWdtSeconds = 8;
