#include "App.h"
#include "drivers/Ring.h"
#include "drivers/power/AXP2101.h"
#include <Arduino.h>
#include <esp_system.h>
#include <Fireworks.h>
#include "Settings.h"
#include "boards/Board.h"
#ifdef FW_HAS_BQ27220
#include "drivers/power/BQ27220.h"
#endif
#include "boards/Display.h"
#include "services/InputManager.h"
#include "ui/FpsBadge.h"
#include "ui/MenuController.h"

namespace app {
static FireworksDisplay tft;
static Fireworks fireworks;
static Settings config;
static FpsBadge badge(tft);
static MenuController menuController(tft, fireworks, config);
static bool ready = false;
static uint32_t frames = 0, mark = 0;

#ifdef FW_HAS_BATTERY
static TFT_eSprite batteryBadge(&tft);
#ifdef FW_HAS_BQ27220
static void updateBattery(bool force = false) {
  if (!config.showBattery) {
    if (force) {
      fireworks.reserveBadge(0, 0, 0, 0);
      batteryBadge.deleteSprite();
    }
    return;
  }
  static uint32_t lastPoll;
  uint32_t now = millis();
  if (force || now - lastPoll >= 5000) {
    lastPoll = now;
    static int previous = -2;
    int percent = bq27220::batteryPercent();
    if (percent < 0) Serial.println("Battery: --%");
    else Serial.printf("Battery: %d%%\n", percent);
    if (!force && percent == previous) return;
    if (!batteryBadge.created() && !batteryBadge.createSprite(46, 10)) return;
    constexpr uint16_t bg = 0x0843;
    uint16_t color = percent < 0 ? TFT_LIGHTGREY : percent <= 20 ? TFT_RED : TFT_GREEN;
    batteryBadge.fillSprite(bg);
    batteryBadge.drawRect(2, 1, 14, 8, color);
    batteryBadge.fillRect(16, 3, 2, 4, color);
    if (percent > 0) batteryBadge.fillRect(4, 3, (percent + 9) / 10, 4, color);
    char label[6] = " --%";
    if (percent >= 0) snprintf(label, sizeof(label), "%3d%%", percent);
    batteryBadge.setTextColor(color, bg);
    batteryBadge.drawString(label, 20, 1, 1);
    int x = tft.width() - 50, y = config.showFps ? 18 : 4;
    fireworks.reserveBadge(x, y, 46, 10);
    batteryBadge.pushSprite(x, y);
    previous = percent;
  }
}
#else
static constexpr int batteryW = 92, batteryH = 20;
static void updateBattery(bool force = false) {
  if (!config.showBattery) {
    if (force) {
      tft.batteryOverlay = {};
      batteryBadge.deleteSprite();
    }
    return;
  }
  static uint32_t lastPoll;
  static int previous = -2;
  uint32_t now = millis();
  if (!force && now - lastPoll < 5000) return;
  lastPoll = now;
  int percent = axp2101::batteryPercent();
  if (!force && percent == previous) return;
  if (!batteryBadge.created() && !batteryBadge.createSprite(batteryW, batteryH)) return;
  previous = percent;

  constexpr uint16_t bg = 0x0843;
  uint16_t color = percent < 0 ? TFT_LIGHTGREY : percent <= 20 ? TFT_RED : TFT_GREEN;
  batteryBadge.fillSprite(bg);
  batteryBadge.drawRect(4, 3, 26, 14, color);
  batteryBadge.fillRect(30, 7, 3, 6, color);
  if (percent > 0) batteryBadge.fillRect(6, 5, (percent * 22 + 99) / 100, 10, color);
  char label[6] = " --%";
  if (percent >= 0) snprintf(label, sizeof(label), "%3d%%", percent);
  batteryBadge.setTextFont(1);
  batteryBadge.setTextSize(2);
  batteryBadge.setTextColor(color, bg);
  batteryBadge.drawString(label, 40, 2);
  Serial.printf("Battery: %s\n", label);

  int x = tft.width() - batteryW - 4 - Fireworks::overlayInsetX;
  int y = 4 + Fireworks::overlayInsetY + (config.showFps ? batteryH + 4 : 0);
  auto *pixels = static_cast<uint16_t *>(batteryBadge.getPointer());
  tft.batteryOverlay = {x, y, batteryW, batteryH, pixels};
  tft.pushRegion(x, y, batteryW, batteryH, pixels, batteryW);
}
#endif
#endif

static void resetBadges() {
  badge.reset(config.showFps);
#ifdef FW_HAS_BATTERY
  updateBattery(true);
#endif
}

static void applyTimers() {
  fireworks.setAutoIntervals(config.shellMs, config.dragonMs);
  fireworks.setMeteorInterval(config.meteorMs);
}

void begin() {
  board::beginPower();
  Serial.begin(115200);
  delay(200);
  randomSeed(esp_random());
  board::beginInputs();
  config = settings::load();
#ifdef FW_HAS_RING
  ring::begin();
  ring::update(config.ringMode, config.ringLevel, 0, false);
#endif
  input::setShakeLevel(config.shake);
  if (!board::beginDisplay(tft, config.rotation, config.brightness)) return;
  if (!fireworks.begin(tft)) {
    Serial.println("Fireworks initialization failed. Check display dimensions and sprite memory.");
    return;
  }
  applyTimers();
  resetBadges();
  ready = true;
  fireworks.setHint(board::hint);
  Serial.printf("Fireworks ready: %dx%d  rotation %u  free heap %lu\n",
                tft.width(), tft.height(), fireworks.rotation(),
                (unsigned long)ESP.getFreeHeap());
}

static void salvo() {
  fireworks.finale(9);
  fireworks.dismissHint();
}

static void handleShow(const InputEvents &events) {
  if (events.primaryClick) {
    fireworks.launch();
    fireworks.dismissHint();
#ifdef FW_TRACE_INPUT
    Serial.println("Action: launch");
    Serial.printf("Tap: armed=%d gap=%lu ms\n", events.tapArmed ? 1 : 0,
                  (unsigned long)events.tapGap);
#endif
    if (events.primaryDouble) {
      fireworks.launchDragon();
#ifdef FW_TRACE_INPUT
      Serial.println("Action: launchDragon");
#endif
    }
  }
  if (events.secondaryClick) {
    salvo();
#ifdef FW_TRACE_INPUT
    Serial.println("Action: finale(9)");
#endif
  }
  if (events.secondaryHold && fireworks.launchRainbowFan()) fireworks.dismissHint();
#ifdef FW_HAS_CST92XX
  fireworks.setVortex(events.vortex, events.x, events.y);
  if (events.vortex) fireworks.dismissHint();
#endif
  if (events.shake) salvo();
  if (events.primaryHold) {
    fireworks.clearSky();
    fireworks.dismissHint();
#ifdef FW_TRACE_INPUT
    Serial.println("Action: clearSky");
#endif
  }
}

static void reportPerformance() {
  uint32_t now = millis();
  frames++;
  if (now - mark >= 2000) {
    Serial.printf("fps %.1f  particles %u  stars %u  dragon %u  bg %luus  draw %luus  push %luus  sky %dx%d\n",
                  frames * 1000.0f / (now - mark), (unsigned)fireworks.particleCount(),
                  (unsigned)fireworks.twinklingCount(),
                  (unsigned)fireworks.dragonActive(),
                  (unsigned long)fireworks.lastBackgroundUs(),
                  (unsigned long)fireworks.lastDrawUs(),
                  (unsigned long)fireworks.lastPushUs(),
                  fireworks.lastSkyW(), fireworks.lastSkyH());
    frames = 0;
    mark = now;
  }
}

void update() {
  if (!ready) return;
  bool wasOpen = menuController.isOpen();
  InputEvents events = input::poll(wasOpen, fireworks.rotation());
#ifdef FW_HAS_POWER_OFF
  if (menuController.requestsPowerOff(events) && board::prepareWake()) {
    settings::save(config);
    board::setMenuMode(false);
    Serial.println("Power off: press side key to wake");
    ring::turnOff();
    tft.writecommand(0x28); // ST7789 display off
    tft.writecommand(0x10); // Sleep in
    delay(120);
    board::powerOff();
    return;
  }
#endif
  menuController.update(events, millis());
  if (wasOpen != menuController.isOpen()) input::setShakeLevel(config.shake);
  if (wasOpen && !menuController.isOpen()) {
    resetBadges();
    settings::save(config);
    fireworks.resumeAfterMenu();
    applyTimers();
    mark = millis();
    if (events.secondaryClick) return;  // Consume the encoder board's exit key.
  }
  if (events.toggleMenu) {
    frames = 0;
    mark = millis();
  }
  if (menuController.isOpen()) {
#ifdef FW_HAS_RING
    ring::update(config.ringMode, config.ringLevel, 0, true);
#endif
    delay(1);
    return;
  }
  input::pollGestures(events);
  handleShow(events);
  fireworks.update();
#ifdef FW_HAS_RING
  ring::update(config.ringMode, config.ringLevel, fireworks.flashColor(), false, fireworks.dragonCue());
#endif
  if (config.showFps) badge.draw();
#ifdef FW_HAS_BATTERY
  updateBattery();
#endif
  reportPerformance();
}
} // namespace app
