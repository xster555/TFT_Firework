#include "boards/Board.h"
#ifdef FW_HAS_RM67162
#include <Arduino_GFX_Library.h>
#include <Fireworks.h>

// LilyGO T-Display-S3 AMOLED 1.91", non-touch (CS, CLK, D0..D3).
static Arduino_ESP32QSPI bus(board::lcdCs, board::lcdClk, board::lcdD0, board::lcdD1,
                             board::lcdD2, board::lcdD3);
static Arduino_RM67162 panel(&bus, board::lcdReset, 3);

bool FireworksDisplay::beginPanel(uint8_t initialRotation) {
  pinMode(board::ledOrPower, OUTPUT);
  digitalWrite(board::ledOrPower, board::powerHigh ? HIGH : LOW);
  if (!panel.begin(80000000)) return false;
  setAttribute(PSRAM_ENABLE, true);
  setRotation(initialRotation);
  panel.fillScreen(0);
  return true;
}

void FireworksDisplay::setBrightness(uint8_t value) {
  bus.beginWrite();
  bus.writeC8D8(0x51, value);
  bus.endWrite();
}

void FireworksDisplay::setRotation(uint8_t r) {
  rotation = r & 3;
  panel.setRotation(rotation);
  _width = panel.width();
  _height = panel.height();
  resetViewport();
}

void FireworksDisplay::pushRegion(int x, int y, int w, int h,
                                  uint16_t *pixels, int stride) {
  // Batch cropped rows in internal RAM. Sprite bytes are already big-endian.
  alignas(4) static uint16_t block[4096];
  while (h > 0) {
    int rows = min(h, 4096 / w);
    for (int i = 0; i < rows; ++i)
      memcpy(block + i * w, pixels + i * stride, w * sizeof(uint16_t));
    panel.draw16bitBeRGBBitmap(x, y, block, w, rows);
    h -= rows;
    y += rows;
    if (h) pixels += rows * stride;
  }
}
#endif
