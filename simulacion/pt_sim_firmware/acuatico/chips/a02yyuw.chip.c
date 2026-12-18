// Chip Wokwi personalizado: A02YYUW en modo UART automático (9600 8N1).
// Trama: 0xFF, H, L, SUM (SUM = (0xFF+H+L) & 0xFF), la misma que valida el firmware.
// Periodo de emisión y rango: ajustables; NO son especificación verificada del sensor.
#include "wokwi-api.h"
#include <stdint.h>
#include <stdlib.h>

typedef struct {
  uart_dev_t uart;
  uint32_t dist_attr, period_attr, mute_attr, badsum_attr;
  timer_t timer;
} chip_t;

static void on_timer(void *u) {
  chip_t *c = u;
  if (attr_read_float(c->mute_attr) < 0.5f) {
    uint16_t mm = (uint16_t)attr_read_float(c->dist_attr);
    uint8_t f[4] = {0xFF, (uint8_t)(mm >> 8), (uint8_t)(mm & 0xFF), 0};
    f[3] = (uint8_t)((0xFF + f[1] + f[2]) & 0xFF);
    if (attr_read_float(c->badsum_attr) > 0.5f) f[3] ^= 0x01;
    uart_write(c->uart, f, 4);
  }
  timer_start(c->timer, (uint32_t)attr_read_float(c->period_attr) * 1000, false);
}

void chip_init(void) {
  chip_t *c = calloc(1, sizeof(chip_t));
  c->dist_attr = attr_init_float("distance", 500.0f);
  c->period_attr = attr_init_float("periodMs", 100.0f);
  c->mute_attr = attr_init_float("mute", 0.0f);
  c->badsum_attr = attr_init_float("badSum", 0.0f);
  const uart_config_t ucfg = { .user_data = c, .rx = pin_init("RX", INPUT), .tx = pin_init("TX", OUTPUT), .baud_rate = 9600 };
  c->uart = uart_init(&ucfg);
  const timer_config_t tcfg = { .callback = on_timer, .user_data = c };
  c->timer = timer_init(&tcfg);
  timer_start(c->timer, 100000, false);
}
