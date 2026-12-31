#pragma once
#include <Fireworks.h>

namespace ring {
void begin();
void turnOff();
void update(uint8_t mode, uint8_t level, uint16_t flash, bool preview,
            Fireworks::DragonCue dragon = {});
}
