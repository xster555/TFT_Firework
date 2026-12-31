#include "boards/Board.h"
#ifdef FW_HAS_CST92XX
#include "CST92xx.h"
#include <Arduino.h>
#include <Wire.h>

namespace cst92xx {
constexpr uint8_t address = 0x5A;
// Waveshare 05_LVGL_Widgets configures SensorLib with setSwapXY(true) and
// setMirrorXY(true, false) on CO5300 MADCTL 0x36=0xA0 (our rotation 3),
// so native screen X = 479 - rawY and native screen Y = rawX.
// Flip invertNativeY to true if on-board serial logs show Y is inverted.
constexpr bool invertNativeY = false;

static volatile bool pending;
static Point currentPoint{};
static void IRAM_ATTR interrupt() { pending = true; }

static inline int clamp480(int v) {
  return v < 0 ? 0 : (v > 479 ? 479 : v);
}

static inline int mapScreenX(int rawY, uint8_t rotation) {
  return clamp480(rotation == 1 ? rawY : 479 - rawY);
}

static inline int mapScreenY(int rawX, uint8_t rotation) {
  int nativeY = invertNativeY ? (479 - rawX) : rawX;
  return clamp480(rotation == 1 ? (479 - nativeY) : nativeY);
}

void begin() {
  pinMode(board::touchIrq, INPUT_PULLUP);
  pinMode(board::touchReset, OUTPUT);
  digitalWrite(board::touchReset, LOW);
  delay(10);
  digitalWrite(board::touchReset, HIGH);
  delay(50);
  Wire.beginTransmission(address);
  if (Wire.endTransmission()) Serial.println("CST92xx unavailable");
  attachInterrupt(digitalPinToInterrupt(board::touchIrq), interrupt, FALLING);
}

Point point() { return currentPoint; }

uint8_t buttons(uint8_t rotation) {
  static uint8_t held = 0;
  static uint32_t lastReport = 0;
  if (pending) {
    pending = false;
    uint8_t command[] = {0xD0, 0x00, 0xAB};
    uint8_t data[15];
    Wire.beginTransmission(address);
    Wire.write(command, 2);
    if (!Wire.endTransmission(false) &&
        Wire.requestFrom(address, sizeof(data)) == sizeof(data)) {
      Wire.readBytes(data, sizeof(data));
      Wire.beginTransmission(address);
      Wire.write(command, 3);
      Wire.endTransmission();
      if (data[6] == 0xAB) {
        lastReport = millis();
        if (!(data[5] & 0x7F) || (data[0] & 15) != 6) {
          held = 0;
          currentPoint.active = false;
        } else {
          // SensorLib TouchDrvCST92xx.cpp parseFingerData:
          // rawX = (data[1] << 4) | (data[3] >> 4), rawY = (data[2] << 4) | (data[3] & 0x0F).
          int rawX = (data[1] << 4) | (data[3] >> 4);
          int rawY = (data[2] << 4) | (data[3] & 15);
          int x = mapScreenX(rawY, rotation);
          int y = mapScreenY(rawX, rotation);
          currentPoint = {int16_t(x), int16_t(y), true};
          if (!held) {
            // Lock the left/right zone on initial contact until release.
            held = x < 240 ? 1 : 2;
            Serial.printf("Touch raw X=%d Y=%d -> x=%d y=%d zone=%s\n",
                          rawX, rawY, x, y, held == 1 ? "left" : "right");
          }
        }
      }
    }
  }
  if (millis() - lastReport > 180) {
    held = 0;
    currentPoint.active = false;
  }
  return held;
}
} // namespace cst92xx
#endif
