#pragma once
#define FW_HAS_ENCODER
#define FW_HAS_POWER_OFF
#define FW_HAS_I2C
#define FW_HAS_BQ27220
#define FW_HAS_BATTERY
#define FW_HAS_RING
#define FW_HAS_SHARED_SPI

namespace board {
constexpr int sda = 8, scl = 18;
constexpr int ringPin = 14, ringCount = 8;
constexpr int keyA = 0, keyB = 6;
constexpr int powerEnable = 15, backlight = 21;
constexpr int radioCS = 12, cardCS = 13;
constexpr int encoderA = 4, encoderB = 5;
constexpr bool swapShowKeys = false;
constexpr const char *hint = "KNOB:FIRE 2x:DRAGON KEY:ALL HOLD:FAN BOTH:MENU";
} // namespace board
