#include "ds18.h"

uint8_t dallas_crc(const uint8_t *data, int length) {
    uint8_t crc = 0;
    for (int i = 0; i < length; ++i) {
        uint8_t in = data[i];
        for (int bit = 0; bit < 8; ++bit) {
            const uint8_t mix = (crc ^ in) & 0x01;
            crc >>= 1;
            if (mix) crc ^= 0x8C;
            in >>= 1;
        }
    }
    return crc;
}

bool ds18_decode(const uint8_t pad[9], float *celsius) {
    if (dallas_crc(pad, 8) != pad[8]) return false;
    const int16_t raw = static_cast<int16_t>(pad[0] | (pad[1] << 8));
    const float c = static_cast<float>(raw) / 16.0f;
    if (c < -55.0f || c > 125.0f) return false;
    if (celsius) *celsius = c;
    return true;
}

bool ds18_reading_plausible(float celsius) {
    if (celsius < -55.0f || celsius > 125.0f) return false;
    if (celsius <= -126.0f) return false;                 // -127 °C = desconectado
    if (celsius > 84.94f && celsius < 85.06f) return false; // 85 °C = reset / sin conversión
    return true;
}
