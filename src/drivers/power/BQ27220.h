#pragma once
#include <Wire.h>

namespace bq27220 {
// TI BQ27220 TRM section 2.21, StateOfCharge(), little-endian.
inline int batteryPercent() {
  constexpr uint8_t address = 0x55;
  Wire.beginTransmission(address);
  Wire.write(0x2c);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(address, size_t(2), true) != 2) return -1;
  int low = Wire.read();
  int high = Wire.read();
  return high == 0 && low >= 0 && low <= 100 ? low : -1;
}
}
