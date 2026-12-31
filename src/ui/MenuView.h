#pragma once
#include <stdint.h>
#include <stddef.h>
#include "boards/Board.h"
#include "app/Settings.h"
#include "MenuLabels.h"

namespace menu {
enum class Item { Brightness, Rotation, AutoShell, AutoDragon, Meteor, Shake, Fps, Battery, RingMode, RingLevel, PowerOff };
// List order controls navigation and pagination. Two items fit on each page.
static constexpr Item items[] = {
#ifdef FW_AMOLED
  Item::Brightness,
#endif
  Item::Rotation, Item::AutoShell, Item::AutoDragon, Item::Meteor,
#ifdef FW_HAS_SHAKE
  Item::Shake,
#endif
#ifdef FW_HAS_RING
  Item::RingMode, Item::RingLevel,
#endif
  Item::Fps,
#ifdef FW_HAS_BATTERY
  Item::Battery,
#endif
#ifdef FW_HAS_POWER_OFF
  Item::PowerOff,
#endif
};
static constexpr unsigned count = sizeof(items) / sizeof(items[0]);

inline const labels::Label &intervalLabel(uint32_t ms) {
  using namespace labels;
  switch (ms) {
    case UINT32_MAX: return randomPace;
    case 500: return halfSec;
    case 1000: return sec1;
    case 2000: return sec2;
    case 3000: return sec3;
    case 5000: return sec5;
    case 10000: return sec10;
    case 15000: return sec15;
    case 30000: return sec30;
    case 60000: return min1;
    case 120000: return min2;
    case 300000: return min5;
    case 600000: return min10;
    default: return off;
  }
}

template<size_t N>
const labels::Label &captionFor(const labels::Label *const (&captions)[N],
                                const uint8_t (&values)[N], uint8_t value) {
  size_t index = presets::indexOf(values, value);
  return *captions[index < N ? index : 0];
}

// Render only on menu changes. All colours passed to the sprite are native RGB565.
template<class Surface>
void draw(Surface &s, int w, int h, unsigned selected, const Settings &config) {
  using namespace labels;
  const bool wide = w >= 480;
  const int margin = wide ? 22 : 12, unit = wide ? 2 : 1;
  const uint16_t sky = 0x0843, panel = 0x10A6, focus = 0x1929;
  const uint16_t white = 0xF7BF, gold = 0xFE08, muted = 0xA59A, line = 0x29CD;
  auto text = [&](const Label &label, int x, int cy, uint16_t fg, uint16_t bg) {
    uint16_t palette[4];
    for (int i = 0; i <= 3; ++i) {
      int r = ((fg >> 11) * i + (bg >> 11) * (3-i)) / 3;
      int g = (((fg >> 5) & 63) * i + ((bg >> 5) & 63) * (3-i)) / 3;
      int b = ((fg & 31) * i + (bg & 31) * (3-i)) / 3;
      palette[i] = (r << 11) | (g << 5) | b;
    }
    for (int y = 0, p = 0; y < label.h; ++y) {
      for (int j = 0; j < label.w; ++j, ++p) {
        unsigned a = (uint8_t(label.data[p / 4]) >> (2 * (p % 4))) & 3;
        if (a) s.drawPixel(x+j, cy-label.h/2+y, palette[a]);
      }
    }
  };
  s.fillSprite(sky);
  const int head = wide ? 32 : 22;
  const int cx = margin + 9 * unit;
  // A small gold firework in the title bar.
  for (int a = -1; a <= 1; ++a) {
    for (int b = -1; b <= 1; ++b) {
      if (!a && !b) continue;
      int r = a && b ? 5 : 7;
      for (int t = 3; t <= r; ++t)
        s.fillRect(cx+a*t*unit, head+b*t*unit, unit, unit, gold);
      s.fillRect(cx+a*(r+2)*unit, head+b*(r+2)*unit, unit, unit, 0xFB86);
    }
  }
  s.fillCircle(cx, head, unit, white);
  text(title, cx + (wide ? 34 : 23), head, white, sky);
  for (unsigned i = 0; i < count; ++i)
    s.fillCircle(w-margin-5-(count-1-i)*(wide ? 17 : 12), head,
                 (i == selected ? 3 : 2), i == selected ? gold : line);

  const int top = wide ? 62 : 43, footer = wide ? 53 : 38;
  const int gap = wide ? 7 : 5, height = (h - top - footer - gap) / 2;
  for (unsigned index = selected / 2 * 2; index < count && index / 2 == selected / 2; ++index) {
    const int y = top + (index % 2) * (height + gap), mid = y + height/2;
    const bool active = index == selected;
    const uint16_t bg = active ? focus : panel, accent = active ? gold : muted;
    const int right = w-margin-(wide ? 20 : 13);
    s.fillRoundRect(margin, y, w-2*margin, height, 5*unit, bg);
    s.fillRoundRect(margin, mid-height/4, 2*unit+1, height/2, unit, active ? gold : line);
    int left = margin + (wide ? 24 : 14);
    switch (items[index]) {
#ifdef FW_AMOLED
      case Item::Brightness: {
        text(labels::brightness, left, mid, white, bg);
        static const Label *const captions[] = {
          &level10, &level25, &level50, &level75, &level82, &level100
        };
        const Label &caption = captionFor(captions, presets::brightness, config.brightness);
        text(caption, right-caption.w, mid, accent, bg);
        int x = left+132, length = right-82-x;
        int progress = (length*config.brightness+127)/255;
        s.fillRoundRect(x, mid-3, length, 6, 3, line);
        s.fillRoundRect(x, mid-3, progress, 6, 3, accent);
        s.fillCircle(x+progress, mid, 6, accent);
        break;
      }
#endif
      case Item::Rotation: {
        text(labels::rotation, left, mid, white, bg);
        const Label &value = config.rotation == 3 ? normal : flipped;
        text(value, right-value.w, mid, accent, bg);
        break;
      }
#ifdef FW_HAS_RING
      case Item::RingMode:
      case Item::RingLevel: {
        static const Label *const modes[] = {&off, &syncFlash, &rainbow, &warm};
        static const Label *const levels[] = {&shakeLow, &shakeMid, &shakeHigh};
        bool mode = items[index] == Item::RingMode;
        text(mode ? ringMode : ringLevel, left, mid, white, bg);
        const Label &value = mode ? captionFor(modes, presets::ringModes, config.ringMode)
                                  : captionFor(levels, presets::ringLevels, config.ringLevel);
        text(value, right-value.w, mid, accent, bg);
        break;
      }
#endif
#ifdef FW_HAS_POWER_OFF
      case Item::PowerOff:
        text(labels::powerOff, left, mid, white, bg);
        text(holdKnob, right-holdKnob.w, mid, accent, bg);
        break;
#endif
      case Item::Fps: {
        text(labels::showFps, left, mid, white, bg);
        const Label &value = config.showFps ? labels::enabled : labels::off;
        text(value, right-value.w, mid, accent, bg);
        break;
      }
      case Item::Meteor: {
        text(labels::meteor, left, mid, white, bg);
        const auto &caption = intervalLabel(config.meteorMs);
        text(caption, right-caption.w, mid, accent, bg);
        break;
      }
#ifdef FW_HAS_BATTERY
      case Item::Battery: {
        text(labels::showBattery, left, mid, white, bg);
        const Label &value = config.showBattery ? labels::enabled : labels::off;
        text(value, right-value.w, mid, accent, bg);
        break;
      }
#endif
#ifdef FW_HAS_SHAKE
      case Item::Shake: {
        text(labels::shake, left, mid, white, bg);
        static const Label *const captions[] = {&off, &shakeLow, &shakeMid, &shakeHigh};
        const Label &value = captionFor(captions, presets::shake, config.shake);
        text(value, right-value.w, mid, accent, bg);
        break;
      }
#endif
      case Item::AutoShell:
      case Item::AutoDragon: {
        bool isShell = items[index] == Item::AutoShell;
        text(isShell ? autoShell : autoDragon, left, mid, white, bg);
        const auto &caption = intervalLabel(isShell ? config.shellMs : config.dragonMs);
        text(caption, right-caption.w, mid, accent, bg);
        break;
      }
      default: break;
    }
  }
#ifdef FW_TOUCH_MENU
  s.setTextFont(1);
  s.setTextSize(2);
  s.setTextColor(muted, sky);
  s.drawString("PWR", 215, head-8);
  text(save, 260, head, muted, sky);
  text(adjust, w/4-adjust.w/2, h-footer/2, gold, sky);
  text(labels::select, 3*w/4-labels::select.w/2, h-footer/2, gold, sky);
  s.fillRect(w/2, h-footer/2-10, 1, 20, line);
#else
  auto key = [&](int x, const Label &button, const Label &action) {
    int y = h - footer/2, pad = wide ? 8 : 4;
    s.fillRoundRect(x, y-button.h/2-4, button.w+2*pad, button.h+8, 4, line);
    text(button, x+pad, y, white, line);
    text(action, x+button.w+3*pad, y, muted, sky);
  };
#ifdef FW_HAS_ENCODER
  key(margin, labels::turnKnob, labels::select);
  key(106, labels::pressKnob, adjust);
  key(w-margin-labels::sideKey.w-save.w-12, labels::sideKey, save);
#else
  key(margin, up, labels::select);
  key(wide ? 185 : 106, down, adjust);
  key(w-margin-both.w-save.w-(wide ? 24 : 12), both, save);
#endif
#endif
}
} // namespace menu
