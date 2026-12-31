#pragma once
#define FW_HAS_RM67162

namespace board {
constexpr int keyA = 0, keyB = 21;
constexpr int lcdCs = 6, lcdClk = 47, lcdD0 = 18, lcdD1 = 7, lcdD2 = 48, lcdD3 = 5;
constexpr int lcdReset = 17, ledOrPower = 38;
#ifdef FW_AMOLED_V2
constexpr bool powerHigh = true;
#else
constexpr bool powerHigh = false;
#endif
constexpr bool swapShowKeys = false;
constexpr const char *hint = "UP:FIRE 2x:DRAGON DN:ALL HOLD DN:FAN BOTH:MENU";
} // namespace board
