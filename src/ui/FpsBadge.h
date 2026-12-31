#pragma once
#include <Fireworks.h>

class FpsBadge {
public:
  explicit FpsBadge(FireworksDisplay &display) : tft(display), fpsBadge(&display) {}
  void reset(bool &showFps);
  void draw();

private:
  FireworksDisplay &tft;
  TFT_eSprite fpsBadge;
  uint32_t fpsStart = 0, fpsFrames = 0;
};
