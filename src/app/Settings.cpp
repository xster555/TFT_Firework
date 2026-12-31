#include "Settings.h"
#include "boards/Board.h"
#include <Arduino.h>
#include <Preferences.h>

namespace settings {
static Preferences nvs;
static bool ready;
static Settings saved;

Settings load() {
  Settings s;
  ready = nvs.begin("fireworks", false);
  if (!ready) {
    Serial.println("NVS unavailable, changes will not be saved");
  } else {
    uint8_t rotation = nvs.getUChar("rotation", s.rotation);
    if (rotation == 1 || rotation == 3) s.rotation = rotation;
#ifdef FW_HAS_BATTERY
    s.showBattery = nvs.getUChar("showBattery", 1) != 0;
#endif
#ifdef FW_HAS_RING
    s.ringMode = presets::validOr(presets::ringModes, nvs.getUChar("ringMode", s.ringMode), s.ringMode);
    s.ringLevel = presets::validOr(presets::ringLevels, nvs.getUChar("ringLevel", s.ringLevel), s.ringLevel);
#endif
    s.showFps = nvs.getUChar("showFps", 0) == 1;
#ifdef FW_AMOLED
    s.brightness = presets::validOr(presets::brightness, nvs.getUChar("brightness", s.brightness),
                                    s.brightness);
#endif
#ifdef FW_HAS_SHAKE
    s.shake = presets::validOr(presets::shake, nvs.getUChar("shake", s.shake), s.shake);
#endif
    s.shellMs = presets::validOr(presets::shells, nvs.getUInt("shellMs", s.shellMs), s.shellMs);
    s.dragonMs = presets::validOr(presets::dragons, nvs.getUInt("dragonMs", s.dragonMs), s.dragonMs);
    s.meteorMs = presets::validOr(presets::meteors, nvs.getUInt("meteorMs", s.meteorMs), s.meteorMs);
  }
  saved = s;
  return s;
}

static void saveByte(const char *key, uint8_t value, uint8_t &previous) {
  if (value == previous) return;
  bool ok = ready && nvs.putUChar(key, value) == 1;
  if (ok) previous = value;
  Serial.printf("%s -> %u (%s)\n", key, value, ok ? "saved" : "save failed");
}

static void saveTimer(const char *key, uint32_t ms, uint32_t &previous) {
  if (ms == previous) return;
  bool ok = ready && nvs.putUInt(key, ms) == sizeof(ms);
  if (ok) previous = ms;
  Serial.printf("%s -> %lu (%s)\n", key, (unsigned long)ms, ok ? "saved" : "save failed");
}

void save(const Settings &s) {
#ifdef FW_HAS_BATTERY
  if (s.showBattery != saved.showBattery) {
    if (ready && nvs.putUChar("showBattery", s.showBattery) == 1) saved.showBattery = s.showBattery;
    else Serial.println("Battery display setting save failed");
  }
#endif
#ifdef FW_HAS_RING
  saveByte("ringMode", s.ringMode, saved.ringMode);
  saveByte("ringLevel", s.ringLevel, saved.ringLevel);
#endif
  if (s.showFps != saved.showFps) {
    if (ready && nvs.putUChar("showFps", s.showFps) == 1) saved.showFps = s.showFps;
    else Serial.println("FPS setting save failed");
  }
#ifdef FW_HAS_SHAKE
  saveByte("shake", s.shake, saved.shake);
#endif
  saveTimer("shellMs", s.shellMs, saved.shellMs);
  saveTimer("dragonMs", s.dragonMs, saved.dragonMs);
  saveTimer("meteorMs", s.meteorMs, saved.meteorMs);
  saveByte("rotation", s.rotation, saved.rotation);
#ifdef FW_AMOLED
  saveByte("brightness", s.brightness, saved.brightness);
#endif
}
} // namespace settings
