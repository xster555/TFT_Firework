#pragma once
#define FW_TRACE_INPUT
#define FW_TOUCH_MENU
#define FW_HAS_SHAKE
#define FW_HAS_I2C
#define FW_HAS_CO5300
#define FW_HAS_QMI8658
#define FW_HAS_CST92XX
#define FW_HAS_AXP2101
#define FW_HAS_BATTERY

namespace board {
constexpr int keyA = 18, keyB = 0;
constexpr const char *keyNameA = "GPIO18", *keyNameB = "BOOT";
constexpr int sda = 15, scl = 14;
constexpr int touchIrq = 11, touchReset = 40;
constexpr int lcdCs = 12, lcdClk = 38, lcdD0 = 4, lcdD1 = 5, lcdD2 = 6, lcdD3 = 7;
constexpr int lcdReset = 39;
constexpr bool swapShowKeys = true;
constexpr const char *hint = "L:FIRE 2x:DRAGON R:ALL HOLD R:VORTEX PWR:MENU";
} // namespace board
