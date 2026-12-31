#include <cmath>
#include <cstdio>
#include "TFT_eSPI.h"
// Inspect engine state only in the host fixture.
#define private public
#include "Fireworks.h"
#undef private

#ifdef FW_AMOLED
void FireworksDisplay::setRotation(uint8_t r) { TFT_eSPI::setRotation(r); }
void FireworksDisplay::pushRegion(int x, int y, int w, int h, uint16_t *src, int stride) {
  for (int i=0; i<h; ++i) pushImage(x,y+i,w,1,src+i*stride);
}
#endif

static Fireworks fw;
#ifndef FW_AMOLED
#include "../../src/drivers/RingEffect.h"
static void checkAutomaticShow() {
  TFT_eSPI screen(536,240);
  clockMs = UINT32_MAX - 500;
  assert(fw.begin(screen));
  auto step = [](uint32_t ms) { clockMs += ms; fw.update(); };
  fw.setAutoIntervals(1000, 0);
  step(999);
  assert(!fw.busy());
  step(1); // deadline crossed the millis() wrap
  assert(fw.busy() && !fw.dragonActive());
  fw.setAutoIntervals(0, 15000);
  assert(fw.flashColor() == 0);
  fw._flashes[0] = {true, 20, 20, 1, 10, 1, 1, 0xf800};
  uint16_t red = fw.flashColor();
  assert(red && !(red & 0x07ff));
  fw._flashes[0].life = 0.5f;
  assert(fw.flashColor() > 0 && fw.flashColor() < red);
  fw._flashes[1] = {true, 30, 30, 1, 10, 1, 1, 0x001f};
  assert(fw.flashColor() && fw.flashColor() <= 31);
  fw.clearSky();
  assert(fw.flashColor() == 0);
  step(10000);
  assert(!fw.busy());
  clockMs += 30000;
  fw.resumeAfterMenu();
  fw.setAutoIntervals(0, 15000);
  step(4999);
  assert(!fw.busy());
  step(1);
  assert(fw.dragonActive());
  bool chase = false, gold = false, finale = false;
  for (int i=0; i<299; ++i) {
    step(50);
    auto cue = fw.dragonCue();
    auto a = ring::dragonPixel(cue, 0, 8), b = ring::dragonPixel(cue, 4, 8);
    if (cue.active && !cue.gold && a != b) chase = true;
    if (cue.gold) {
      assert(chase && a == b && a == 0xffbc28);
      gold = true;
    }
    if (cue.finale > 0) {
      assert(gold && !cue.active);
      if (a != b) finale = true;
    }
  }
  assert(chase && gold && finale && !ring::dragonPixel(fw.dragonCue(), 0, 8));
  assert(!fw.dragonActive());
  step(50);
  assert(fw.dragonActive());
  fw.clearSky();
  step(10000);
  fw.launchDragon(); // manual appearance restarts the automatic countdown
  assert(fw.dragonActive() && fw._nextDragonAt == clockMs + 15000);
  fw.setAutoIntervals(0, 0);
  assert(fw.dragonActive());
  fw.clearSky();
  step(600000);
  assert(!fw.busy());
  fw.launch();
  assert(fw.busy());
  fw.clearSky();
  clockMs = UINT32_MAX - 500;
  fw.setMeteorInterval(2000);
  auto waitMs = []() {
    uint32_t wait = fw._nextMeteorAt - clockMs;
    assert(wait >= 1400 && wait <= 2600);
    return wait;
  };
  step(waitMs() - 1);
  assert(!fw.busy());
  step(1);
  assert(fw.busy());
  step(300);
  auto &m = fw._meteors[0];
  int x = int(m.x + m.dx * 300 / m.duration + 0.5f);
  int y = int(m.y + m.dy * 300 / m.duration + 0.5f);
  uint16_t head = screen.pixels[y * screen.w + x];
  assert(head != 0);
  clockMs += 30000;
  fw.resumeAfterMenu();
  fw.setMeteorInterval(2000);
  step(0);
  assert(screen.pixels[y * screen.w + x] == head);
  step(850);
  assert(!fw.busy() && screen.pixels[y * screen.w + x] != head);
  step(fw._nextMeteorAt - clockMs);
  assert(fw.busy());
  fw.clearSky();
  assert(!fw.busy());
  int groups[4] = {};
  int sizes[4] = {}, flashes = 0;
  for (int i = 0; i < 250; ++i) {
    step(waitMs());
    int count = 0;
    for (const auto &star : fw._meteors) {
      if (!star.duration) continue;
      assert(star.start - clockMs <= 240 && star.duration > 300);
      ++count;
    }
    assert(count >= 1 && count <= 3);
    ++groups[count];
    assert(m.radius >= 1 && m.radius <= 3);
    ++sizes[m.radius];
    flashes += m.fragments;
    assert(m.tail > 0 && m.tail <= 0.8f);
  }
  assert(groups[1] && groups[2] && groups[3]);
  printf("Groups of 1/2/3: %d/%d/%d\n", groups[1], groups[2], groups[3]);
  assert(sizes[1] > sizes[2] && sizes[2] > sizes[3] && sizes[3] > 0);
  assert(flashes > 0 && flashes < 250);
  printf("250 lead meteors: %d small, %d medium, %d large, %d flashes\n",
         sizes[1], sizes[2], sizes[3], flashes);
  assert(fw.busy());
  fw.setMeteorInterval(0);
  step(5000);
  assert(!fw.busy());
  fw.end();
  puts("Automatic shell, dragon and meteor timers OK");
}

static void checkMenuPause() {
  TFT_eSPI screen(536, 240);
  auto stepBy = [](uint32_t total) {
    while (total > 0) {
      uint32_t d = total > 25 ? 25 : total;
      clockMs += d;
      fw.update();
      total -= d;
    }
  };

  // 1. In-flight shell fuseAt survives a 30 s menu pause (normal & wraparound).
  for (uint32_t startClock : {1000u, UINT32_MAX - 500u}) {
    clockMs = startClock;
    assert(fw.begin(screen));
    fw.setAutoIntervals(0, 0);
    fw.setMeteorInterval(0);
    fw.launch(FW_STAR);  // fixed 1300 ms fuse
    stepBy(300);
    assert(fw._shells[0].used && fw.particleCount() == 0);
    clockMs += 30000;
    fw.resumeAfterMenu();
    fw.update();
    assert(fw._shells[0].used && fw.particleCount() == 0);
    stepBy(999);
    assert(fw._shells[0].used && fw.particleCount() == 0);
    clockMs += 1;
    fw.update();
    assert(!fw._shells[0].used && fw.particleCount() > 0);
    fw.end();
  }

  // 2. Stars keep exact twinkle phase and schedule across a 30 s menu pause.
  clockMs = 1000;
  assert(fw.begin(screen));
  fw.setAutoIntervals(0, 0);
  fw.setMeteorInterval(0);
  while (fw.twinklingCount() == 0) stepBy(25);
  int activeIdx = -1;
  uint32_t activeRem = 0;
  struct StarSnap { bool on; uint8_t cur; uint32_t age; uint32_t nextRem; };
  std::vector<StarSnap> snaps(fw._starCount);
  for (uint8_t i = 0; i < fw._starCount; ++i) {
    const auto &s = fw._stars[i];
    snaps[i] = {s.on, s.cur, s.on ? (clockMs - s.startAt) : 0u, s.nextAt - clockMs};
    if (s.on && activeIdx < 0) {
      activeIdx = i;
      activeRem = s.dur - (clockMs - s.startAt);
    }
  }
  assert(activeIdx >= 0 && activeRem > 0);
  uint8_t twinklingBefore = fw.twinklingCount();
  clockMs += 30000;
  fw.resumeAfterMenu();
  fw.update();
  assert(fw.twinklingCount() == twinklingBefore);
  for (uint8_t i = 0; i < fw._starCount; ++i) {
    const auto &s = fw._stars[i];
    assert(s.on == snaps[i].on && s.cur == snaps[i].cur);
    assert((s.nextAt - clockMs) == snaps[i].nextRem);
    if (s.on) assert((clockMs - s.startAt) == snaps[i].age);
  }
  stepBy(activeRem);
  assert(!fw._stars[activeIdx].on);

  // 3. Window lights keep their cadence across a 30 s menu pause.
  fw.clearSky();
  while (!(fw._changedWindow >= 0 && int32_t(fw._nextLightAt - clockMs) >= 600)) {
    stepBy(25);
  }
  uint32_t lightWait = fw._nextLightAt - clockMs;
  uint8_t litBefore = fw._litCount;
  clockMs += 30000;
  fw.resumeAfterMenu();
  fw.update();
  assert(fw._changedWindow == -1 && fw._litCount == litBefore);
  stepBy(lightWait - 1);
  assert(fw._litCount == litBefore);
  clockMs += 1;
  fw.update();
  assert(fw._changedWindow >= 0);

  // 4. Hint fade stays continuous across a 30 s menu pause and uint32_t wrap to 0.
  fw.setHint("PAUSE TEST");
  fw.dismissHint();
  stepBy(200);
  assert(fw._hint[0] != 0 && fw._hintFading);
  clockMs += 30000;
  fw.resumeAfterMenu();
  fw.update();
  assert(fw._hint[0] != 0 && fw._hintFading && (clockMs - fw._hintFadeAt) == 200);
  stepBy(499);
  assert(fw._hint[0] != 0 && fw._hintFading);
  clockMs += 1;
  fw.update();
  assert(fw._hint[0] == 0 && !fw._hintFading);

  // Dismiss at millis() == 0 and wrap _hintFadeAt + paused == 0.
  fw.end();
  clockMs = 0;
  assert(fw.begin(screen));
  fw.setAutoIntervals(0, 0);
  fw.setHint("ZERO");
  fw.dismissHint();
  assert(fw._hintFading);
  stepBy(699);
  assert(fw._hint[0] != 0 && fw._hintFading);
  clockMs += 1;
  fw.update();
  assert(fw._hint[0] == 0 && !fw._hintFading);

  fw.end();
  clockMs = UINT32_MAX - 29999u;
  assert(fw.begin(screen));
  fw.setAutoIntervals(0, 0);
  fw.setHint("WRAP");
  fw.dismissHint();
  fw.update();
  clockMs += 30000u;  // _hintFadeAt + 30000 wraps to 0
  fw.resumeAfterMenu();
  assert(fw._hintFading && fw._hintFadeAt == 0);
  fw.update();
  assert(fw._hint[0] != 0 && fw._hintFading);
  stepBy(700);
  assert(fw._hint[0] == 0 && !fw._hintFading);

  fw.end();
  puts("Menu pause/resume consistency (shells, stars, windows, hint) OK");
}

static void checkLights(int w, int h) {
  TFT_eSPI screen(w,h);
  assert(fw.begin(screen));
  auto count = [&]() {
    int n = 0;
    for (int i = 0; i < w * (h - (h*32+85)/170); ++i) {
      uint16_t pixel = screen.pixels[i];
      if (pixel == 0xc47a || pixel == 0x1043) ++n; // swapped warm and cool RGB565
    }
    return n;
  };
  int quiet = 0, peak = 0;
  for (int i = 0; i < 640; ++i) {
    if (i == 160 || i == 220) fw.finale(9);
    if (i < 160 || i >= 320) fw.clearSky();
    clockMs += 25;
    fw.update();
    if (i == 159) quiet = count();
    if (i >= 160 && i < 320) peak = std::max(peak, count());
  }
  printf("%dx%d lit windows: quiet %d, peak %d, settled %d\n",w,h,quiet,peak,count());
  assert(quiet > 0 && peak > quiet + 10 && count() < peak - 10);
  fw.end();
}

static void checkRainbowFan() {
  TFT_eSPI screen(320,170);
  clockMs = UINT32_MAX - 500;
  assert(fw.begin(screen));
  fw.setAutoIntervals(0, 0);
  fw.setMeteorInterval(0);
  fw.clearSky();
  assert(fw.launchRainbowFan());
  for (int ms = 20; ms <= 1360; ms += 20) {
    clockMs += 20;
    fw.update();
    if (ms == 600) {
      clockMs += 5000;
      fw.resumeAfterMenu();
    }
    int expected = ms < 940 ? 0 : ms < 1080 ? 112 : ms < 1220 ? 224 :
                   ms < 1360 ? 336 : 426;
    assert(fw._particleCount == expected);
  }
  for (int i = 0; i < 7; ++i) {
    const auto &s = fw._shells[i];
    assert(!s.used && s.y > 0 && s.y < fw._horizon);
    assert(fabsf(s.x - (160 + (i-3)*41.6f)) < 1);
  }
  for (int i = 336; i < 396; ++i) assert(fw._particles[i].color == 0xFEA0);
  for (int i = 396; i < 426; ++i) assert(fw._particles[i].color == 0xFFEE);
  // With room only for the original outlines, preserve all six rings and star.
  fw.clearSky();
  while (fw._particleCount < FW_MAX_PARTICLES - 252) {
    auto &p = fw._particles[fw._particleCount++];
    p = {};
    p.x = p.y = 10;
    p.life = p.maxLife = 3;
  }
  assert(fw.launchRainbowFan());
  for (int ms = 0; ms < 1360; ms += 20) {
    clockMs += 20;
    fw.update();
  }
  assert(fw._particleCount == FW_MAX_PARTICLES);
  for (int i = FW_MAX_PARTICLES - 60; i < FW_MAX_PARTICLES; ++i)
    assert(fw._particles[i].color == 0xFEA0);
  fw.clearSky();
  for (int i = 0; i < FW_MAX_SHELLS - 6; ++i) fw.launch();
  assert(!fw.launchRainbowFan());
  assert(!fw._shells[FW_MAX_SHELLS - 6].used);
  fw.end();
}

static void checkVortex() {
  TFT_eSPI screen(480, 480);
  clockMs = 1000;
  assert(fw.begin(screen));
  fw.setAutoIntervals(0, 0);
  fw.setMeteorInterval(0);
  fw.clearSky();
  const float cx = 240.0f, cy = 180.0f;

  auto pushParticle = [](float x, float y) {
    assert(fw._particleCount < FW_MAX_PARTICLES);
    auto &p = fw._particles[fw._particleCount++];
    p.x = x; p.y = y;
    p.vx = 0.0f; p.vy = 0.0f;
    p.life = 3.0f; p.maxLife = 3.0f;
    p.grav = 0.0f;
    p.color = 0xFFFF;
    p.kind = FW_SPARK;
    p.trailLen = 0; p.trailHead = 0;
    for (uint8_t k = 0; k < FW_TRAIL; ++k) { p.tx[k] = (int16_t)x; p.ty[k] = (int16_t)y; }
  };

  // 1. Empty sky emits sparks while vortex is active and respects FW_MAX_PARTICLES.
  assert(fw.particleCount() == 0);
  fw.setVortex(true, cx, cy);
  for (int i = 0; i < 20; ++i) {
    clockMs += 25;
    fw.update();
  }
  assert(fw.particleCount() > 0 && fw.particleCount() <= FW_MAX_PARTICLES);
  while (fw.particleCount() < FW_MAX_PARTICLES) pushParticle(cx, cy);
  assert(fw.particleCount() == FW_MAX_PARTICLES);
  clockMs += 25;
  fw.update();
  assert(fw.particleCount() <= FW_MAX_PARTICLES);

  // 2. Particles inside radius converge and spin (non-zero angular momentum);
  //    particles outside radius are unaffected; releasing lets them scatter.
  fw.setVortex(false);
  fw.clearSky();
  const int ringN = 12;
  const float startR = 60.0f * fw._scale;
  for (int i = 0; i < ringN; ++i) {
    float a = 6.2831853f * i / ringN;
    pushParticle(cx + cosf(a) * startR, cy + sinf(a) * startR);
  }
  // Control particle beyond VORTEX_RADIUS (150 ref px): must stay untouched.
  const float outX = cx + 160.0f * fw._scale, outY = cy;
  pushParticle(outX, outY);
  assert(fw.particleCount() == ringN + 1);

  fw.setVortex(true, cx, cy);
  for (int i = 0; i < 24; ++i) {
    clockMs += 25;
    fw.update();
  }
  // Outside control particle stays completely still.
  assert(fabsf(fw._particles[ringN].x - outX) < 1e-4f);
  assert(fabsf(fw._particles[ringN].y - outY) < 1e-4f);
  assert(fw._particles[ringN].vx == 0.0f && fw._particles[ringN].vy == 0.0f);

  float distActive = 0.0f, angMom = 0.0f;
  for (int i = 0; i < ringN; ++i) {
    const auto &p = fw._particles[i];
    float dx = p.x - cx, dy = p.y - cy;
    distActive += sqrtf(dx * dx + dy * dy);
    angMom += dx * p.vy - dy * p.vx;
  }
  distActive /= ringN;
  angMom /= ringN;
  assert(distActive < startR - 4.0f);
  assert(fabsf(angMom) > 500.0f);
  assert(fw.particleCount() > ringN + 1);  // new sparks spawned too

  // Release vortex: particles retain velocity and scatter outward.
  fw.setVortex(false);
  uint16_t countAtRelease = fw.particleCount();
  for (int i = 0; i < 28; ++i) {
    clockMs += 25;
    fw.update();
  }
  float distAfter = 0.0f;
  for (int i = 0; i < ringN; ++i) {
    const auto &p = fw._particles[i];
    float dx = p.x - cx, dy = p.y - cy;
    distAfter += sqrtf(dx * dx + dy * dy);
  }
  distAfter /= ringN;
  assert(distAfter > distActive + 5.0f);
  assert(fw.particleCount() <= countAtRelease);
  fw.end();

  // 3. Vortex disabled produces byte-for-byte identical output.
  auto runDisabled = [](bool callOff) {
    TFT_eSPI s(320, 170);
    rng = 0x12345678u;
    clockMs = 5000;
    assert(fw.begin(s));
    fw.setAutoIntervals(0, 0);
    fw.setMeteorInterval(0);
    fw.launch(FW_SPHERE);
    fw.launchDragon();
    for (int i = 0; i < 80; ++i) {
      if (callOff) fw.setVortex(false, 120.0f, 80.0f);
      clockMs += 25;
      fw.update();
    }
    fw.end();
    return s.pixels;
  };
  assert(runDisabled(false) == runDisabled(true));
  puts("Vortex attraction, swirl, emission, release scatter and off-invariance OK");
}
#endif
int main(int argc, char **argv) {
#ifdef FW_AMOLED
  FireworksDisplay display;
#else
  TFT_eSPI display(320,170);
#endif
  assert(fw.begin(&display, display.width(), display.height()));
#ifdef FW_AMOLED
  fw.setMeteorInterval(2000);
#endif
  fw.setHint("UP:FIRE 2xUP:DRAGON DOWN:ALL HOLD:CLEAR");
#ifdef FW_AMOLED
  assert(argc == 2 || argc == 3);
  FILE *file = fopen(argv[1], "wb");
  assert(file);
#else
  bool narrowTransfer = false;
#endif
  for (int frame=0; frame<720; ++frame) {
    clockMs += 25;
    if (frame==6) fw.dismissHint();
    if (frame==25) fw.launchDragon();
#ifdef FW_WAVESHARE_216
    if (frame < 400 && frame % 72 == 25) fw.finale(9);
#endif
    if (frame==440) fw.setRotation(1);
    if (frame==500) fw.finale(9);
    if (frame==610) fw.clearSky();
    if (frame%30==0 && frame/30<FW_STYLE_COUNT) fw.launch(frame/30);
#ifdef FW_AMOLED
    if (frame==611) assert(fw.launchRainbowFan());
    // Reference pass sends every tile intersecting the original sky box.
    if (argc > 2) memset(fw._previousTiles, 0xff, sizeof(fw._previousTiles));
#endif
    fw.update();
    assert(display.swap);
#ifdef FW_AMOLED
    fwrite(display.pixels.data(), 2, display.pixels.size(), file);
#else
    // Compare the persistent panel after incremental transfers with a full
    // transfer of this exact frame. Forcing a redraw changes halo clipping.
    narrowTransfer |= fw._lastW > 0 && fw._lastW < display.width();
    for (size_t i = 0; i < display.pixels.size(); ++i) {
      if (display.pixels[i] != fw._fb[i]) {
        fprintf(stderr, "TFT frame %d at (%d,%d): panel %04x, framebuffer %04x\n",
                frame, int(i % display.w), int(i / display.w), display.pixels[i], fw._fb[i]);
        return 1;
      }
    }
#endif
  }
#ifdef FW_AMOLED
  fclose(file);
#else
  assert(narrowTransfer);
  puts("720 TFT 320x170 dirty-region frames match full rectangles pixel for pixel");
  const int sizes[][2] = {{64,64},{128,64},{160,128},{240,135},{240,240},
      {170,320},{320,240},{480,320},{480,480},{536,240},{800,480},{321,171}};
  for (auto &size : sizes) {
    TFT_eSPI screen(size[0],size[1]);
    assert(fw.begin(screen));
    assert(fw.rotation()==3);
    fw.launchDragon();
    assert(fw.dragonActive());
    for (int i=0;i<400;++i) {
      clockMs += 35;
      if (i%25==0 && i/25<FW_STYLE_COUNT) fw.launch(i/25);
      fw.update();
      assert(screen.swap && fw.particleCount()<=FW_MAX_PARTICLES);
    }
    assert(!fw.dragonActive());
    assert(fw.setRotation(0));
    fw.update();
    assert(screen.w==size[1] && screen.h==size[0]);
    fw.end();
    printf("%dx%d OK\n",size[0],size[1]);
  }
  TFT_eSprite::fail = true;
  assert(!fw.begin(display));
  fw.update();
  assert(!fw.busy());
  TFT_eSprite::fail = false;
  assert(fw.begin(display));
  fw.end();
  checkLights(320,170);
  checkLights(536,240);
  checkLights(480,480);
  checkAutomaticShow();
  checkMenuPause();
  checkVortex();
  checkRainbowFan();
  puts("Rainbow fan timing, placement, color and capacity OK");
#endif
}
