#pragma once
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>
using std::min;
using std::max;
inline uint32_t clockMs = 0, rng = 12345;
inline uint32_t millis() { return clockMs; }
inline uint32_t micros() { return clockMs * 1000; }
inline long random(long low, long high) {
  assert(high > low);
  rng = rng * 1664525u + 1013904223u;
  return low + (rng >> 8) % (high - low);
}

inline struct HostSerial {
  void println(const char *) {}
  template<class... Args> void printf(const char *, Args...) {}
} Serial;
