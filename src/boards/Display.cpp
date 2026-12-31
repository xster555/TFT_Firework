#include "Board.h"
#include "Display.h"

bool board::beginDisplay(FireworksDisplay &tft, uint8_t rotation, uint8_t brightness) {
#ifdef FW_AMOLED
  if (!tft.beginPanel(rotation)) {
    Serial.println("AMOLED initialization failed");
    return false;
  }
  tft.setBrightness(brightness);
#else
  tft.init();
  tft.setRotation(rotation);
  tft.fillScreen(TFT_BLACK);
#ifdef FW_HAS_SHARED_SPI
  digitalWrite(backlight, HIGH);
#endif
#endif
  return true;
}
