#pragma once
#include <stdint.h>

namespace axp2101 {
bool begin();
int batteryPercent();
bool pollShortPress(uint32_t now);
}
