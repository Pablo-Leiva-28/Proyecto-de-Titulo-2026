// Chip Wokwi personalizado: SCD41 (I2C 0x62). Comandos: 0x21B1 start periodic,
// 0x3F86 stop, 0xE4B8 get_data_ready, 0xEC05 read_measurement. Formato y CRC
// según datasheet Sensirion SCD4x. Sin tiempos internos: siempre hay dato listo.
#include "wokwi-api.h"
#include <stdint.h>
#include <stdlib.h>

typedef struct {
  uint32_t co2_attr, temp_attr, hum_attr;
  uint8_t buf[9];
  int len, idx;
  uint8_t cmd[2];
  int cmd_n;
  bool running;
} chip_t;

static uint8_t crc8(const uint8_t *d, int n) {
  uint8_t c = 0xFF;
  for (int i = 0; i < n; i++) { c ^= d[i]; for (int b = 0; b < 8; b++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x31) : (uint8_t)(c << 1); }
  return c;
}
static void put(chip_t *c, int w, uint16_t v) {
  c->buf[w * 3] = v >> 8; c->buf[w * 3 + 1] = v & 0xFF; c->buf[w * 3 + 2] = crc8(c->buf + w * 3, 2);
}
static void command(chip_t *c, uint16_t cmd) {
  c->idx = 0; c->len = 0;
  switch (cmd) {
    case 0x21B1: c->running = true; break;
    case 0x3F86: c->running = false; break;
    case 0xE4B8: put(c, 0, c->running ? 0x8006 : 0x8000); c->len = 3; break;
    case 0xEC05: {
      float t = attr_read_float(c->temp_attr), h = attr_read_float(c->hum_attr);
      put(c, 0, (uint16_t)attr_read_float(c->co2_attr));
      put(c, 1, (uint16_t)((t + 45.0f) * 65535.0f / 175.0f));
      put(c, 2, (uint16_t)(h * 65535.0f / 100.0f));
      c->len = 9; break;
    }
  }
}
static bool on_connect(void *u, uint32_t a, bool read) { chip_t *c = u; if (!read) c->cmd_n = 0; return true; }
static uint8_t on_read(void *u) { chip_t *c = u; return c->idx < c->len ? c->buf[c->idx++] : 0xFF; }
static bool on_write(void *u, uint8_t d) {
  chip_t *c = u; if (c->cmd_n < 2) c->cmd[c->cmd_n++] = d;
  if (c->cmd_n == 2) command(c, (uint16_t)((c->cmd[0] << 8) | c->cmd[1]));
  return true;
}
static void on_done(void *u) {}

void chip_init(void) {
  chip_t *c = calloc(1, sizeof(chip_t));
  c->co2_attr = attr_init_float("co2", 800.0f);
  c->temp_attr = attr_init_float("temperature", 20.0f);
  c->hum_attr = attr_init_float("humidity", 50.0f);
  const i2c_config_t cfg = { .user_data = c, .address = 0x62, .scl = pin_init("SCL", INPUT), .sda = pin_init("SDA", INPUT),
    .connect = on_connect, .read = on_read, .write = on_write, .disconnect = on_done };
  i2c_init(&cfg);
}
