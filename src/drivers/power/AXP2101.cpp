#include "boards/Board.h"
#ifdef FW_HAS_AXP2101
#include "AXP2101.h"
#include <Arduino.h>
#include <Wire.h>

namespace axp2101 {
constexpr uint8_t pmu = 0x34, enable2 = 0x41, status2 = 0x49, shortPress = 1 << 3;
static bool powerReady;

static int readReg(uint8_t reg) {
  Wire.beginTransmission(pmu);
  Wire.write(reg);
  if (Wire.endTransmission(false) || Wire.requestFrom(pmu, size_t(1)) != 1) return -1;
  return Wire.read();
}

static bool writeReg(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(pmu);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

// Preserve the power configuration and other interrupts, including long presses.
bool begin() {
  if (readReg(0x03) == 0x4A) {
    int mask = readReg(enable2);
    powerReady = mask >= 0 && writeReg(status2, shortPress) &&
                 writeReg(enable2, mask | shortPress);
  }
  return powerReady;
}

// AXP2101 STATUS1 bit 3 indicates a connected battery. Read the fuel
// gauge directly without changing charging or power management settings.
int batteryPercent() {
  int status = readReg(0x00);
  if (status < 0 || !(status & (1 << 3))) return -1;
  int percent = readReg(0xA4);
  return percent >= 0 && percent <= 100 ? percent : -1;
}

bool pollShortPress(uint32_t now) {
  // The status bit stays latched until acknowledged.
  static uint32_t lastPoll;
  if (!powerReady || now - lastPoll < 50) return false;
  lastPoll = now;
  int status = readReg(status2);
  return status >= 0 && (status & shortPress) && writeReg(status2, shortPress);
}
} // namespace axp2101
#endif
