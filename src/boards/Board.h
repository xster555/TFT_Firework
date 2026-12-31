#pragma once

// PlatformIO selects one pin map. Drivers are gated by device capabilities.
#if defined(FW_WAVESHARE_216)
#include "Waveshare216.h"
#elif defined(FW_T_EMBED_CC1101)
#include "LilyGoTEmbed.h"
#elif defined(FW_AMOLED)
#include "LilyGoAmoled.h"
#else
#include "LilyGoTDisplay.h"
#endif

namespace board {
void beginPower();
#ifdef FW_HAS_POWER_OFF
bool prepareWake();
void powerOff();
#endif
void beginInputs();
void setMenuMode(bool active);
} // namespace board
