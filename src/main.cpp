#include <Arduino.h>
#include "app/App.h"

void setup() {
  app::begin();
}

void loop() {
  app::update();
}
