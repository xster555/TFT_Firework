#include "boards/Board.h"
#ifdef FW_HAS_ENCODER
#include <Arduino.h>
#include "Encoder.h"

namespace encoder {
using board::encoderA;
using board::encoderB;
static portMUX_TYPE encoderLock = portMUX_INITIALIZER_UNLOCKED;
static volatile int encoderEdges = 0;
static uint8_t previousAB;

static uint8_t IRAM_ATTR readAB() {
  return (digitalRead(encoderA) << 1) | digitalRead(encoderB);
}

// Capture edges even during a full menu redraw. Contact bounce cancels
// out as opposite transitions. Ignore jumps where both bits changed.
static void IRAM_ATTR encoderChanged() {
  portENTER_CRITICAL_ISR(&encoderLock);
  uint8_t ab = readAB();
  uint8_t changed = previousAB ^ ab;
  if (changed == 1 || changed == 2)
    encoderEdges += ((previousAB ^ (ab >> 1)) & 1) ? 1 : -1;
  previousAB = ab;
  portEXIT_CRITICAL_ISR(&encoderLock);
}

int takeSteps() {
  portENTER_CRITICAL(&encoderLock);
  int steps = encoderEdges / 4;
  encoderEdges -= steps * 4;
  portEXIT_CRITICAL(&encoderLock);
  return steps;
}

void begin() {
  pinMode(encoderA, INPUT_PULLUP);
  pinMode(encoderB, INPUT_PULLUP);
}

void setActive(bool active) {
  if (active) {
    encoderEdges = 0;
    previousAB = readAB();
    attachInterrupt(encoderA, encoderChanged, CHANGE);
    attachInterrupt(encoderB, encoderChanged, CHANGE);
  } else {
    detachInterrupt(encoderA);
    detachInterrupt(encoderB);
  }
}
} // namespace encoder
#endif
