#pragma once
#include <stdint.h>

namespace cst92xx {
struct Point {
  int16_t x, y;
  bool active;
};
Point point();
void begin();
uint8_t buttons(uint8_t rotation);
}
