#include "FpsBadge.h"

#ifdef FW_AMOLED
static constexpr int fpsScale = 2;
#else
static constexpr int fpsScale = 1;
#endif
static constexpr int fpsW = 46 * fpsScale, fpsH = 10 * fpsScale;

void FpsBadge::reset(bool &showFps) {
  fpsFrames = 0;
  if (!showFps) {
    fpsBadge.deleteSprite();
    return;
  }
  if (!fpsBadge.createSprite(fpsW, fpsH)) {
    Serial.println("FPS badge allocation failed");
    showFps = false;
    return;
  }
  fpsBadge.setTextFont(1);
  fpsBadge.setTextSize(fpsScale);
  fpsBadge.setTextColor(0xFE08, 0x0843);
  fpsBadge.fillSprite(0x0843);
  fpsBadge.drawString("FPS  --", 2 * fpsScale, fpsScale);
  fpsStart = millis();
#ifdef FW_WAVESHARE_216
  tft.fpsOverlay = {tft.width() - fpsW - 4 - Fireworks::overlayInsetX,
                 4 + Fireworks::overlayInsetY, fpsW, fpsH,
                 static_cast<uint16_t *>(fpsBadge.getPointer())};
  tft.pushRegion(tft.fpsOverlay.x, tft.fpsOverlay.y, fpsW, fpsH,
                 static_cast<uint16_t *>(fpsBadge.getPointer()), fpsW);
#endif
}

void FpsBadge::draw() {
  uint32_t now = millis(), elapsed = now - fpsStart;
  ++fpsFrames;
#ifdef FW_WAVESHARE_216
  if (elapsed < 500) return;
#endif
  if (elapsed >= 500) {
    char buf[16];
    snprintf(buf, sizeof(buf), "FPS %3u", unsigned((fpsFrames * 1000 + elapsed / 2) / elapsed));
    fpsBadge.fillSprite(0x0843);
    fpsBadge.drawString(buf, 2 * fpsScale, fpsScale);
    fpsStart = now;
    fpsFrames = 0;
  }
  // The scene can overwrite this corner even between number changes.
  int x = tft.width() - fpsW - 4 - Fireworks::overlayInsetX;
#ifdef FW_AMOLED
  tft.pushRegion(x, 4 + Fireworks::overlayInsetY, fpsW, fpsH, static_cast<uint16_t *>(fpsBadge.getPointer()), fpsW);
#else
  fpsBadge.pushSprite(x, 4);
#endif
}
