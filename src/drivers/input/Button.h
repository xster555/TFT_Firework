#pragma once
#include <stdint.h>

// Filter physical contacts before adding touch or latched PMU events.
class Button {
public:
  bool update(bool down, uint32_t now) {
    if (down != raw) {
      raw = down;
      changedAt = now;
    }
    if (now - changedAt >= 26) held = raw;
    return held;
  }

private:
  bool raw = false, held = false;
  uint32_t changedAt = 0;
};
