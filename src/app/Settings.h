#pragma once
#include <stddef.h>
#include <stdint.h>

// Values are stored in NVS in their native units. Ordering only affects cycling.
namespace presets {
constexpr uint32_t shells[] = {UINT32_MAX, 500, 1000, 2000, 3000, 5000, 10000, 0};
constexpr uint32_t dragons[] = {0, 15000, 30000, 60000, 120000, 300000, 600000};
constexpr uint32_t meteors[] = {10000, 15000, 30000, 60000, 0, 2000, 3000, 5000};
constexpr uint8_t brightness[] = {26, 64, 128, 191, 208, 255};
constexpr uint8_t ringModes[] = {0, 1, 2, 3};
constexpr uint8_t ringLevels[] = {12, 32, 64};
constexpr uint8_t shake[] = {0, 1, 2, 3};

template<class T, size_t N>
size_t indexOf(const T (&values)[N], T value) {
  for (size_t i = 0; i < N; ++i)
    if (values[i] == value) return i;
  return N;
}

template<class T, size_t N>
T next(const T (&values)[N], T value) {
  return values[(indexOf(values, value) + 1) % N];
}

template<class T, size_t N>
T validOr(const T (&values)[N], T value, T fallback) {
  return indexOf(values, value) < N ? value : fallback;
}
} // namespace presets

struct Settings {
  uint8_t rotation = 3, brightness = 208, shake = 0;
  uint8_t ringMode = 1, ringLevel = presets::ringLevels[0];
  bool showFps = false;
  bool showBattery = true;
  uint32_t shellMs = presets::shells[0], dragonMs = presets::dragons[0];
  uint32_t meteorMs = presets::meteors[0];
};

namespace settings {
Settings load();
void save(const Settings &current);
}
