#include "boards/Board.h"
#ifdef FW_HAS_RING
#include "Ring.h"
#include "RingEffect.h"
#include <Arduino.h>
#include <driver/rmt.h>

namespace ring {
static constexpr rmt_channel_t channel = RMT_CHANNEL_0;
static bool ready;
static rmt_item32_t data[24 * board::ringCount];

void begin() {
  rmt_config_t cfg = RMT_DEFAULT_CONFIG_TX(gpio_num_t(board::ringPin), channel);
  cfg.clk_div = 8; // 100 ns ticks
  ready = rmt_config(&cfg) == ESP_OK && rmt_driver_install(channel, 0, 0) == ESP_OK;
  if (!ready) Serial.println("RGB ring initialization failed");
}

void turnOff() {
  if (!ready) return;
  // Complete the last preview frame before reusing its asynchronous buffer.
  if (rmt_wait_tx_done(channel, pdMS_TO_TICKS(50)) != ESP_OK) return;
  delay(1);
  for (auto &pulse : data) {
    pulse.level0 = 1;
    pulse.duration0 = 4;
    pulse.level1 = 0;
    pulse.duration1 = 8;
  }
  rmt_write_items(channel, data, 24 * board::ringCount, true);
  delay(1);
}

void update(uint8_t mode, uint8_t level, uint16_t flash, bool preview, Fireworks::DragonCue dragon) {
  static bool sent;
  static uint32_t last, previous[board::ringCount];
  uint32_t now = millis();
  if (!ready || (sent && now - last < 25)) return;
  if (rmt_wait_tx_done(channel, 0) != ESP_OK) return;
  last = now;
  uint32_t rgb = 0;
  if (mode == 1) {
    if (preview) {
      unsigned fade = 255 - (now % 1024) / 4;
      rgb = fade * 0x010000 + (fade / 3) * 0x100;
    } else {
      rgb = ((flash & 0xf800u) << 8) | ((flash & 0x07e0u) << 5) | ((flash & 31u) << 3);
    }
  } else if (mode == 3) {
    rgb = 0xff842c;
  }

  bool changed = !sent;
  for (int i = 0; i < board::ringCount; ++i) {
    if (mode == 1 && !preview && (dragon.active || dragon.finale > 0))
      rgb = dragonPixel(dragon, i, board::ringCount);
    if (mode == 2) rgb = rainbow(now / 6 + i * 768 / board::ringCount);
    auto scale = [level](unsigned c) { return ((c & 255) * level + 127) / 255; };
    uint32_t grb = (scale(rgb >> 8) << 16) | (scale(rgb >> 16) << 8) | scale(rgb);
    changed |= grb != previous[i];
    previous[i] = grb;
  }
  if (!changed) return;

  // WS2812 transmits GRB, most significant bit first. Keep the buffer alive
  // while RMT sends asynchronously. The frame interval supplies the reset gap.
  int n = 0;
  for (uint32_t pixel : previous) {
    for (int bit = 23; bit >= 0; --bit) {
      auto &pulse = data[n++];
      pulse.level0 = 1;
      pulse.duration0 = pixel & (1u << bit) ? 8 : 4;
      pulse.level1 = 0;
      pulse.duration1 = 12 - pulse.duration0;
    }
  }
  sent = rmt_write_items(channel, data, n, false) == ESP_OK;
}
} // namespace ring
#endif
