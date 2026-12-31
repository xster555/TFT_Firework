#pragma once
#include <cassert>
#include <cstdint>
#include <map>
#include <string>

struct Preferences {
  static inline std::map<std::string, uint8_t> bytes;
  static inline std::map<std::string, uint32_t> timers;
  static inline bool available = true, writable = true;
  static inline unsigned writes = 0;

  bool begin(const char *name, bool readOnly) {
    assert(std::string(name) == "fireworks" && !readOnly);
    return available;
  }
  uint8_t getUChar(const char *key, uint8_t fallback) {
    return bytes.count(key) ? bytes.at(key) : fallback;
  }
  uint32_t getUInt(const char *key, uint32_t fallback) {
    return timers.count(key) ? timers.at(key) : fallback;
  }
  size_t putUChar(const char *key, uint8_t value) {
    ++writes;
    if (!writable) return 0;
    bytes[key] = value;
    return 1;
  }
  size_t putUInt(const char *key, uint32_t value) {
    ++writes;
    if (!writable) return 0;
    timers[key] = value;
    return sizeof(value);
  }
};
