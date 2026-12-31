#include <cassert>
#include <cstdio>
#include "drivers/input/Button.h"
#include "services/InputManager.h"

int main() {
  Button button;
  assert(!button.update(true, 100));
  assert(!button.update(false, 119));
  assert(!button.update(true, 120));
  assert(!button.update(true, 145));
  assert(button.update(true, 146));
  assert(button.update(false, 150));
  assert(!button.update(false, 176));

  InputManager manager;
  auto poll = [&](uint32_t now, uint8_t keys, bool menu = false) {
    return manager.update(now, keys, 0, false, menu, false);
  };
  poll(0, 1);
  auto first = poll(50, 0);
  assert(first.primaryClick && !first.primaryDouble);
  poll(400, 1);
  auto second = poll(449, 0);
  assert(second.primaryClick && second.primaryDouble);
  poll(500, 1);
  assert(!poll(550, 0).primaryDouble);
  poll(900, 1);
  assert(!poll(950, 0).primaryDouble); // exactly 400 ms

  poll(1000, 1);
  assert(!poll(1900, 1).primaryHold);
  assert(poll(1901, 1).primaryHold);
  assert(!poll(1910, 1).primaryHold);
  assert(!poll(1920, 3).toggleMenu);
  assert(!poll(1930, 2).primaryClick);
  assert(!poll(3000, 2).secondaryClick);
  assert(!poll(3010, 0).secondaryClick);

  poll(3100, 1);
  assert(poll(3110, 3).toggleMenu);
  assert(!poll(3120, 3, true).toggleMenu);
  auto release = poll(3130, 1, true);
  assert(release.busy && !release.secondaryClick);
  assert(!poll(4200, 1, true).primaryHold);
  assert(!poll(4210, 0, true).primaryClick);

  InputManager waveshare;
  auto wave = [&](uint32_t now, uint8_t keys, uint8_t touch, bool menu = false, bool power = false) {
    return waveshare.update(now, keys, touch, power, menu, true);
  };
  wave(0, 1, 0);
  assert(wave(5, 0, 0).secondaryClick);
  wave(10, 2, 0);
  assert(wave(15, 0, 0).primaryClick);
  wave(20, 0, 1);
  assert(wave(25, 0, 0).primaryDouble);
  assert(!wave(30, 1, 1).toggleMenu); // physical plus opposite touch
  auto both = wave(40, 0, 0);
  assert(both.primaryClick && both.secondaryClick);
  assert(wave(50, 0, 0, false, true).toggleMenu);
  auto released = wave(60, 0, 0, true);
  assert(!released.primaryClick && !released.secondaryClick);
  wave(70, 1, 0, true);
  assert(wave(80, 0, 0, true).primaryClick);
  wave(90, 2, 0, true);
  assert(wave(100, 0, 0, true).secondaryClick);
  assert(wave(110, 3, 0, true).toggleMenu);
  wave(120, 0, 0);
  wave(130, 2, 0);
  assert(!wave(140, 0, 0).primaryDouble);
  wave(200, 0, 1, true);
  assert(wave(210, 0, 0, true).secondaryClick);
  wave(220, 0, 2, true);
  assert(wave(230, 0, 0, true).primaryClick);
  wave(300, 0, 2);
  assert(wave(449, 0, 0).secondaryClick);
  wave(500, 0, 2);
  assert(wave(650, 0, 2).vortex);
  assert(!wave(1500, 0, 2).secondaryHold);
  assert(!wave(1510, 0, 0).secondaryClick);
  wave(1600, 1, 0);
  assert(wave(2501, 1, 0).secondaryHold);
  assert(!wave(2510, 0, 0).secondaryClick);
  wave(2600, 0, 2);
  assert(wave(3600, 0, 2).vortex);
  auto power = wave(3610, 0, 2, false, true);
  assert(power.toggleMenu && !power.vortex);
  std::puts("Debounce, holds, double taps, chords, touch, PWR and key mapping OK");
}
