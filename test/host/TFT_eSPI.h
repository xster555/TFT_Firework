#pragma once
#include <algorithm>
#include <vector>
#include "Arduino.h"

struct TFT_eSPI {
  int w, h;
  uint8_t rotation = 3;
  bool swap = true;
  std::vector<uint16_t> pixels;
#ifdef FW_WAVESHARE_216
  TFT_eSPI() : TFT_eSPI(480,480) {}
#else
  TFT_eSPI() : TFT_eSPI(536,240) {}
#endif
  TFT_eSPI(int width, int height) : w(width), h(height), pixels(w*h) {}
  int width() const { return w; }
  int height() const { return h; }
  uint8_t getRotation() const { return rotation; }
  void setRotation(uint8_t r) {
    if ((rotation ^ r) & 1) std::swap(w,h);
    rotation = r;
  }
  bool getSwapBytes() const { return swap; }
  void setSwapBytes(bool b) { swap = b; }
  void pushImage(int x, int y, int width, int height, uint16_t *src) {
    assert(!swap && x >= 0 && y >= 0 && width > 0 && height > 0);
    assert(x + width <= w && y + height <= h);
    for (int i = 0; i < height; ++i)
      std::copy_n(src + i*width, width, pixels.begin() + (y+i)*w + x);
  }
};

struct TFT_eSprite {
  static inline bool fail = false;
  std::vector<uint16_t> buffer;
  explicit TFT_eSprite(TFT_eSPI *) {}
  void *createSprite(int w, int h) {
    if (fail) return nullptr;
    buffer.resize(w*h);
    return buffer.data();
  }
  void deleteSprite() { buffer.clear(); }
  void fillSprite(uint16_t) {}
  void fillRoundRect(int, int, int, int, int, uint16_t) {}
  void fillRect(int, int, int, int, uint16_t) {}
  void fillCircle(int, int, int, uint16_t) {}
  void drawPixel(int, int, uint16_t) {}
  void setTextSize(int) {}
  void *getPointer() { return buffer.data(); }
  void setTextFont(int font) { assert(font == 1); }
  void setTextColor(uint16_t, uint16_t) {}
  void drawString(const char *, int, int) {} // Font rasterization belongs to TFT_eSPI.
};
