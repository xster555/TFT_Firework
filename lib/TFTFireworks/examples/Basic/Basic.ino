#include <Arduino.h>
#include <TFT_eSPI.h>
#include <Fireworks.h>

TFT_eSPI display;
Fireworks show;

void setup() {
  Serial.begin(115200);
  display.init();
  display.setRotation(1);
  if (!show.begin(display)) {
    Serial.println("Check display dimensions and available sprite memory");
    return;
  }
  show.launchDragon();
}

void loop() {
  show.update();
}
