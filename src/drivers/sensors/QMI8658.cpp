#include "boards/Board.h"
#ifdef FW_HAS_QMI8658
#include "QMI8658.h"
#include <Arduino.h>
#include <Wire.h>

namespace qmi8658 {
constexpr uint8_t address = 0x6B;
constexpr uint8_t regWhoAmI = 0x00;
constexpr uint8_t regCtrl1 = 0x02;
constexpr uint8_t regCtrl2 = 0x03;
constexpr uint8_t regCtrl7 = 0x08;
constexpr uint8_t regStatusInt = 0x2D;
constexpr uint8_t regAccel = 0x35;  // AX_L, six bytes through AZ_H

constexpr uint8_t whoAmIExpected = 0x05;
constexpr uint8_t ctrl1AddrAutoIncrement = 0x40;  // ADDR_AI, little-endian reads
// A_FS = 0b010 (±8 g) in bits 6:4, A_ODR = 0b0011 in bits 3:0.
constexpr uint8_t ctrl2Config = 0x23;
constexpr uint8_t ctrl7AccelEnable = 0x01;
constexpr uint8_t statusIntAvail = 0x01;

// ±8 g over a signed 16 bit sample.
constexpr float gPerCount = 8.0f / 32768.0f;

static bool ready = false;

static bool writeReg(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

static int readReg(uint8_t reg) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  if (Wire.endTransmission(false) || Wire.requestFrom(address, size_t(1)) != 1) return -1;
  return Wire.read();
}

bool begin() {
  const int who = readReg(regWhoAmI);
  if (who != whoAmIExpected) {
    Serial.printf("QMI8658 not found (WHO_AM_I 0x%02X), shake gesture off\n", who);
    return false;
  }
  if (!writeReg(regCtrl1, ctrl1AddrAutoIncrement) ||
      !writeReg(regCtrl2, ctrl2Config) ||
      !writeReg(regCtrl7, ctrl7AccelEnable)) {
    Serial.println("QMI8658 configuration failed, shake gesture off");
    return false;
  }
  ready = true;
  Serial.println("QMI8658 ready");
  return true;
}

bool readMagnitude(float &magnitude) {
  if (!ready) return false;
  // Skip until the chip has a fresh sample so the detector never sees the
  // same reading twice.
  const int status = readReg(regStatusInt);
  if (status < 0 || !(status & statusIntAvail)) return false;

  Wire.beginTransmission(address);
  Wire.write(regAccel);
  if (Wire.endTransmission(false) || Wire.requestFrom(address, size_t(6)) != 6) return false;
  uint8_t raw[6];
  Wire.readBytes(raw, sizeof(raw));

  const int16_t x = int16_t(raw[0] | (raw[1] << 8));
  const int16_t y = int16_t(raw[2] | (raw[3] << 8));
  const int16_t z = int16_t(raw[4] | (raw[5] << 8));
  const float ax = x * gPerCount, ay = y * gPerCount, az = z * gPerCount;
  magnitude = sqrtf(ax * ax + ay * ay + az * az);
  return true;
}
} // namespace qmi8658
#endif
