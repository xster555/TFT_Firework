#pragma once
#include <stdint.h>
#include "boards/Board.h"

// Multiple events can coincide, e.g. the second click also launches a shell.
struct InputEvents {
  bool primaryClick = false, primaryDouble = false, primaryHold = false;
  bool secondaryClick = false, toggleMenu = false, busy = false;
  int steps = 0;
  bool secondaryHold = false, vortex = false;
  int16_t x = 0, y = 0;
  bool shake = false;
#ifdef FW_TRACE_INPUT
  bool tapArmed = false;
  uint32_t tapGap = 0;
#endif
};

class InputManager {
public:
  // Physical keys have already been debounced. Touch can be a single report.
  InputEvents update(uint32_t now, uint8_t physical, uint8_t touch,
                     bool power, bool inMenu, bool swapShowKeys);

private:
  struct Contact {
    bool held = false, longFired = false;
    uint32_t pressedAt = 0;
    bool update(bool down, uint32_t now, bool &click);
  } primary, secondary;
  bool rightTouch = false;
  uint32_t touchStart = 0;
  bool chord = false, tapArmed = false;
  uint32_t lastTap = 0;
};

namespace input {
InputEvents poll(bool inMenu, uint8_t rotation);
void setShakeLevel(uint8_t level);
void pollGestures(InputEvents &events);
}
