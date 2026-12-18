// Chip Wokwi personalizado: SHT30 (I2C 0x44), solo modo single-shot 0x24 0x00.
// Conversión y CRC según datasheet Sensirion SHT3x. Valores ajustables con sliders.
#include "wokwi-api.h"
#include <stdint.h>
#include <stdlib.h>

typedef struct {
  uint32_t temp_attr, hum_attr, fail_attr;
  uint8_t buf[6];
  int idx;
  uint8_t cmd[2];
  int cmd_n;
} chip_t;

static uint8_t crc8(const uint8_t *d, int n) {
  uint8_t c = 0xFF;
  for (int i = 0; i < n; i++) { c ^= d[i]; for (int b = 0; b < 8; b++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x31) : (uint8_t)(c << 1); }
  return c;
}

static void fill(chip_t *c) {
  float t = attr_read_float(c->temp_attr), h = attr_read_float(c->hum_attr);
  uint16_t tr = (uint16_t)((t + 45.0f) * 65535.0f / 175.0f);
  uint16_t hr = (uint16_t)(h * 65535.0f / 100.0f);
  c->buf[0] = tr >> 8; c->buf[1] = tr & 0xFF; c->buf[2] = crc8(c->buf, 2);
  c->buf[3] = hr >> 8; c->buf[4] = hr & 0xFF; c->buf[5] = crc8(c->buf + 3, 2);
  if (attr_read_float(c->fail_attr) > 0.5f) c->buf[2] ^= 0x5A;   // inyecta error de CRC
  c->idx = 0;
}

static bool on_connect(void *u, uint32_t addr, bool read) {
  chip_t *c = u; if (!read) c->cmd_n = 0; return true;
}
static uint8_t on_read(void *u) { chip_t *c = u; return c->idx < 6 ? c->buf[c->idx++] : 0xFF; }
static bool on_write(void *u, uint8_t d) {
  chip_t *c = u; if (c->cmd_n < 2) c->cmd[c->cmd_n++] = d;
  if (c->cmd_n == 2 && c->cmd[0] == 0x24 && c->cmd[1] == 0x00) fill(c);
  return true;
}
static void on_done(void *u) {}

void chip_init(void) {
  chip_t *c = calloc(1, sizeof(chip_t));
  c->temp_attr = attr_init_float("temperature", 20.0f);
  c->hum_attr = attr_init_float("humidity", 50.0f);
  c->fail_attr = attr_init_float("crcFail", 0.0f);
  fill(c);
  const i2c_config_t cfg = { .user_data = c, .address = 0x44, .scl = pin_init("SCL", INPUT), .sda = pin_init("SDA", INPUT),
    .connect = on_connect, .read = on_read, .write = on_write, .disconnect = on_done };
  i2c_init(&cfg);
}
