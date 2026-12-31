#pragma once
#include <stdint.h>

// Shake detection on the accelerometer vector magnitude.
//
// The board sits at an arbitrary tilt, so single-axis thresholds would drift
// with the viewing angle. |a| is 1 g at rest whatever the orientation, so
// dev = |a| - 1 g isolates dynamic acceleration and is tilt immune. Tilting
// the board does not change |a| either, so a future tilt feature cannot
// false-trigger this detector.
//
// A single bump (putting the board down, knocking the desk) produces one or
// two direction reversals. A deliberate shake produces four or more, so the
// detector counts reversals inside a sliding time window instead of
// thresholding a single peak.
class ShakeDetector {
public:
  // level: 0 = off, 1 = low, 2 = medium, 3 = high sensitivity.
  void configure(uint8_t level) {
    _level = level < 4 ? level : 0;
    reset();
  }

  void reset() {
    _state = 0;
    _count = 0;
    _lastStateAt = 0;
    _inRefractory = false;
    _refractoryStart = 0;
  }

  // Feed one sample. Returns true exactly once per detected shake.
  bool update(float dev, uint32_t now) {
    if (_level == 0) return false;
    if (_inRefractory) {
      if ((uint32_t)(now - _refractoryStart) < refractoryMs) return false;
      _inRefractory = false;
    }

    // Expire stale direction and reversal history outside the sliding window so
    // an isolated bump cannot splice onto a later motion.
    if (_state != 0 && (uint32_t)(now - _lastStateAt) > windowMs) {
      _state = 0;
      _count = 0;
    } else {
      pruneReversals(now);
    }

    const float posThreshold = positiveThresholdFor(_level);
    const float negThreshold = negativeThresholdFor(_level);
    const int8_t state = dev > posThreshold ? 1 : (dev < -negThreshold ? -1 : 0);

    // Only a full swing between opposite sides counts. Passing through zero
    // is not a reversal, which also acts as hysteresis around the threshold.
    if (state != 0) {
      if (_state != 0 && state != _state) {
        _reversals[_count++] = now;
        if (_count >= requiredReversals) {
          _lastFireReversals = _count;
          reset();
          _inRefractory = true;
          _refractoryStart = now;
          return true;
        }
      }
      _state = state;
      _lastStateAt = now;
    }
    return false;
  }

  uint8_t level() const { return _level; }
  uint8_t lastFireReversals() const { return _lastFireReversals; }

private:
  static constexpr uint32_t windowMs = 600;
  static constexpr uint32_t refractoryMs = 800;
  // A deliberate shake reverses direction four or more times inside the
  // window. Handling the board (picking it up to press a button) reached
  // three reversals, so four is the floor that rejects it.
  static constexpr uint8_t requiredReversals = 4;

  static float positiveThresholdFor(uint8_t level) {
    // Calibrated on hardware on 2026-12-27. Picking the board up produced
    // dev = -0.46 g, so every level stays above that with margin. Raising
    // the bar this way keeps a shake distinguishable from handling.
    static const float thresholds[4] = {0.0f, 1.30f, 0.90f, 0.65f};
    return thresholds[level];
  }

  static float negativeThresholdFor(uint8_t level) {
    // dev = |a| - 1 g has a physical floor of -1.0 g (|a| = 0), so a symmetric
    // -1.30 g threshold for low sensitivity is unreachable. Keep medium/high
    // symmetric and cap low at a physically reachable -0.90 g (|a| < 0.10 g),
    // still well above the -0.46 g handling bump.
    // TODO: Low-level negative threshold (-0.90 g) is not calibrated on hardware yet.
    static const float thresholds[4] = {0.0f, 0.90f, 0.90f, 0.65f};
    return thresholds[level];
  }

  void pruneReversals(uint32_t now) {
    uint8_t drop = 0;
    while (drop < _count && (uint32_t)(now - _reversals[drop]) > windowMs) {
      ++drop;
    }
    if (drop > 0) {
      for (uint8_t i = drop; i < _count; ++i) {
        _reversals[i - drop] = _reversals[i];
      }
      _count -= drop;
    }
  }

  uint8_t _level = 0;
  int8_t _state = 0;
  uint8_t _count = 0;
  uint8_t _lastFireReversals = 0;
  bool _inRefractory = false;
  uint32_t _lastStateAt = 0;
  uint32_t _refractoryStart = 0;
  uint32_t _reversals[requiredReversals] = {};
};
