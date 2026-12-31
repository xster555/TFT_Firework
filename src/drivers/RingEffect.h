#pragma once
#include <Fireworks.h>

namespace ring {
inline uint32_t rainbow(unsigned phase) {
  unsigned x = phase % 256, y = 255 - x;
  switch ((phase / 256) % 3) {
    case 0: return (y << 16) | (x << 8);
    case 1: return (y << 8) | x;
    default: return (x << 16) | y;
  }
}

inline uint32_t dragonPixel(Fireworks::DragonCue cue, int i, int count) {
  if (cue.finale > 0) {
    uint32_t color = rainbow(i * 768 / count + unsigned((1 - cue.finale) * 384));
    unsigned fade = unsigned(cue.finale * 256);
    auto dim = [fade](unsigned c) { return ((c & 255) * fade) >> 8; };
    return (dim(color >> 16) << 16) | (dim(color >> 8) << 8) | dim(color);
  }
  if (!cue.active) return 0;
  if (cue.gold) return 0xffbc28;

  // One lap per swim cycle, with two extra laps as the coil tightens.
  float head = count * (cue.phase / 6.2831853f + 2 * cue.coil * cue.coil);
  float gap = fmodf(head - i + count, float(count));
  // Blend up to the approaching head, then cool from gold to red behind it.
  float heat = gap > count - 1 ? gap - (count - 1) : fmaxf(0, 1 - gap / 5);
  unsigned red = unsigned(255 * heat);
  unsigned green = unsigned(192 * heat * heat * heat);
  return (red << 16) | (green << 8);
}
} // namespace ring
