#include "InputManager.h"
#include <Arduino.h>
#include "boards/Board.h"
#include "drivers/input/Button.h"
#include "drivers/input/Encoder.h"
#include "drivers/input/CST92xx.h"
#include "drivers/power/AXP2101.h"
#include "drivers/sensors/QMI8658.h"
#include "ShakeDetect.h"

namespace input {
static InputManager manager;
static Button keyA, keyB;
#ifdef FW_HAS_QMI8658
static ShakeDetector detector;
#endif

InputEvents poll(bool inMenu, uint8_t rotation) {
  uint32_t now = millis();
  uint8_t physical = (keyA.update(digitalRead(board::keyA) == LOW, now) ? 1 : 0)
                   | (keyB.update(digitalRead(board::keyB) == LOW, now) ? 2 : 0);
#ifdef FW_HAS_POWER_OFF
  // Ignore a held wake key until its first debounced release.
  static bool waitForRelease = digitalRead(board::keyB) == LOW;
  if (waitForRelease) {
    if (digitalRead(board::keyB) == HIGH && !(physical & 2)) waitForRelease = false;
    physical &= ~2;
  }
#endif
  bool power = false;
  uint8_t touch = 0;
#ifdef FW_TRACE_INPUT
  static uint8_t previous = 0;
  for (uint8_t bit = 1; bit <= 2; bit <<= 1) {
    if ((previous ^ physical) & bit)
      Serial.printf("Key %s %s at %lu ms\n", bit == 1 ? board::keyNameA : board::keyNameB,
                    physical & bit ? "pressed" : "released", (unsigned long)now);
  }
  previous = physical;
#endif
#ifdef FW_HAS_AXP2101
  power = axp2101::pollShortPress(now);
  if (power && !physical) Serial.printf("Key PWR short at %lu ms\n", (unsigned long)now);
#endif
#ifdef FW_HAS_CST92XX
  touch = cst92xx::buttons(rotation);
#endif
  InputEvents events = manager.update(millis(), physical, touch, power, inMenu, board::swapShowKeys);
#ifdef FW_HAS_CST92XX
  auto point = cst92xx::point();
  events.vortex &= point.active;
  events.x = point.x;
  events.y = point.y;
#endif
#ifdef FW_HAS_ENCODER
  if (inMenu) events.steps = encoder::takeSteps();
#endif
  return events;
}

void setShakeLevel(uint8_t level) {
#ifdef FW_HAS_QMI8658
  detector.configure(level);
#endif
}

void pollGestures(InputEvents &events) {
#ifdef FW_HAS_QMI8658
  uint32_t now = millis();
  if (!detector.level()) return;
  float magnitude;
  if (qmi8658::readMagnitude(magnitude) && detector.update(magnitude - 1.0f, now)) {
    Serial.printf("shake fired: dev=%.2f reversals=%u level=%u\n",
                  magnitude - 1.0f, detector.lastFireReversals(), detector.level());
    events.shake = true;
  }
#endif
}
} // namespace input
