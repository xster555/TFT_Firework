#include "Board.h"
#include <Arduino.h>
#ifdef FW_HAS_I2C
#include <Wire.h>
#endif
#include "drivers/input/Encoder.h"
#include "drivers/input/CST92xx.h"
#include "drivers/power/AXP2101.h"
#include "drivers/sensors/QMI8658.h"

#ifdef FW_HAS_POWER_OFF
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#endif

namespace board {
#ifdef FW_HAS_POWER_OFF
static constexpr gpio_num_t wakePin = gpio_num_t(keyB);
static constexpr gpio_num_t rail = gpio_num_t(powerEnable);

bool prepareWake() {
  if (digitalRead(keyB) == LOW) return false;
  return esp_sleep_enable_ext0_wakeup(wakePin, 0) == ESP_OK;
}

void powerOff() {
  rtc_gpio_init(wakePin);
  rtc_gpio_set_direction(wakePin, RTC_GPIO_MODE_INPUT_ONLY);
  rtc_gpio_pulldown_dis(wakePin);
  rtc_gpio_pullup_en(wakePin);
  digitalWrite(backlight, LOW);
  digitalWrite(powerEnable, LOW);
  rtc_gpio_init(rail);
  rtc_gpio_set_direction(rail, RTC_GPIO_MODE_OUTPUT_ONLY);
  rtc_gpio_set_level(rail, 0);
  rtc_gpio_hold_en(rail);
  esp_deep_sleep_start();
}
#endif
void beginPower() {
#ifdef FW_HAS_POWER_OFF
  rtc_gpio_hold_dis(rail);
  rtc_gpio_deinit(rail);
  rtc_gpio_deinit(wakePin);
#endif
#ifdef FW_HAS_SHARED_SPI
  // Deselect the radio and SD card before the LCD takes the bus.
  pinMode(radioCS, OUTPUT);
  digitalWrite(radioCS, HIGH);
  pinMode(cardCS, OUTPUT);
  digitalWrite(cardCS, HIGH);
  pinMode(backlight, OUTPUT);
  digitalWrite(backlight, LOW);
  pinMode(powerEnable, OUTPUT);
  digitalWrite(powerEnable, HIGH);
#endif
#ifdef FW_HAS_ENCODER
  encoder::begin();
#endif
}

void beginInputs() {
#ifdef FW_HAS_I2C
  Wire.begin(sda, scl, 400000);
  Wire.setTimeOut(15);
#endif
#ifdef FW_HAS_CST92XX
  cst92xx::begin();
#endif
  pinMode(keyA, INPUT_PULLUP);
  pinMode(keyB, INPUT_PULLUP);
#ifdef FW_HAS_AXP2101
  bool powerReady = axp2101::begin();
#ifdef FW_TRACE_INPUT
  Serial.printf("Keys: %s, %s, PWR %s\n", keyNameA, keyNameB, powerReady ? "ready" : "unavailable");
#endif
#endif
#ifdef FW_HAS_QMI8658
  qmi8658::begin();
#endif
}

void setMenuMode(bool active) {
#ifdef FW_HAS_ENCODER
  encoder::setActive(active);
#endif
}
} // namespace board
