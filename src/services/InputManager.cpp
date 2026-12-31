#include "InputManager.h"

bool InputManager::Contact::update(bool down, uint32_t now, bool &click) {
  if (held != down) {
    held = down;
    if (held) {
      pressedAt = now;
      longFired = false;
    } else {
      click = !longFired;
    }
  }
  if (held && !longFired && now - pressedAt > 900) {
    longFired = true;
    return true;
  }
  return false;
}

InputEvents InputManager::update(uint32_t now, uint8_t physical, uint8_t touch,
                                 bool power, bool inMenu, bool swapShowKeys) {
  InputEvents events;
  if (power && !physical) physical = 3;
  uint8_t keys = physical;
  if (swapShowKeys && !inMenu && (keys == 1 || keys == 2)) keys ^= 3;
  bool downKey = keys == 2;
  if (inMenu && (touch == 1 || touch == 2)) touch ^= 3;
  keys |= touch;

  if (!inMenu && !chord && touch == 2) {
    if (!rightTouch) touchStart = now;
    rightTouch = true;
    events.vortex = now - touchStart >= 150;
  } else {
    rightTouch = false;
  }

  events.primaryHold = primary.update(keys & 1, now, events.primaryClick);
  bool held = secondary.update(keys & 2, now, events.secondaryClick);
  events.secondaryHold = held && downKey && !inMenu && !events.vortex;
  if (events.vortex) secondary.longFired = true; // Consume release without a salvo.
  // Only physical keys or PWR can form a chord. Consume both releases.
  if (!chord && physical == 3 && !primary.longFired && (!secondary.longFired || events.vortex)) {
    chord = true;
    tapArmed = false;
    events.toggleMenu = true;
  }
  if (chord) {
    events.vortex = events.secondaryHold = false;
    events.primaryClick = events.secondaryClick = events.primaryHold = false;
    if (!keys) chord = false;
  }
  events.busy = keys != 0;
  if (events.primaryClick && !inMenu) {
#ifdef FW_TRACE_INPUT
    events.tapArmed = tapArmed;
    events.tapGap = tapArmed ? now - lastTap : 0;
#endif
    events.primaryDouble = tapArmed && now - lastTap < 400;
    tapArmed = !events.primaryDouble;
    lastTap = now;
  }
  return events;
}
