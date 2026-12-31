#pragma once
#include <Fireworks.h>
#include "app/Settings.h"
#include "services/InputManager.h"

class MenuController {
public:
  MenuController(FireworksDisplay &display, Fireworks &scene, Settings &settings)
      : tft(display), fireworks(scene), config(settings), menuScreen(&display) {}
#ifdef FW_HAS_POWER_OFF
  bool requestsPowerOff(const InputEvents &events) const;
#endif
  bool isOpen() const { return open; }
  void update(const InputEvents &events, uint32_t now);

private:
  void show();
  void toggle();
  void adjust();
  FireworksDisplay &tft;
  Fireworks &fireworks;
  Settings &config;
  TFT_eSprite menuScreen;
  bool open = false;
  unsigned selected = 0;
  uint32_t lastInput = 0;
};
