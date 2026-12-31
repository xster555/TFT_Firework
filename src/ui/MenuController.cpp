#include "MenuController.h"
#include "MenuView.h"

void MenuController::show() {
  int w = tft.width(), h = tft.height();
  menu::draw(menuScreen, w, h, selected, config);
  auto pixels = static_cast<uint16_t *>(menuScreen.getPointer());
#ifdef FW_AMOLED
  tft.pushRegion(0, 0, w, h, pixels, w);
#else
  bool oldSwap = tft.getSwapBytes();
  tft.setSwapBytes(false);
  tft.pushImage(0, 0, w, h, pixels);
  tft.setSwapBytes(oldSwap);
#endif
}

void MenuController::toggle() {
  if (open) {
    board::setMenuMode(false);
    menuScreen.deleteSprite();
    open = false;
    Serial.println("Menu closed");
  } else if (menuScreen.createSprite(tft.width(), tft.height())) {
#ifdef FW_HAS_CO5300
    tft.fpsOverlay = {};
    tft.batteryOverlay = {};
    fireworks.setVortex(false);
#endif
    selected = 0;
    board::setMenuMode(true);
    open = true;
    lastInput = millis();
    show();
    Serial.println("Menu opened");
  } else {
    Serial.println("Menu allocation failed");
  }
}

void MenuController::adjust() {
  switch (menu::items[selected]) {
#ifdef FW_AMOLED
    case menu::Item::Brightness:
      config.brightness = presets::next(presets::brightness, config.brightness);
      tft.setBrightness(config.brightness);
      break;
#endif
    case menu::Item::Rotation:
      if (fireworks.setRotation(config.rotation == 3 ? 1 : 3))
        config.rotation = fireworks.rotation();
      break;
    case menu::Item::AutoShell:
      config.shellMs = presets::next(presets::shells, config.shellMs);
      break;
    case menu::Item::AutoDragon:
      config.dragonMs = presets::next(presets::dragons, config.dragonMs);
      break;
    case menu::Item::Meteor:
      config.meteorMs = presets::next(presets::meteors, config.meteorMs);
      break;
#ifdef FW_HAS_SHAKE
    case menu::Item::Shake:
      config.shake = presets::next(presets::shake, config.shake);
      input::setShakeLevel(config.shake);
      break;
#endif
    case menu::Item::Battery: config.showBattery = !config.showBattery; break;
#ifdef FW_HAS_RING
    case menu::Item::RingMode:
      config.ringMode = presets::next(presets::ringModes, config.ringMode);
      break;
    case menu::Item::RingLevel:
      config.ringLevel = presets::next(presets::ringLevels, config.ringLevel);
      break;
#endif
    case menu::Item::Fps: config.showFps = !config.showFps; break;
    default: break;
  }
}

#ifdef FW_HAS_POWER_OFF
bool MenuController::requestsPowerOff(const InputEvents &events) const {
  return open && menu::items[selected] == menu::Item::PowerOff &&
         events.primaryHold && !events.steps && !events.toggleMenu && !events.secondaryClick;
}
#endif

void MenuController::update(const InputEvents &events, uint32_t now) {
  if (events.toggleMenu) {
    toggle();
    return;
  }
  if (!open) return;
#ifdef FW_HAS_ENCODER
  if (events.secondaryClick) {
    toggle();
    return;
  }
  int steps = events.steps;
  bool change = events.primaryClick;
#else
  int steps = events.primaryClick ? 1 : 0;
  bool change = events.secondaryClick;
#endif
  if (steps || change) {
    lastInput = now;
    const int count = menu::count;
    selected = (int(selected) + steps % count + count) % count;
    if (change) adjust();
    show();
  } else if (!events.busy && now - lastInput >= 30000) {
    toggle();
  }
}
