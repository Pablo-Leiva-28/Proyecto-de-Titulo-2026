#pragma once
#include <stdint.h>

/* CRC y decodificación iguales a aqua_logic del nodo acuático. */
uint8_t dallas_crc(const uint8_t *data, int length);
bool ds18_decode(const uint8_t pad[9], float *celsius);

/* Rechaza lecturas inválidas o reservadas del DS18B20:
   -127 °C (sensor ausente en DallasTemperature) y 85 °C (valor de reset
   tras energizar, o conversión no terminada). */
bool ds18_reading_plausible(float celsius);
