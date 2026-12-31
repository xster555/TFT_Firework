#include <cassert>
#include <cstdio>
#include "Preferences.h"
#include "boards/Board.h"
#include "ui/MenuController.h"

static bool menuMode;
void board::setMenuMode(bool active) { menuMode = active; }
static uint8_t sensitivity;
void input::setShakeLevel(uint8_t level) { sensitivity = level; }
#ifdef FW_AMOLED
static uint8_t brightness;
void FireworksDisplay::setBrightness(uint8_t value) { brightness = value; }
void FireworksDisplay::setRotation(uint8_t r) { TFT_eSPI::setRotation(r); }
void FireworksDisplay::pushRegion(int, int, int, int, uint16_t *, int) {}
#endif

int main() {
  using Store = Preferences;
  Store::bytes = {{"rotation", 2}, {"brightness", 99}, {"shake", 4}, {"showFps", 3}};
  Store::timers = {{"shellMs", 21}, {"dragonMs", 22}, {"meteorMs", 23}};
  Settings s = settings::load();
  assert(s.rotation == 3 && s.brightness == 208 && s.shake == 0 && !s.showFps);
  assert(s.shellMs == UINT32_MAX && s.dragonMs == 0 && s.meteorMs == 10000);
  settings::save(s);
  assert(Store::writes == 0);

#ifdef FW_AMOLED
  FireworksDisplay screen;
#else
  FireworksDisplay screen(320, 170);
#endif
  Fireworks scene;
  assert(scene.begin(screen));
#ifdef FW_T_EMBED_CC1101
  for (int top : {4, 18}) {
    scene.reserveBadge(270, top, 46, 10);
    for (int y = top; y < top + 10; ++y)
      std::fill_n(screen.pixels.begin() + y * 320 + 270, 46, 0x1234);
    scene.resumeAfterMenu();
    scene.launchDragon();
    for (int frame = 0; frame < 360; ++frame) {
      clockMs += 30;
      scene.update();
      for (int y = top; y < top + 10; ++y)
        for (int x = 270; x < 316; ++x)
          assert(screen.pixels[y * 320 + x] == 0x1234);
    }
    scene.reserveBadge(0, 0, 0, 0);
    scene.resumeAfterMenu();
    clockMs += 30;
    scene.update();
    assert(screen.pixels[top * 320 + 270] != 0x1234);
  }
#endif
  MenuController menu(screen, scene, s);
  InputEvents toggle, next, change, exitKey;
  toggle.toggleMenu = true;
#ifdef FW_HAS_ENCODER
  next.steps = 1;
  change.primaryClick = true;
  exitKey.secondaryClick = true;
#else
  next.primaryClick = true;
  change.secondaryClick = true;
  exitKey = toggle;
#endif
  auto send = [&](InputEvents e) {
    clockMs += 25;
    menu.update(e, clockMs);
    assert(menuMode == menu.isOpen());
  };

  TFT_eSprite::fail = true;
  send(toggle);
  assert(!menu.isOpen());
  TFT_eSprite::fail = false;
  send(toggle);
  assert(menu.isOpen());
  unsigned expectedWrites = 5;
#ifdef FW_HAS_ENCODER
  InputEvents reverse;
  reverse.steps = -1;
  send(reverse);
#ifdef FW_HAS_POWER_OFF
  InputEvents hold;
  hold.primaryHold = true;
  assert(menu.requestsPowerOff(hold));
  assert(!menu.requestsPowerOff(change));
  send(change);
  assert(menu.isOpen() && !s.showFps);
  hold.steps = 1;
  assert(!menu.requestsPowerOff(hold));
  hold.steps = 0;
  send(reverse);
  assert(!menu.requestsPowerOff(hold));
  send(reverse); // Battery -> FPS
#endif
  send(change);
  assert(s.showFps);
  send(change);
#ifdef FW_HAS_POWER_OFF
  send(next);
  send(next);
#endif
  send(next);
#endif
#ifdef FW_AMOLED
  send(change);
  assert(brightness == 255 && s.brightness == brightness);
  ++expectedWrites;
  send(next);
#endif
  send(change);
  assert(s.rotation == 1 && scene.rotation() == 1);
  send(next);
  send(change);
  assert(s.shellMs == 500);
  send(next);
  send(change);
  assert(s.dragonMs == 15000);
  send(next);
  send(change);
  assert(s.meteorMs == 15000);
#ifdef FW_HAS_SHAKE
  send(next);
  send(change);
  assert(s.shake == 1 && sensitivity == 1);
  ++expectedWrites;
#endif
#ifdef FW_HAS_RING
  send(next);
  assert(s.ringMode == 1 && s.ringLevel == 12);
  send(change);
  assert(s.ringMode == 2);
  send(next);
  send(change);
  assert(s.ringLevel == 32);
  expectedWrites += 2;
#endif
  send(next);
  send(change);
  assert(s.showFps && Store::writes == 0);
#ifdef FW_HAS_BATTERY
  assert(s.showBattery);
  send(next);
  send(change);
  assert(!s.showBattery && Store::writes == 0);
  ++expectedWrites;
#endif
  send(exitKey);
  assert(!menu.isOpen());
  settings::save(s);
  assert(Store::writes == expectedWrites);
  settings::save(s);
  assert(Store::writes == expectedWrites);
  Settings restored = settings::load();
  assert(restored.ringMode == s.ringMode && restored.ringLevel == s.ringLevel);
  assert(restored.showBattery == s.showBattery);
  assert(restored.showFps && restored.rotation == 1);
  assert(restored.shellMs == 500 && restored.dragonMs == 15000 && restored.meteorMs == 15000);
  assert(restored.brightness == s.brightness && restored.shake == s.shake);

  Store::writable = false;
  s.rotation = 3;
  settings::save(s);
  assert(Store::bytes.at("rotation") == 1);
  Store::writable = true;
  settings::save(s);
  assert(Store::bytes.at("rotation") == 3);
  assert(Store::writes == expectedWrites + 2);

  clockMs = UINT32_MAX - 100;
  send(toggle);
  menu.update({}, clockMs + 29999);
  assert(menu.isOpen());
  InputEvents held;
  held.busy = true;
  menu.update(held, clockMs + 30000);
  assert(menu.isOpen());
  menu.update({}, clockMs + 30000);
  assert(!menu.isOpen() && !menuMode);

  Store::available = false;
  s = settings::load();
  assert(!s.showFps && s.rotation == 3 && s.shellMs == UINT32_MAX);
  std::puts("Menu actions, timeout, presets and simulated NVS OK");
}
