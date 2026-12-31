// Host check for the shake detector. Build from the repository root:
//   cl /nologo /std:c++17 /EHsc /I src /Fe test\host\shake_check.exe test\host\shake_check.cpp
//   g++ -std=c++17 -I src -o shake_check test/host/shake_check.cpp
#include <cstdio>
#include <limits>
#include "services/ShakeDetect.h"

static int failures = 0;

static void check(bool ok, const char *what) {
  if (!ok) { ++failures; std::printf("FAIL: %s\n", what); }
}

// Feed alternating samples above the threshold and report whether it fired.
static bool runAlternating(ShakeDetector &d, int crossings, uint32_t stepMs,
                           float posAmp, float negAmp, uint32_t startMs = 0) {
  uint32_t now = startMs;
  bool fired = false;
  for (int i = 0; i < crossings; ++i) {
    now += stepMs;
    if (d.update(i % 2 ? -negAmp : posAmp, now)) fired = true;
  }
  return fired;
}

static bool runAlternating(ShakeDetector &d, int crossings, uint32_t stepMs,
                           float amplitude) {
  return runAlternating(d, crossings, stepMs, amplitude, amplitude);
}

int main() {
  // 1. Level 0 never fires, whatever the input.
  {
    ShakeDetector d;
    d.configure(0);
    check(!runAlternating(d, 12, 20, 0.75f), "level 0 must never fire");
  }

  // 2. A resting board never fires.
  {
    ShakeDetector d;
    d.configure(3);
    uint32_t now = 0;
    bool fired = false;
    for (int i = 0; i < 200; ++i) {
      now += 20;
      if (d.update(0.02f * (i % 3 - 1), now)) fired = true;
    }
    check(!fired, "resting board must never fire");
  }

  // 3. A single bump with one rebound is not a shake.
  {
    ShakeDetector d;
    d.configure(3);
    uint32_t now = 0;
    bool fired = false;
    const float samples[] = {1.2f, 0.1f, -0.9f, 0.05f, 0.0f, 0.0f};
    for (float dev : samples) {
      now += 20;
      if (d.update(dev, now)) fired = true;
    }
    check(!fired, "single bump must not fire");
  }

  // 4. Five alternating crossings are four reversals, a shake.
  {
    ShakeDetector d;
    d.configure(3);
    check(runAlternating(d, 5, 20, 0.75f), "four reversals must fire");
  }

  // 5. Reversals spread wider than the 600 ms window never accumulate.
  {
    ShakeDetector d;
    d.configure(3);
    check(!runAlternating(d, 12, 700, 0.75f), "slow reversals must not fire");
  }

  // 6. The refractory period suppresses a second shake.
  {
    ShakeDetector d;
    d.configure(3);
    uint32_t now = 0;
    int fires = 0;
    for (int i = 0; i < 40; ++i) {
      now += 20;
      if (d.update(i % 2 ? -0.75f : 0.75f, now)) ++fires;
    }
    check(fires == 1, "a continuous shake must fire once inside the refractory window");
  }

  // 7. A lower sensitivity level ignores what a higher one accepts.
  {
    ShakeDetector low, high;
    low.configure(1);
    high.configure(3);
    const bool lowFired = runAlternating(low, 8, 20, 0.75f);
    const bool highFired = runAlternating(high, 8, 20, 0.75f);
    check(highFired && !lowFired, "0.75 g must pass high and fail low");
  }

  // 8. lastFireReversals reports the count that triggered the shake.
  {
    ShakeDetector d;
    d.configure(3);
    runAlternating(d, 5, 20, 0.75f);
    check(d.lastFireReversals() == 4, "lastFireReversals must report 4");
  }

  // 9. A handling bump must not look like a shake at any sensitivity level.
  //    Picking the board up measured dev = -0.46 g on 2026-12-27, and the
  //    old thresholds turned that into a nine shell salvo over the show.
  {
    const float handling[] = {-0.46f, 0.10f, 0.38f, -0.44f, 0.20f, -0.40f, 0.42f, -0.10f};
    const char *names[3] = {"low", "medium", "high"};
    for (uint8_t level = 1; level <= 3; ++level) {
      ShakeDetector d;
      d.configure(level);
      uint32_t now = 0;
      bool fired = false;
      for (float dev : handling) {
        now += 20;
        if (d.update(dev, now)) fired = true;
      }
      if (fired) {
        ++failures;
        std::printf("FAIL: a 0.46 g handling bump must not fire at %s\n", names[level - 1]);
      }
    }
  }

  // 10. Every active sensitivity level must be physically reachable (dev >= -1 g).
  {
    const char *names[3] = {"low", "medium", "high"};
    for (uint8_t level = 1; level <= 3; ++level) {
      ShakeDetector d;
      d.configure(level);
      // +1.45 g / -0.95 g corresponds to |a| = 2.45 g / 0.05 g (reachable).
      if (!runAlternating(d, 5, 60, 1.45f, 0.95f)) {
        ++failures;
        std::printf("FAIL: physically reachable shake must fire at %s\n", names[level - 1]);
      }
    }
    ShakeDetector low, med, high;
    low.configure(1);
    med.configure(2);
    high.configure(3);
    check(runAlternating(high, 5, 60, 1.00f, 0.95f) &&
              runAlternating(med, 5, 60, 1.00f, 0.95f) &&
              !runAlternating(low, 5, 60, 1.00f, 0.95f),
          "+1.00/-0.95 g must pass high and medium, fail low");
  }

  // 11. Four reversals must occur within the 600 ms sliding window, not merely
  //     within 600 ms of each adjacent reversal.
  {
    ShakeDetector slow;
    slow.configure(3);
    // Adjacent gap is 250 ms (< 600 ms), but 4 reversals span 750 ms (> 600 ms).
    check(!runAlternating(slow, 20, 250, 0.80f),
          "250 ms alternating swings must not fire");

    ShakeDetector justSlow;
    justSlow.configure(3);
    // 4 reversals span 3 * 201 = 603 ms > 600 ms.
    check(!runAlternating(justSlow, 20, 201, 0.80f),
          "201 ms alternating swings must not fire");

    ShakeDetector boundary;
    boundary.configure(3);
    // 4 reversals at 400, 600, 800, 1000 span exactly 600 ms.
    check(runAlternating(boundary, 5, 200, 0.80f),
          "4 reversals spanning exactly 600 ms must fire");

    ShakeDetector burstAfterSlow;
    burstAfterSlow.configure(3);
    const struct { uint32_t t; float dev; } seq[] = {
      {0, -0.80f}, {100, 0.80f}, {500, -0.80f}, {650, 0.80f}, {750, -0.80f}, {850, 0.80f}
    };
    bool fired = false;
    uint32_t firedAt = 0;
    for (const auto &s : seq) {
      if (burstAfterSlow.update(s.dev, s.t)) { fired = true; firedAt = s.t; }
    }
    check(fired && firedAt == 850,
          "slow lead-in must expire so only 4 reversals inside 600 ms fire");

    // A stale crossing > 600 ms ago must not splice onto 3 later reversals.
    ShakeDetector stale;
    stale.configure(3);
    check(!stale.update(0.80f, 0), "initial crossing must not fire");
    check(!stale.update(-0.80f, 1000), "stale crossing must expire");
    check(!stale.update(0.80f, 1050), "reversal 1 after stale must not fire");
    check(!stale.update(-0.80f, 1100), "reversal 2 after stale must not fire");
    check(!stale.update(0.80f, 1150), "3 reversals after stale must not fire");
  }

  // 12. Time wraparound and long uptime (> 24.85 days) must keep detection and
  //     the 800 ms refractory period working cleanly.
  {
    constexpr uint32_t halfWrap = 0x80000000u;
    constexpr uint32_t maxU32 = std::numeric_limits<uint32_t>::max();

    // Fresh detector at uptime >= 2^31 ms must not be stuck in refractory.
    ShakeDetector longBoot;
    longBoot.configure(3);
    check(runAlternating(longBoot, 5, 40, 0.80f, 0.80f, halfWrap),
          "fresh detector at 2^31 ms uptime must fire");

    // Shake crossing UINT32_MAX -> 0 must fire, then respect 800 ms refractory.
    ShakeDetector wrap;
    wrap.configure(3);
    uint32_t t = maxU32 - 100;
    bool firstFired = false;
    uint32_t firstFireAt = 0;
    for (int i = 0; i < 5; ++i) {
      t += 40;
      if (wrap.update(i % 2 ? -0.80f : 0.80f, t)) {
        firstFired = true;
        firstFireAt = t;
      }
    }
    check(firstFired, "shake spanning uint32_t wraparound must fire");
    // Feed a rapid shake ending at firstFireAt + 799 ms: must stay suppressed.
    bool duringRefractory = false;
    for (int i = 0; i < 10; ++i) {
      uint32_t rt = firstFireAt + 700 + uint32_t(i * 11);
      if (uint32_t(rt - firstFireAt) >= 800) rt = firstFireAt + 799;
      if (wrap.update(i % 2 ? -0.80f : 0.80f, rt)) duringRefractory = true;
    }
    check(!duringRefractory, "800 ms refractory must hold across wraparound");
    // Starting at firstFireAt + 800 ms, a fresh shake must fire again.
    bool secondFired = false;
    for (int i = 0; i < 5; ++i) {
      uint32_t rt = firstFireAt + 800 + uint32_t(i * 40);
      if (wrap.update(i % 2 ? -0.80f : 0.80f, rt)) secondFired = true;
    }
    check(secondFired, "detector must fire again once 800 ms refractory ends");

    // After firing at low uptime, jumping past 2^31 ms must still allow firing.
    ShakeDetector longRun;
    longRun.configure(3);
    check(runAlternating(longRun, 5, 20, 0.80f, 0.80f, 0),
          "initial shake before long uptime jump must fire");
    check(runAlternating(longRun, 5, 20, 0.80f, 0.80f, halfWrap + 1000u),
          "shake after 2^31 ms uptime must not be blocked by old refractory");
  }

  // 13. Resetting (menu open/close) or switching sensitivity never splices gestures.
  {
    ShakeDetector d;
    d.configure(3);
    // 4 crossings = 3 reversals (one short of firing).
    check(!runAlternating(d, 4, 40, 1.45f, 0.95f, 0),
          "3 reversals before reset must not fire");
    d.reset();
    check(!d.update(1.45f, 200) && !d.update(-0.95f, 240),
          "post-reset samples must not splice onto pre-reset reversals");
    check(runAlternating(d, 5, 40, 1.45f, 0.95f, 300),
          "full shake after reset must fire");

    ShakeDetector sw;
    sw.configure(3);
    check(!runAlternating(sw, 4, 40, 1.45f, 0.95f, 0),
          "3 reversals before level switch must not fire");
    sw.configure(2);
    check(!sw.update(1.45f, 200) && !sw.update(-0.95f, 240),
          "switching level must reset pending reversals");
  }

  if (failures) { std::printf("%d check(s) failed\n", failures); return 1; }
  std::printf("ShakeDetector: all checks passed\n");
  return 0;
}
