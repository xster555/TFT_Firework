#include "Fireworks.h"

#ifdef ARDUINO_ARCH_ESP32
#include <esp_system.h>
#endif
#include <new>
#include <math.h>

#if defined(FW_WAVESHARE_216) && defined(ARDUINO_ARCH_ESP32)
#define FW_PARALLEL_WATER
#pragma GCC optimize ("O3")
#endif

// ---------------------------------------------------------------------------
//  tuning constants
// ---------------------------------------------------------------------------
static const float SHELL_GRAVITY  = 108.0f;  // px/s^2, rising shell
static const float SPARK_GRAVITY  = 58.0f;   // px/s^2, normal spark
static const float WILLOW_GRAVITY = 96.0f;   // px/s^2, heavy willow spark
static const float AIR_DRAG       = 0.62f;   // v -= v * drag * dt

// Shape bursts (star, flower, spiral) must not fall far, so they use a much
// lower gravity than a normal spark and only live about a second.
static const float SHAPE_GRAVITY  = 14.0f;   // px/s^2, keeps an outline readable
static const float SHAPE_LIFE     = 1.05f;   // s, how long a shape stays together

// Choreography-only styles stay outside the random launch pool.
static constexpr uint8_t FAN_RING = FW_STYLE_COUNT;
static constexpr uint8_t FAN_STAR = FW_STYLE_COUNT + 1;

// Interactive fingertip vortex (reference pixels, scaled by _scale at runtime).
// On the 480x480 panel a fingertip covers about 110 px, so the sparks are
// emitted from a ring around the touch point and spiral outwards: the swirl
// has to stay outside the finger to be seen.
static constexpr float VORTEX_RADIUS      = 150.0f;  // px, area of influence
static constexpr float VORTEX_CORE        = 8.0f;    // px, soft inner radius
static constexpr float VORTEX_PULL        = 360.0f;  // px/s^2, max inward accel
static constexpr float VORTEX_SWIRL       = 480.0f;  // px/s^2, max tangential accel
static constexpr int   VORTEX_SPAWN_COUNT = 3;       // sparks emitted per frame
static constexpr float VORTEX_SPAWN_RING_MIN = 24.0f;  // px, emit ring inner radius
static constexpr float VORTEX_SPAWN_RING_MAX = 48.0f;  // px, emit ring outer radius
static constexpr float VORTEX_SPAWN_SPEED = 6.0f;    // px/s, base outward emit speed
static constexpr float VORTEX_SPAWN_SWIRL = 90.0f;   // px/s, initial tangential kick
static constexpr float VORTEX_LIFE_MIN    = 0.5f;    // s, min emitted spark life
static constexpr float VORTEX_LIFE_MAX    = 1.0f;    // s, max emitted spark life

// Pale blue-white used by the crackling ball (rgb565 of 200,225,255).
static const uint16_t ICE_COL = 0xC71F;

// How fast the dragon turns around, in radians per second.  The tighter
// this is, the smaller the arc it dips through.
static const float DRAGON_TURN_RATE = 5.0f;
// Seconds since the dragon entered its spiral.
static constexpr float COIL_END = 2.0f;
static constexpr float SHED_START = COIL_END + 0.2f;
static constexpr float PEARL_START = SHED_START + 0.8f;
static constexpr float GOLD_BURST = PEARL_START + 0.15f;
static constexpr float COLOR_BURST = GOLD_BURST + 0.25f;

static float dragonProgress(float time, float start, float end) {
  return fminf(1.0f, fmaxf(0.0f, (time - start) / (end - start)));
}

static int visibleSegments(float time, int count) {
  return count - (int)((count - 1) * dragonProgress(time, SHED_START, PEARL_START));
}

// Shape bursts (star, flower, spiral) are drawn as an outline centred on the
// burst point, so they need a predictable height to fit on the screen.
static bool isShapeStyle(uint8_t style) {
  return style == FW_STAR || style == FW_FLOWER || style == FW_SPIRAL;
}

// Night sky palette (8 bit RGB, converted to RGB565)
static const uint8_t SKY_TOP_R = 1, SKY_TOP_G = 2, SKY_TOP_B = 11;
static const uint8_t SKY_HOR_R = 13, SKY_HOR_G = 17, SKY_HOR_B = 40;
static const uint8_t WATER_R = 4, WATER_G = 8, WATER_B = 19;
static const uint8_t BLDG_R = 3, BLDG_G = 4, BLDG_B = 10;

// ---------------------------------------------------------------------------
//  small colour helpers
// ---------------------------------------------------------------------------

// The TFT_eSprite frame buffer stores 16 bit colours with the bytes swapped
// (that is the convention the library uses when it pushes a sprite).  Anything
// written into the buffer by hand has to be swapped the same way, otherwise
// red and blue end up exchanged on the panel.
static inline uint16_t swap16(uint16_t c) {
  return (uint16_t)((c >> 8) | (c << 8));
}

static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// multiply a colour by f/256
static inline uint16_t scaleCol(uint16_t c, uint16_t f) {
  uint16_t r = (uint16_t)((((c >> 11) & 0x1F) * f) >> 8);
  uint16_t g = (uint16_t)((((c >> 5) & 0x3F) * f) >> 8);
  uint16_t b = (uint16_t)(((c & 0x1F) * f) >> 8);
  return (uint16_t)((r << 11) | (g << 5) | b);
}

// blend a -> b, t = 0..256
static inline uint16_t lerpCol(uint16_t a, uint16_t b, uint16_t t) {
  uint16_t r = (uint16_t)(((((a >> 11) & 0x1F) * (256 - t)) + (((b >> 11) & 0x1F) * t)) >> 8);
  uint16_t g = (uint16_t)(((((a >> 5) & 0x3F) * (256 - t)) + (((b >> 5) & 0x3F) * t)) >> 8);
  uint16_t bl = (uint16_t)((((a & 0x1F) * (256 - t)) + ((b & 0x1F) * t)) >> 8);
  return (uint16_t)((r << 11) | (g << 5) | bl);
}

// full saturation colour for a hue in 0..1
static uint16_t hsvColor(float h) {
  h = h - floorf(h);
  float i = floorf(h * 6.0f);
  float f = h * 6.0f - i;
  float p = 0.0f;
  float q = 1.0f - f;
  float t = 1.0f - (1.0f - f);
  float r, g, b;
  switch ((int)i) {
    case 0:  r = 1.0f; g = t;   b = p;   break;
    case 1:  r = q;   g = 1.0f; b = p;   break;
    case 2:  r = p;   g = 1.0f; b = t;   break;
    case 3:  r = p;   g = q;   b = 1.0f; break;
    case 4:  r = t;   g = p;   b = 1.0f; break;
    default: r = 1.0f; g = p;   b = q;   break;
  }
  uint16_t R = (uint16_t)(r * 31.0f + 0.5f);
  uint16_t G = (uint16_t)(g * 63.0f + 0.5f);
  uint16_t B = (uint16_t)(b * 31.0f + 0.5f);
  return (uint16_t)((R << 11) | (G << 5) | B);
}

// ---------------------------------------------------------------------------
//  Fireworks
// ---------------------------------------------------------------------------
void Fireworks::end() {
#ifdef FW_PARALLEL_WATER
  if (_waterTask) vTaskDelete(_waterTask);
  if (_waterDone) vSemaphoreDelete(_waterDone);
  _waterTask = nullptr;
  _waterDone = nullptr;
#endif
#ifdef FW_WAVESHARE_216
  for (auto &band : _bands) {
    free(band);
    band = nullptr;
  }
#endif
  delete _spr;
  delete[] _skyRow;
  delete[] _stars;
  _spr = nullptr;
  _skyRow = nullptr;
  _stars = nullptr;
  _fb = nullptr;
  _tft = nullptr;
  _twinkling = 0;
  _vortexActive = false;
  _vortexX = 0.0f;
  _vortexY = 0.0f;
  clearSky();
}

bool Fireworks::begin(FireworksDisplay *tft, int16_t w, int16_t h) {
  end();
  if (!tft || w < 64 || h < 64 || w != tft->width() || h != tft->height())
    return false;
#ifdef FW_WAVESHARE_216
  if (w != 480 || h != 480) return false;
#endif
  _tft = tft;
  _w = w;
  _h = h;
  _horizon = h - (h * 32 + 85) / 170;
  _riseScale = _horizon / 138.0f;
  _scale = fminf(w / 320.0f, h / 170.0f);
  _flightWidth = w / _scale;
  // Cap background work on large displays, even if the sprite fits in PSRAM.
  int stars = (int)fminf(240.0f, 90.0f * w * h / (320 * 170) + 0.5f);
  _stars = new (std::nothrow) Star[stars];
  _skyRow = new (std::nothrow) uint16_t[_horizon][32];
  _spr = new (std::nothrow) TFT_eSprite(tft);
  if (!_stars || !_skyRow || !_spr || !_spr->createSprite(w, h)) {
    end();
    return false;
  }
  _fb = (uint16_t *)_spr->getPointer();
#ifdef FW_PARALLEL_WATER
  // The sky is read-only until pushFrame finishes. Compute the separate
  // water band on core 0 while the Arduino loop transfers the sky.
  _waterDone = xSemaphoreCreateBinary();
  if (_waterDone) {
    xTaskCreatePinnedToCore([](void *arg) {
      Fireworks &fw = *static_cast<Fireworks *>(arg);
      Serial.printf("Reflection core: %d\n", int(xPortGetCoreID()));
      for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        uint32_t start = micros();
        fw.drawWater();
        fw._waterUs = micros() - start;
        xSemaphoreGive(fw._waterDone);
      }
    }, "reflection", 3072, this, 2, &_waterTask, 0);
  }
#endif
#ifdef FW_WAVESHARE_216
  // Start near the centre of the effects and work outwards. Leave the
  // top strip in the sprite for drawString(), and the water contiguous.
  int cached = 0;
  for (int i = 0; i < 18; ++i) {
    int band = 10 + (i % 2 ? -(i+1)/2 : i/2);
#ifdef ARDUINO_ARCH_ESP32
    constexpr int caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    if (heap_caps_get_free_size(caps) < 64000 + 16*w*2) break;
    _bands[band] = (uint16_t *)heap_caps_malloc(16*w*2, caps);
#else
    _bands[band] = (uint16_t *)malloc(16*w*2);
#endif
    if (!_bands[band]) break;
    cached += 16;
  }
  for (int y = 0; y < h; ++y) {
    uint16_t *band = _bands[y / 16];
    _rows[y] = band ? band + (y % 16)*w : _fb + y*w;
  }
#ifdef ARDUINO_ARCH_ESP32
  Serial.printf("Internal sky rows: %d  render core: %d\n", cached, int(xPortGetCoreID()));
  if (!_waterTask) Serial.println("Reflection running on render core");
#endif
#endif
  _tBg = _tDraw = _tPush = 0;

  _particleCount = 0;
  _queueCount = 0;
  _nextQueueAt = 0;
  _hint[0] = 0;
  _hintFadeAt = 0;
  _hintFading = false;
  _hintErase = false;
  _phase = 0.0f;
  _rotation = tft->getRotation();
  _forceFull = false;

  // sky rect to repaint / push
  _dx0 = _w; _dy0 = _h; _dx1 = -1; _dy1 = -1;
  _pdx0 = 0; _pdy0 = 0; _pdx1 = -1; _pdy1 = -1;
  _dragon.used = false;
  _dragon.finaleLeft = 0;
  _lastW = 0; _lastH = 0;

  for (uint8_t i = 0; i < FW_MAX_SHELLS; i++) _shells[i].used = false;
  for (uint8_t i = 0; i < FW_MAX_FLASHES; i++) _flashes[i].used = false;

  // Interpolate before quantizing. Cache a fixed 32-pixel pattern per
  // scanline so partial repaints always restore identical pixels.
  for (int y = 0; y < _horizon; ++y) {
    float t = float(y) / (_horizon - 1);
    float r = (SKY_TOP_R + t * (SKY_HOR_R - SKY_TOP_R)) * (31.f / 255);
    float g = (SKY_TOP_G + t * (SKY_HOR_G - SKY_TOP_G)) * (63.f / 255);
    float b = (SKY_TOP_B + t * (SKY_HOR_B - SKY_TOP_B)) * (31.f / 255);
    for (int x = 0; x < 32; ++x) {
      // Interleaved gradient noise, stationary in screen coordinates.
      float v = x * 0.06711056f + y * 0.00583715f;
      v = 52.9829189f * (v - floorf(v));
      float d = v - floorf(v);
      _skyRow[y][x] = swap16((int(r + d) << 11) | (int(g + d) << 5) | int(b + d));
    }
  }
  _waterColor = rgb565(WATER_R, WATER_G, WATER_B);

  buildStars(stars);
  buildSkyline();

  _lastUpdate = millis();
  _nextAutoAt = _lastUpdate + (_shellInterval == RandomInterval ? 600 : _shellInterval);
  _nextDragonAt = _lastUpdate + _dragonInterval;
#ifdef ARDUINO_ARCH_ESP32
  _meteorSeed = esp_random();
#else
  _meteorSeed = _lastUpdate ^ 0x9e3779b9u;
#endif
  for (Meteor &m : _meteors) m.duration = 0;
  scheduleMeteor(_lastUpdate);

#ifdef FW_AMOLED
  _trackTiles = false;
  memset(_tiles, 0, sizeof(_tiles));
#endif
  // paint the whole scene once
  drawSkyRegion(0, 0, (int16_t)(_w - 1), (int16_t)(_horizon - 1));
  drawSkyline(0, 0, (int16_t)(_w - 1), (int16_t)(_horizon - 1));
  drawWater();
  pushFrame(0, 0, (int16_t)(_w - 1), (int16_t)(_horizon - 1));
  return true;
}

void Fireworks::buildStars(int count) {
  _starCount = 0;
  uint32_t now = millis();
  for (int i = 0; i < count; i++) {
    int16_t x = (int16_t)random(0, _w);
    int16_t y = (int16_t)random(1, _horizon - (int)(24 * _riseScale));
    if (y < 1) continue;
    Star &s = _stars[_starCount++];
    s.x = x;
    s.y = y;
    s.bright = (uint8_t)random(18, 110);
    s.cur = s.bright;
    s.peak = s.bright;
    s.dur = 0;
    s.on = false;
    s.touched = false;
    s.startAt = 0;
    // the first twinkle is spread out over the first few seconds
    s.nextAt = now + (uint32_t)random(200, 16000);
  }
}

// Every now and then a star flares up for a moment and then fades back to
// its resting brightness.  The stars that changed are marked, they are
// repainted and pushed on their own so that a few flashing pixels do not
// widen the rectangle of the whole frame.
void Fireworks::updateStars(uint32_t now) {
  _twinkling = 0;

  for (uint8_t i = 0; i < _starCount; i++) {
    Star &s = _stars[i];

    if (s.on && (uint32_t)(now - s.startAt) >= s.dur) s.on = false;

    if (!s.on && (int32_t)(now - s.nextAt) >= 0) {
      s.on = true;
      s.startAt = now;
      s.dur = (uint16_t)random(220, 760);
      // the flare is stronger on a bright star than on a faint one
      uint16_t amp = (uint16_t)((uint16_t)s.bright * (uint16_t)random(40, 130) / 100);
      uint16_t peak = (uint16_t)s.bright + amp;
      s.peak = (uint8_t)(peak > 255 ? 255 : peak);
      s.nextAt = now + (uint32_t)random(4000, 16000);
    }
    if (s.on) _twinkling++;

    uint8_t b = s.bright;
    if (s.on) {
      float t = (float)(now - s.startAt) / (float)s.dur;   // 0..1
      // a quick rise, a slow fade
      float k = (t < 0.2f) ? (t / 0.2f) : (1.0f - (t - 0.2f) / 0.8f);
      if (k < 0.0f) k = 0.0f;
      if (k > 1.0f) k = 1.0f;
      k = k * k * (3.0f - 2.0f * k);       // smooth the edges
      b = (uint8_t)(s.bright + (float)(s.peak - s.bright) * k);
    }

    if (b != s.cur) {
      s.cur = b;
      s.touched = true;
    }
  }
}

// Repaint the stars that changed: the sky gradient underneath them and the
// star itself.  This runs before the fireworks are drawn, so that a spark
// that flies over a star still ends up in front of it.
void Fireworks::drawTwinklingStars() {
  for (uint8_t i = 0; i < _starCount; i++) {
    Star &s = _stars[i];
    if (!s.touched) continue;
#ifdef FW_AMOLED
    // The 3x3 clearing pass may temporarily cover an adjacent star.
    s.restore = true;
#endif
    for (int16_t y = s.y - 1; y <= s.y + 1; y++) {
      if (y < 0 || y >= _horizon) continue;
      const uint16_t *sky = _skyRow[y];
      uint16_t *row = scanline(y);
      for (int16_t x = s.x - 1; x <= s.x + 1; x++) {
        if (x < 0 || x >= _w) continue;
        row[x] = sky[x & 31];
      }
    }
    drawStar(s, s.x - 1, s.y - 1, s.x + 1, s.y + 1);
  }
}

void Fireworks::buildSkyline() {
  _buildingCount = 0;
  _windowCount = 0;
  _litCount = 0;
  _changedWindow = -1;
  _lightSeed = millis();
  _nextLightAt = millis() + 400;
  const float sx = _w / 320.0f;
  const int grid = (int)fmaxf(2, roundf(4 * _scale));
  const int pad = (int)fmaxf(1, roundf(3 * _scale));
  int16_t x = (int16_t)(-random(0, 12) * sx);
  while (x < _w && _buildingCount < 16) {
    int16_t w = (int16_t)roundf(random(9, 27) * sx);
    int16_t hgt = (int16_t)roundf(random(7, 27) * _riseScale);
    Building &b = _buildings[_buildingCount++];
    b.x = x;
    b.w = w;
    b.top = (int16_t)(_horizon - hgt);

    for (int16_t wy = b.top + pad; wy < _horizon - 2; wy += grid) {
      for (int16_t wx = x + pad; wx < x + w - pad; wx += grid) {
        int roll = random(0, 100);
        bool lit = roll < 20;
        // Give dark rooms a fixed colour without consuming extra show randomness.
        bool warm = lit ? random(0, 100) < 70 : roll < 41;
        if (roll >= 50 || wx < 0 || wx >= _w ||
            _windowCount >= sizeof(_windows) / sizeof(_windows[0])) continue;
        _windows[_windowCount++] = {wx, wy, warm, lit};
        if (lit) ++_litCount;
      }
    }
    x = (int16_t)(x + w + (int)roundf(random(1, 5) * sx));
  }
}

// Switch individual rooms, responding faster to bursts than to a quiet sky.
void Fireworks::updateLights(uint32_t now) {
  _changedWindow = -1;
  if (!_windowCount) return;

  int activity = _particleCount;
  for (const Shell &s : _shells) if (s.used) activity += 30;
  if (activity > 320) activity = 320;
  // Aim for 26% to 82% of the available rooms, leaving some lit at rest.
  int target = (_windowCount * (26 + activity * 56 / 320) + 50) / 100;
  int gap = target - _litCount;
  // Interrupt a long idle pause when a new burst arrives.
  int32_t wait = (int32_t)(_nextLightAt - now);
  if (wait > 0 && !(gap > 3 && wait > 60)) return;
  // Independent sequence so window changes never alter the fireworks.
  _lightSeed = _lightSeed * 1664525u + 1013904223u;
  bool turnOn = gap > 0 || (gap == 0 && (_lightSeed & 0x100));
  if (!_litCount) turnOn = true;
  if (_litCount == _windowCount) turnOn = false;
  int i = (_lightSeed >> 16) % _windowCount;
  while (_windows[i].lit == turnOn) i = (i + 1) % _windowCount;
  _windows[i].lit = turnOn;
  _litCount += turnOn ? 1 : -1;
  _changedWindow = i;
  int jitter = (_lightSeed >> 9) & 31;
  if (gap >= -1 && gap <= 1) _nextLightAt = now + 600 + jitter * 24;
  else _nextLightAt = now + (gap > 0 ? 24 : 78) + jitter;
}

void Fireworks::drawWindow(const Window &wd) {
  uint16_t color = wd.warm ? rgb565(120, 88, 34) : rgb565(70, 96, 130);
  scanline(wd.y)[wd.x] = swap16(wd.lit ? color : rgb565(BLDG_R, BLDG_G, BLDG_B));
}

// ---------------------------------------------------------------------------
//  drawing helpers
// ---------------------------------------------------------------------------
inline void Fireworks::expandDirty(int16_t x, int16_t y) {
  if (x < _dx0) _dx0 = x;
  if (x > _dx1) _dx1 = x;
  if (y < _dy0) _dy0 = y;
  if (y > _dy1) _dy1 = y;
}

inline void Fireworks::plot(int16_t x, int16_t y, uint16_t c) {
  if (x < 0 || y < 0 || x >= _w || y >= _h) return;
  scanline(y)[x] = swap16(c);
  expandDirty(x, y);
#ifdef FW_AMOLED
  if (_trackTiles) _tiles[y >> 4] |= 1u << (x >> 5);
#endif
}

inline void Fireworks::plotLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t c) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
#ifdef FW_WAVESHARE_216
  // Trail endpoints were included in the dirty box before rendering.
  // For an in-bounds segment every Bresenham step is also in bounds.
  if (_trackTiles && (unsigned)x0 < _w && (unsigned)x1 < _w &&
      (unsigned)y0 < _h && (unsigned)y1 < _h) {
    const uint16_t pixel = swap16(c);
    for (;;) {
      scanline(y0)[x0] = pixel;
      _tiles[y0 >> 4] |= 1u << (x0 >> 5);
      if (x0 == x1 && y0 == y1) return;
      int e2 = 2 * err;
      if (e2 >= dy) { err += dy; x0 += sx; }
      if (e2 <= dx) { err += dx; y0 += sy; }
    }
  }
#endif
  for (;;) {
    plot(x0, y0, c);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

// Repaint the static part of the sky inside the given rectangle.
void Fireworks::drawSkyRegion(int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
  if (x1 < x0 || y1 < y0) return;
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x1 > _w - 1) x1 = (int16_t)(_w - 1);
  if (y1 > _horizon - 1) y1 = (int16_t)(_horizon - 1);
  if (x1 < x0 || y1 < y0) return;

  for (int16_t y = y0; y <= y1; y++) {
    const uint16_t *sky = _skyRow[y];
    uint16_t *row = scanline(y);
    // Align to the repeating pattern, then copy whole runs into PSRAM.
    int x = x0;
    while (x <= x1 && (x & 31)) { row[x] = sky[x & 31]; ++x; }
    for (; x + 31 <= x1; x += 32) {
#ifdef FW_WAVESHARE_216
      // Only last frame's effects need erasing. Clear complete tiles so
      // a moving trail cannot leave a pixel at the old rectangle edge.
      if (_trackTiles && !(_previousTiles[y >> 4] & (1u << (x >> 5)))) continue;
#endif
      memcpy(row + x, sky, 32 * sizeof(*sky));
    }
    if (x <= x1) memcpy(row + x, sky, (x1 - x + 1) * sizeof(*sky));
  }

#ifdef FW_WAVESHARE_216
  // A clean tile can still contain a halo whose centre is just outside
  // the repaint box. Clear the clipped tip before compositing any stars.
  if (_trackTiles) {
    for (uint8_t i = 0; i < _starCount; ++i) {
      const Star &s = _stars[i];
      if (s.bright <= 95) continue;
      int x = max(int(x0), min(int(x1), int(s.x)));
      int y = max(int(y0), min(int(y1), int(s.y)));
      if (abs(x - s.x) + abs(y - s.y) == 1)
        scanline(y)[x] = _skyRow[y][x & 31];
    }
  }
#endif
  for (uint8_t i = 0; i < _starCount; i++) {
    Star &s = _stars[i];
#ifdef FW_AMOLED
    // Cutting through a halo erases part of it. Transfer it again when
    // a later sky rectangle restores the whole star, even without a twinkle.
    if ((s.bright > 95 || s.restore) && s.x >= x0 - 1 && s.x <= x1 + 1 &&
        s.y >= y0 - 1 && s.y <= y1 + 1) {
      bool clipped = s.x <= x0 || s.x >= x1 || s.y <= y0 || s.y >= y1;
      if (clipped || s.restore) markTiles(s.x - 1, s.y - 1, s.x + 1, s.y + 1);
      s.restore = clipped;
    }
#endif
    drawStar(s, x0, y0, x1, y1);
  }
}

// Paint one star with the brightness it has at the moment.  The rectangle
// clips the soft halo around the brighter stars.
void Fireworks::drawStar(const Star &s, int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
  if (s.x < x0 || s.x > x1 || s.y < y0 || s.y > y1) return;
  uint8_t b = s.cur;
  uint16_t uc = rgb565(b, b, (uint8_t)(b > 200 ? 255 : b + 25));
  scanline(s.y)[s.x] = swap16(uc);
  if (s.bright > 95) {                   // brighter stars get a soft halo
    uint16_t h = swap16(scaleCol(uc, 80));
    if (s.x > x0 && s.x > 0)      scanline(s.y)[s.x - 1] = h;
    if (s.x < x1 && s.x < _w - 1) scanline(s.y)[s.x + 1] = h;
    if (s.y > y0)          scanline((s.y - 1))[s.x] = h;
    if (s.y < y1)          scanline((s.y + 1))[s.x] = h;
  }
}

// The city silhouette is drawn in front of the fireworks.
void Fireworks::drawSkyline(int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
  uint16_t bcol = swap16(rgb565(BLDG_R, BLDG_G, BLDG_B));
  for (uint8_t i = 0; i < _buildingCount; i++) {
    const Building &b = _buildings[i];
    int16_t bx0 = b.x > x0 ? b.x : x0;
    int16_t bx1 = (b.x + b.w - 1) < x1 ? (b.x + b.w - 1) : x1;
    if (bx1 < bx0) continue;
    int16_t by0 = b.top > y0 ? b.top : y0;
    int16_t by1 = (_horizon - 1) < y1 ? (_horizon - 1) : y1;
    if (by1 < by0) continue;
    for (int16_t y = by0; y <= by1; y++) {
      uint16_t *row = scanline(y);
      for (int16_t x = bx0; x <= bx1; x++) row[x] = bcol;
    }
  }
  for (uint8_t i = 0; i < _windowCount; i++) {
    const Window &wd = _windows[i];
    if (wd.x < x0 || wd.x > x1 || wd.y < y0 || wd.y > y1) continue;
    if (wd.lit) drawWindow(wd);
  }
}

// Water plus the rippling reflection of the sky.
void Fireworks::drawWater() {
  int16_t rows = (int16_t)(_h - _horizon);
  for (int16_t i = 0; i < rows; i++) {
    int16_t y = (int16_t)(_horizon + i);
    int16_t sy = (int16_t)(_horizon - 1 - i);
    if (sy < 0) break;
    float off = 2.3f * sinf(y * 0.33f + _phase) + 1.4f * sinf(y * 0.115f - _phase * 0.7f);
    int16_t shift = (int16_t)((off > 0) ? (off + 0.5f) : (off - 0.5f));
    uint16_t dim = (uint16_t)(118.0f * (1.0f - 0.32f * i / rows));
    const uint16_t *src = scanline(sy);
    uint16_t *dst = scanline(y);
    // Clamp only the edges. Work in sprite byte order to avoid two
    // byte swaps per pixel. Green straddles the two bytes.
    int left = shift < 0 ? -shift : 0;
    int right = shift > 0 ? shift : 0;
    if (left > _w) left = _w;
    if (right > _w) right = _w;
    for (int x = 0; x < left; ++x) dst[x] = swap16(scaleCol(swap16(src[0]), dim));
    for (int x = left; x < _w - right; ++x) {
      uint32_t pixel = src[x + shift];
      uint32_t r = (pixel >> 3) & 31;
      uint32_t b = (pixel >> 8) & 31;
      uint32_t g = (pixel >> 13) | ((pixel & 7) << 3);
      uint32_t green = (g * dim) >> 8;
      dst[x] = ((r * dim >> 8) << 3) | (b * dim & 0x1F00) |
               (green >> 3) | (green << 13);
    }
    for (int x = _w - right; x < _w; ++x)
      dst[x] = swap16(scaleCol(swap16(src[_w - 1]), dim));
  }
}

void Fireworks::drawHint(uint32_t now) {
  if (_hint[0] == 0) return;

  uint16_t fade = 255;
  if (_hintFading) {
    uint32_t el = now - _hintFadeAt;
    if (el >= 700) { _hint[0] = 0; _hintFading = false; _hintErase = true; return; }
    fade = (uint16_t)(255 - el * 255 / 700);
  }

  uint16_t skyc = swap16(_skyRow[overlayInsetY + 3][0]);
  uint16_t plate = lerpCol(rgb565(2, 4, 12), skyc, (uint16_t)(255 - fade));
  uint16_t txt = lerpCol(rgb565(150, 175, 210), skyc, (uint16_t)(255 - fade));

  _spr->setTextFont(1);
  _spr->setTextColor(txt, plate);
  _spr->drawString(_hint, overlayInsetX + 4, overlayInsetY + 3);
}

// ---------------------------------------------------------------------------
//  simulation
// ---------------------------------------------------------------------------
void Fireworks::addParticle(float x, float y, float vx, float vy, float life,
                            uint16_t color, uint8_t kind, float grav) {
  if (_particleCount >= FW_MAX_PARTICLES) return;
  Particle &p = _particles[_particleCount++];
  p.x = x; p.y = y;
  p.vx = vx * _scale; p.vy = vy * _scale;
  p.life = life; p.maxLife = life;
  p.color = color;
  p.kind = kind;
  p.grav = grav * _scale;
  p.trailLen = 0;
  p.trailHead = 0;
  for (uint8_t i = 0; i < FW_TRAIL; i++) { p.tx[i] = (int16_t)x; p.ty[i] = (int16_t)y; }
}

uint16_t Fireworks::flashColor() const {
  float peak = 0;
  uint16_t color = 0;
  for (const Flash &f : _flashes) {
    if (!f.used) continue;
    float intensity = f.life / f.maxLife;
    if (intensity > peak) {
      peak = intensity;
      color = f.color;
    }
  }
  return scaleCol(color, uint16_t(peak * 255));
}

void Fireworks::addFlash(float x, float y, float maxR, float life, uint16_t color) {
  for (uint8_t i = 0; i < FW_MAX_FLASHES; i++) {
    if (_flashes[i].used) continue;
    Flash &f = _flashes[i];
    f.used = true;
    f.x = x; f.y = y;
    f.r = 1.0f; f.maxR = maxR * _scale;
    f.life = life; f.maxLife = life;
    f.color = color;
    return;
  }
}

void Fireworks::explode(float x, float y, uint16_t color, uint8_t style) {
  addFlash(x, y, 15.0f, 0.32f, color);

  if (style == FAN_RING) {
    // Draw the outline first so a busy sky can drop the inner sparks.
    for (int i = 0; i < 32; ++i) {
      float a = 6.2831853f * i / 32;
      addParticle(x, y, cosf(a) * 34, sinf(a) * 34, 1.85f,
                  color, FW_STREAK, SHAPE_GRAVITY);
    }
    // Keep room for the remaining fan outlines and the centre star.
    int needed = 24;
    for (const Shell &s : _shells) {
      if (s.used && s.style == FAN_RING) needed += 32;
      if (s.used && s.style == FAN_STAR) needed += 60;
    }
    if (_particleCount + needed > FW_MAX_PARTICLES) return;
    const uint16_t petal = lerpCol(color, 0xFFFF, 80);
    for (int i = 0; i < 16; ++i) {
      float a = 6.2831853f * (i + 0.25f) / 16;
      float speed = i % 2 ? 23.0f : 16.0f;
      addParticle(x, y, cosf(a) * speed, sinf(a) * speed, 1.55f,
                  petal, FW_STREAK, SHAPE_GRAVITY);
    }
    for (int i = 0; i < 8; ++i) {
      float a = 6.2831853f * i / 8;
      addParticle(x, y, cosf(a) * 8, sinf(a) * 8, 1.15f,
                  0xFFEE, FW_SPARK, SHAPE_GRAVITY);
    }
    return;
  }
  if (style == FAN_STAR) {
    // Nest a smaller, brighter star inside the gold outline.
    for (int layer = 0; layer < 2; ++layer) {
      int n = layer ? 3 : 6;
      if (layer && _particleCount + 10 * n > FW_MAX_PARTICLES) break;
      float scale = layer ? 0.52f : 1.0f;
      float vx = 0, vy = -68 * scale;
      for (int edge = 1; edge <= 10; ++edge) {
        float a = edge * 0.62831853f;
        float radius = (edge % 2 ? 29.0f : 68.0f) * scale;
        float nx = sinf(a) * radius, ny = -cosf(a) * radius;
        for (int j = 0; j < n; ++j) {
          float t = float(j) / n;
          addParticle(x, y, vx + t * (nx - vx), vy + t * (ny - vy),
                      1.45f, layer ? 0xFFEE : color, FW_STREAK, SHAPE_GRAVITY);
        }
        vx = nx;
        vy = ny;
      }
    }
    return;
  }
  bool rainbow = (random(0, 100) < 35);
  float hueBase = random(0, 1000) / 1000.0f;
  float px = x, py = y;

  switch (style) {
    case FW_RING: {
      int n = 72;
      float sp = 72.0f;
      for (int i = 0; i < n; i++) {
        float a = 6.2831853f * i / n;
        float rr = sp * (0.92f + 0.16f * random(0, 100) / 100.0f);
        uint16_t c = rainbow ? hsvColor(hueBase + a / 6.2831853f) : color;
        addParticle(px, py, cosf(a) * rr, sinf(a) * rr, 1.0f + random(0, 50) / 100.0f,
                    c, FW_SPARK, SPARK_GRAVITY);
      }
      break;
    }
    case FW_WILLOW: {
      int n = 56;
      for (int i = 0; i < n; i++) {
        float a = 6.2831853f * i / n + random(-20, 20) / 1000.0f;
        float sp = 38.0f + random(0, 34);
        uint16_t c = rainbow ? hsvColor(hueBase + a / 6.2831853f) : color;
        addParticle(px, py, cosf(a) * sp, sinf(a) * sp, 2.0f + random(0, 90) / 100.0f,
                    c, FW_WILLOWSPARK, WILLOW_GRAVITY);
      }
      break;
    }
    case FW_CHRYSANTHEMUM: {
      int n = 120;
      for (int i = 0; i < n; i++) {
        float a = 6.2831853f * i / n + random(-15, 15) / 1000.0f;
        float z = random(-1000, 1000) / 1000.0f;
        float r = sqrtf(1.0f - z * z);
        float sp = 42.0f + random(0, 46);
        uint16_t c = rainbow ? hsvColor(hueBase + a / 6.2831853f) : color;
        addParticle(px, py, cosf(a) * r * sp, sinf(a) * r * sp,
                    1.5f + random(0, 60) / 100.0f, c, FW_SPARK, SPARK_GRAVITY);
      }
      break;
    }
    case FW_PALM: {
      int n = 22;
      for (int i = 0; i < n; i++) {
        float a = -2.6f + 2.6f * i / (n - 1) + random(-12, 12) / 1000.0f;
        float sp = 95.0f + random(0, 45);
        addParticle(px, py, cosf(a) * sp, sinf(a) * sp, 1.3f + random(0, 50) / 100.0f,
                    color, FW_STREAK, 74.0f);
      }
      break;
    }
    case FW_DOUBLE: {
      int n = 44;
      float sp = 70.0f;
      for (int i = 0; i < n; i++) {
        float a = 6.2831853f * i / n;
        uint16_t c = rainbow ? hsvColor(hueBase + a / 6.2831853f) : color;
        addParticle(px, py, cosf(a) * sp, sinf(a) * sp, 1.1f + random(0, 40) / 100.0f,
                    c, FW_SPARK, SPARK_GRAVITY);
        addParticle(px, py, cosf(a) * sp, sinf(a) * sp * 0.22f, 1.1f + random(0, 40) / 100.0f,
                    c, FW_SPARK, SPARK_GRAVITY);
      }
      break;
    }
    case FW_HEART: {
      int n = 84;
      for (int i = 0; i < n; i++) {
        float t = 6.2831853f * i / n;
        float st = sinf(t), ct = cosf(t);
        float hx = 16.0f * st * st * st;
        float hy = -(13.0f * ct - 5.0f * cosf(2 * t) - 2.0f * cosf(3 * t) - cosf(4 * t));
        uint16_t c = rainbow ? hsvColor(hueBase + t / 6.2831853f) : color;
        addParticle(px, py, hx * 2.4f, hy * 2.4f, 0.85f + random(0, 25) / 100.0f,
                    c, FW_SPARK, 16.0f);
      }
      break;
    }
    case FW_STAR: {
      // five sharp points: |cos(2.5a)|^0.42 peaks every 72 degrees
      int n = 60;
      for (int i = 0; i < n; i++) {
        float a = 6.2831853f * i / n;
        float lobe = powf(fabsf(cosf(2.5f * a)), 0.42f);
        float sp = 28.0f + 42.0f * lobe;
        float aa = a - 0.3141593f;          // rotate so a point faces up
        uint16_t c = rainbow ? hsvColor(hueBase + a / 6.2831853f) : color;
        addParticle(px, py, cosf(aa) * sp, sinf(aa) * sp,
                    SHAPE_LIFE - 0.10f + random(0, 30) / 100.0f,
                    c, FW_SPARK, SHAPE_GRAVITY);
      }
      break;
    }
    case FW_FLOWER: {
      // five petals: |cos(2.5a)| has five maxima per turn
      int n = 56;
      for (int i = 0; i < n; i++) {
        float a = 6.2831853f * i / n;
        float petal = 0.30f + 0.70f * fabsf(cosf(2.5f * a));
        float sp = 70.0f * petal;
        float aa = a - 0.3141593f;
        uint16_t c = rainbow ? hsvColor(hueBase + a / 6.2831853f) : color;
        addParticle(px, py, cosf(aa) * sp, sinf(aa) * sp,
                    SHAPE_LIFE - 0.05f + random(0, 35) / 100.0f,
                    c, FW_SPARK, SHAPE_GRAVITY);
      }
      break;
    }
    case FW_SPIRAL: {
      // two arms; radius and angle both grow along an arm, so the sparks
      // lie on a spiral while they fly outwards.  Two arms with a twist of
      // about 140 degrees read as one clean spiral, three read as a
      // pinwheel.
      const int arms = 2, steps = 22;
      for (int k = 0; k < arms; k++) {
        float a0 = 6.2831853f * k / arms;
        for (int j = 0; j < steps; j++) {
          float s = (float)j / (steps - 1);
          float a = a0 + 2.4f * s;
          float sp = 20.0f + 50.0f * s;
          uint16_t c = rainbow ? hsvColor(hueBase + a / 6.2831853f) : color;
          addParticle(px, py, cosf(a) * sp, sinf(a) * sp,
                      SHAPE_LIFE - 0.10f + random(0, 30) / 100.0f,
                      c, FW_SPARK, SHAPE_GRAVITY);
        }
      }
      break;
    }
    case FW_CASCADE: {
      // a curtain of sparks that sags down under its own weight
      int n = 56;
      for (int i = 0; i < n; i++) {
        float t = (float)i / (n - 1);
        float ox = (t - 0.5f) * 104.0f;              // horizontal fan
        float vx = ox * 0.45f;                       // slight outward drift
        float vy = -(10.0f + random(0, 26));          // gentle lift
        uint16_t c = rainbow ? hsvColor(hueBase + t) : color;
        addParticle(px + ox * 0.50f * _scale, py - 6.0f * _scale, vx, vy,
                    0.85f + random(0, 25) / 100.0f, c, FW_WILLOWSPARK, 85.0f);
      }
      break;
    }
    case FW_CRACKLE_BALL: {
      // tight ball of flickering glitter, the classic "blue ball"
      int n = 64;
      for (int i = 0; i < n; i++) {
        float a = 6.2831853f * i / n + random(-20, 20) / 1000.0f;
        float z = random(-1000, 1000) / 1000.0f;
        float r = sqrtf(1.0f - z * z);
        float sp = 22.0f + random(0, 34);
        uint16_t c = rainbow ? hsvColor(hueBase + a / 6.2831853f)
                             : ((i & 1) ? 0xFFFF : ICE_COL);
        addParticle(px, py, cosf(a) * r * sp, sinf(a) * r * sp,
                    1.50f + random(0, 70) / 100.0f, c, FW_CRACKLE, 10.0f);
      }
      break;
    }
    case FW_COMET: {
      // a few very fast streaks, all heading the same way
      int n = 14;
      // Head for the far side of the screen and fall slightly, so the
      // streak crosses the sky instead of leaving straight up.
      float base = (px < _w * 0.5f ? 0.0f : 3.14159265f)
                   + (float)random(-35, 35) / 100.0f + 0.12f;
      for (int i = 0; i < n; i++) {
        float a = base + (float)random(-22, 22) / 100.0f;
        float sp = (150.0f + random(0, 70)) * (0.60f + 0.40f * (float)i / n);
        uint16_t c = rainbow ? hsvColor(hueBase + (float)i / n) : color;
        addParticle(px, py, cosf(a) * sp, sinf(a) * sp,
                    0.85f + random(0, 45) / 100.0f, c, FW_STREAK, 20.0f);
      }
      break;
    }
    default: {   // FW_SPHERE
      int n = 84;
      for (int i = 0; i < n; i++) {
        float a = 6.2831853f * i / n + random(-18, 18) / 1000.0f;
        float z = random(-1000, 1000) / 1000.0f;
        float r = sqrtf(1.0f - z * z);
        float sp = 52.0f + random(0, 46);
        uint16_t c = rainbow ? hsvColor(hueBase + a / 6.2831853f) : color;
        addParticle(px, py, cosf(a) * r * sp, sinf(a) * r * sp - 10.0f,
                    1.0f + random(0, 60) / 100.0f, c, FW_SPARK, SPARK_GRAVITY);
      }
      break;
    }
  }
}

void Fireworks::launch(uint8_t style) {
  if (!_fb) return;
  if (style >= FW_STYLE_COUNT) style = (uint8_t)random(0, FW_STYLE_COUNT);

  Shell *s = nullptr;
  for (uint8_t i = 0; i < FW_MAX_SHELLS; i++) {
    if (!_shells[i].used) { s = &_shells[i]; break; }
  }
  if (!s) return;

  static const uint16_t palette[] = {
    0xF800, 0xFC00, 0xFFE0, 0x07E0, 0x07FF,
    0x001F, 0x8010, 0xF81F, 0xFFFF, 0xFD20
  };
  const uint8_t paletteSize = sizeof(palette) / sizeof(palette[0]);

  s->used = true;
  int margin = (int)roundf(26 * _scale);
  s->x = (float)random(margin, _w - margin);
  s->y = (float)(_horizon + random(0, 3));
  s->vx = (float)random(-10, 10) * _scale;
  s->color = palette[random(0, paletteSize)];
  s->style = style;
  if (isShapeStyle(style)) {
    // Rise to a fixed height and burst just past the apex, so that the
    // outline always has room and is not clipped by the top edge.
    s->vy = -131.0f;
    s->fuseAt = millis() + 1300;
  } else {
    s->vy = -(128.0f + random(0, 34));
    s->fuseAt = millis() + (uint32_t)random(950, 1450);
  }
  s->vy *= _riseScale;
  s->trailLen = 0;
  s->trailHead = 0;
  for (uint8_t i = 0; i < FW_TRAIL; i++) { s->tx[i] = (int16_t)s->x; s->ty[i] = (int16_t)s->y; }
}

bool Fireworks::launchRainbowFan() {
  if (!_fb) return false;
  static const uint16_t colors[] = {
    0xF986, 0xFC40, 0x67E8, 0xFEA0, 0x07FF, 0x449F, 0xD21F
  };
  // Reserve a complete fan or leave the current show alone.
  Shell *slots[7];
  int count = 0;
  for (Shell &s : _shells) {
    if (!s.used) slots[count++] = &s;
    if (count == 7) break;
  }
  if (count < 7) return false;

  const uint32_t now = millis();
  for (int i = 0; i < 7; ++i) {
    const int lane = i - 3;
    const int delayMs = 1360 - 140 * abs(lane);
    const float t = delayMs * 0.001f;
    // Solve for an arc of burst positions above the skyline.
    const float rise = (84 - 3 * lane * lane) * _riseScale;
    Shell &s = *slots[i];
    s.used = true;
    s.x = _w * 0.5f;
    s.y = _horizon;
    s.vx = lane * _w * 0.13f / t;
    s.vy = -rise / t - 0.5f * SHELL_GRAVITY * _riseScale * t;
    s.fuseAt = now + delayMs;
    s.style = lane ? FAN_RING : FAN_STAR;
    s.color = colors[i];
    s.trailLen = s.trailHead = 0;
  }
  return true;
}

void Fireworks::finale(uint8_t count) {
  if (!_fb) return;
  if (count > FW_MAX_SHELLS) count = FW_MAX_SHELLS;
  for (uint8_t i = 0; i < count; i++) {
    if (_queueCount >= FW_MAX_SHELLS) break;
    _queue[_queueCount++] = (uint8_t)random(0, FW_STYLE_COUNT);
  }
  _nextQueueAt = millis() + 120;
}

void Fireworks::setAutoIntervals(uint32_t shellMs, uint32_t dragonMs) {
  uint32_t now = millis();
  if (shellMs != _shellInterval) {
    _shellInterval = shellMs;
    _nextAutoAt = now + (shellMs == RandomInterval ? 600 : shellMs);
  }
  if (dragonMs != _dragonInterval) {
    _dragonInterval = dragonMs;
    _nextDragonAt = now + dragonMs;
  }
}

// Keep meteor randomness independent of the shell and dragon sequences.
float Fireworks::meteorSample() {
  _meteorSeed = 1664525u * _meteorSeed + 1013904223u;
  return (_meteorSeed >> 16) / 65536.f;
}

void Fireworks::scheduleMeteor(uint32_t now) {
  if (_meteorInterval)
    _nextMeteorAt = now + uint32_t(_meteorInterval * (0.7f + 0.6f * meteorSample()));
}

void Fireworks::setMeteorInterval(uint32_t ms) {
  if (ms == _meteorInterval) return;
  _meteorInterval = ms;
  for (Meteor &m : _meteors) m.duration = 0;
  scheduleMeteor(millis());
}

void Fireworks::startMeteor(Meteor &m, uint32_t start) {
  m.start = start;
  m.duration = 620 + uint32_t(260 * meteorSample());
  m.x = _w * (0.04f + 0.30f * meteorSample());
  m.y = _horizon * (0.06f + 0.19f * meteorSample());
  m.dx = _w * (0.35f + 0.26f * meteorSample());
  m.dy = _horizon * (0.24f + 0.28f * meteorSample());
  if (meteorSample() < 0.5f) {
    m.x = _w - 1 - m.x;
    m.dx = -m.dx;
  }
  float size = meteorSample(), hue = meteorSample();
  m.radius = size < 0.70f ? 1 : size < 0.95f ? 2 : 3;
  m.tint = hue < 0.50f ? 0xC6FF : hue < 0.92f ? 0x659F : 0xFD67;
  m.brightness = 0.35f + 0.15f * m.radius + 0.48f * meteorSample();
  // Choose a physical trail length independently of the flight distance.
  float distance = sqrtf(m.dx * m.dx + m.dy * m.dy);
  m.tail = fminf(0.8f, (28.f + 69.f * meteorSample()) * _scale / distance);
  m.fragments = meteorSample() < (m.radius == 1 ? 0.12f : 0.48f);
  m.spread = 3.f + 4.f * meteorSample();
}

void Fireworks::updateMeteors(uint32_t now) {
  if (!_meteorInterval) return;
  if (int32_t(now - _nextMeteorAt) >= 0) {
    // Stagger arrivals, keeping the entire group within the shortest menu interval.
    float roll = meteorSample();
    int count = roll < 0.55f ? 1 : roll < 0.85f ? 2 : 3;
    uint32_t start = now;
    for (int i = 0; i < count; ++i) {
      if (i) start += 60 + uint32_t(60 * meteorSample());
      startMeteor(_meteors[i], start);
    }
    scheduleMeteor(now);
  }
  for (Meteor &m : _meteors) {
    if (!m.duration || int32_t(now - m.start) < 0) continue;
    uint32_t age = now - m.start;
    if (age >= m.duration) { m.duration = 0; continue; }
    float t = float(age) / m.duration;
    int pad = m.fragments && t > 0.68f ? int(ceilf(m.spread * _scale)) + 2 : m.radius + 1;
    for (float p : {t, fmaxf(0.f, t - m.tail)}) {
      int x = int(m.x + m.dx * p), y = int(m.y + m.dy * p);
      expandDirty(x - pad, y - pad);
      expandDirty(x + pad, y + pad);
    }
  }
}

void Fireworks::renderMeteor(const Meteor &m, uint32_t now) {
  if (!m.duration || int32_t(now - m.start) < 0) return;
  float t = float(now - m.start) / m.duration;
  float light = m.brightness * fminf(1.f, fminf(t * 7.f, (1.f - t) * 3.f));
  if (m.fragments)
    light += 0.46f * fmaxf(0.f, 1.f - fabsf(t - 0.74f) / 0.085f);
  light = fminf(light, 1.f);
  float x = m.x + t * m.dx, y = m.y + t * m.dy;
  float length = fmaxf(fabsf(m.dx), m.dy);
  auto glow = [&](int px, int py, uint16_t color, float alpha) {
    if (px < 0 || px >= _w || py < 0 || py >= _horizon) return;
    uint16_t bg = swap16(scanline(py)[px]);
    plot(px, py, lerpCol(bg, color, uint16_t(256 * light * alpha)));
  };
  // Sample along the dominant axis to keep the streak continuous at low FPS.
  for (int i = int(length * fminf(t, m.tail)); i >= 0; --i) {
    float lag = i / length;
    float a = 1.f - lag / m.tail;
    int px = int(x - m.dx * lag + 0.5f), py = int(y - m.dy * lag + 0.5f);
    float halo = 0.14f * m.radius * a * a;
    glow(px, py - 1, m.tint, halo);
    glow(px, py + 1, m.tint, halo);
    glow(px, py, lerpCol(m.tint, 0xFFFF, uint16_t(205 * a * a)), a * a);
  }
  int hx = int(x + 0.5f), hy = int(y + 0.5f);
  for (int j = -m.radius; j <= m.radius; ++j)
    for (int i = -m.radius; i <= m.radius; ++i) {
      int r2 = i*i + j*j;
      if (r2 <= m.radius * m.radius)
        glow(hx+i, hy+j, r2 ? m.tint : 0xFFFF, 1.f / (1.f + r2 * 2.f / m.radius));
    }

  // Fragments retain forward momentum but slow and drift apart after the flash.
  if (m.fragments && t > 0.68f) {
    float u = (t - 0.68f) / 0.32f;
    for (int k = 0; k < 4; ++k) {
      float lag = m.tail * u * u * (0.22f + 0.2f * k);
      float drift = (k % 2 ? 1.f : -1.f) * u * m.spread * _scale * (0.4f + 0.2f * k);
      int px = int(x - lag * m.dx - drift * m.dy / length + 0.5f);
      int py = int(y - lag * m.dy + drift * m.dx / length + 0.5f);
      glow(px, py, lerpCol(m.tint, 0xFFFF, 120), 0.95f - 0.45f * u);
    }
  }
}

void Fireworks::resumeAfterMenu() {
  if (!_fb) return;
  // Keep every active countdown and phase aligned when the menu hid the animation.
  uint32_t now = millis();
  uint32_t paused = now - _lastUpdate;
  _nextAutoAt += paused;
  _nextDragonAt += paused;
  _nextMeteorAt += paused;
  for (Meteor &m : _meteors) if (m.duration) m.start += paused;
  for (Shell &s : _shells) if (s.used) s.fuseAt += paused;
  if (_stars) {
    for (uint8_t i = 0; i < _starCount; ++i) {
      if (_stars[i].on) _stars[i].startAt += paused;
      _stars[i].nextAt += paused;
    }
  }
  _nextLightAt += paused;
  if (_hintFading) _hintFadeAt += paused;
  if (_queueCount) _nextQueueAt += paused;
  _lastUpdate = now;
  _forceFull = true;
}

void Fireworks::clearSky() {
  for (Meteor &m : _meteors) m.duration = 0;
  scheduleMeteor(millis());
  _particleCount = 0;
  for (uint8_t i = 0; i < FW_MAX_SHELLS; i++) _shells[i].used = false;
  for (uint8_t i = 0; i < FW_MAX_FLASHES; i++) _flashes[i].used = false;
  _queueCount = 0;
  _dragon.used = false;
  _dragon.finaleLeft = 0;
  _nextDragonAt = millis() + _dragonInterval;
}

void Fireworks::setVortex(bool active, float x, float y) {
  _vortexActive = active;
  if (active) {
    _vortexX = x;
    _vortexY = y;
  }
}

void Fireworks::setHint(const char *text) {
  strncpy(_hint, text, FW_MAX_HINT - 1);
  _hint[FW_MAX_HINT - 1] = 0;
  _hintFadeAt = 0;
  _hintFading = false;
  _hintErase = false;
}

void Fireworks::dismissHint() {
  if (_hint[0] && !_hintFading) {
    _hintFading = true;
    _hintFadeAt = millis();
  }
}

bool Fireworks::setRotation(uint8_t r) {
  if (!_tft) return false;
  _tft->setRotation(r);
  if (_tft->width() != _w || _tft->height() != _h) {
    char hint[FW_MAX_HINT];
    memcpy(hint, _hint, sizeof(hint));
    bool restore = !_hintFading;
    if (!begin(*_tft)) return false;
    if (restore) setHint(hint);
    return true;
  }
  _rotation = _tft->getRotation();
  _forceFull = true;      // repaint and push the whole scene again
  _pdx0 = 0; _pdy0 = 0; _pdx1 = -1; _pdy1 = -1;
  return true;
}

bool Fireworks::busy() const {
  if (!_fb) return false;
  for (const Meteor &m : _meteors) if (m.duration) return true;
  if (_particleCount) return true;
  if (_dragon.used) return true;
  for (uint8_t i = 0; i < FW_MAX_SHELLS; i++) if (_shells[i].used) return true;
  return false;
}

// ---------------------------------------------------------------------------
//  rendering
// ---------------------------------------------------------------------------
void Fireworks::renderShells() {
  for (uint8_t i = 0; i < FW_MAX_SHELLS; i++) {
    Shell &s = _shells[i];
    if (!s.used) continue;

    const uint16_t trailColor = s.style == FAN_RING ? s.color : 0xFD20;
    uint8_t n = s.trailLen;
    if (n > 0) {
      int16_t px = s.tx[(s.trailHead + FW_TRAIL - n) % FW_TRAIL];
      int16_t py = s.ty[(s.trailHead + FW_TRAIL - n) % FW_TRAIL];
      for (uint8_t k = 0; k < n; k++) {
        int16_t cx = s.tx[(s.trailHead + FW_TRAIL - n + k) % FW_TRAIL];
        int16_t cy = s.ty[(s.trailHead + FW_TRAIL - n + k) % FW_TRAIL];
        float f = (float)(k + 1) / n;
        uint16_t c = scaleCol(trailColor, (uint16_t)(255.0f * f * f));
        if (k > 0) plotLine(px, py, cx, cy, c);
        else plot(cx, cy, c);
        px = cx; py = cy;
      }
    }
    // bright head
    plot((int16_t)s.x, (int16_t)s.y, 0xFFFF);
    plot((int16_t)s.x + 1, (int16_t)s.y, scaleCol(0xFFE0, 200));
    plot((int16_t)s.x, (int16_t)s.y + 1, scaleCol(0xFFE0, 200));
  }
}

void Fireworks::renderParticles() {
  for (uint16_t i = 0; i < _particleCount; i++) {
    Particle &p = _particles[i];
    float lf = p.life / p.maxLife;
    uint16_t fade = (uint16_t)(255.0f * lf * lf);
    if (p.kind == FW_CRACKLE && random(0, 100) < 45) fade = (uint16_t)(fade * 0.22f);

    uint8_t n = p.trailLen;
    if (n > 0) {
      int16_t px = p.tx[(p.trailHead + FW_TRAIL - n) % FW_TRAIL];
      int16_t py = p.ty[(p.trailHead + FW_TRAIL - n) % FW_TRAIL];
      for (uint8_t k = 0; k < n; k++) {
        int16_t cx = p.tx[(p.trailHead + FW_TRAIL - n + k) % FW_TRAIL];
        int16_t cy = p.ty[(p.trailHead + FW_TRAIL - n + k) % FW_TRAIL];
        float f = (float)(k + 1) / n;
        uint16_t c = scaleCol(p.color, (uint16_t)(fade * (0.10f + 0.90f * f * f)));
        if (k > 0) plotLine(px, py, cx, cy, c);
        else plot(cx, cy, c);
        px = cx; py = cy;
      }
    }
    // head, white hot right after the burst
    uint16_t hc = p.color;
    float age = p.maxLife - p.life;
    if (age < 0.09f) hc = lerpCol(p.color, 0xFFFF, 0.75f);
    uint16_t c = scaleCol(hc, fade);
    int16_t hx = (int16_t)p.x, hy = (int16_t)p.y;
    plot(hx, hy, c);
    if (p.kind == FW_STREAK) {
      plot((int16_t)(hx + 1), hy, scaleCol(c, 150));
      plot((int16_t)(hx - 1), hy, scaleCol(c, 150));
      plot(hx, (int16_t)(hy + 1), scaleCol(c, 150));
      plot(hx, (int16_t)(hy - 1), scaleCol(c, 150));
    }
  }
}

void Fireworks::renderFlashes() {
  for (uint8_t i = 0; i < FW_MAX_FLASHES; i++) {
    Flash &f = _flashes[i];
    if (!f.used) continue;
    float t = 1.0f - f.life / f.maxLife;          // 0 -> 1
    float r = f.maxR * (0.25f + 0.75f * t);
    uint16_t bright = (uint16_t)(255.0f * (1.0f - t) * (1.0f - t));
    if (bright < 6) { f.used = false; continue; }
    uint16_t c = scaleCol(lerpCol(f.color, 0xFFFF, 0.45f), bright);
    int steps = (int)(r * 6.0f);
    if (steps < 8) steps = 8;
    for (int k = 0; k < steps; k++) {
      float a = 6.2831853f * k / steps;
      plot((int16_t)(f.x + cosf(a) * r), (int16_t)(f.y + sinf(a) * r), c);
    }
    // soft core
    plot((int16_t)f.x, (int16_t)f.y, scaleCol(0xFFFF, bright));
  }
}

// ---------------------------------------------------------------------------
//  the fire dragon
//
//  The head is the only thing that is really simulated: it sweeps across the
//  screen while it wriggles up and down.  The body is sampled from the path
//  the head has travelled, so it follows the head for free and costs
//  nothing but a few draws.
// ---------------------------------------------------------------------------
void Fireworks::launchDragon() {
  if (!_fb) return;
  Dragon &d = _dragon;
  if (d.used) return;                 // one dragon at a time

  _nextDragonAt = millis() + _dragonInterval;
  d.used = true;
  d.state = 0;                        // crossing the screen
  d.heading = (random(0, 100) < 50) ? 0.0f : 3.14159265f;
  d.turnDir = (d.heading == 0.0f) ? 1.0f : -1.0f;
  d.turnTarget = d.heading + d.turnDir * 3.14159265f;
  d.speed = 92.0f + random(0, 22);
  d.baseY = 34.0f + random(0, 24);    // height of the serpentine
  d.baseY += (_horizon / _scale - 138.0f) * 0.46f;
  d.amp = 16.0f + random(0, 7);       // how much it wriggles
  d.drift = (random(0, 100) < 50) ? -6.0f : 6.0f;   // slow climb or dive
  d.arcY = 0.0f;
  d.swimSlope = 0.0f;
  d.phase = (float)random(0, 628) / 100.0f;
  d.fade = 1.0f;
  d.sparkAt = 0.0f;
  d.coilTime = 0.0f;
  d.finaleLeft = 0;
  d.x = (d.heading == 0.0f) ? -20.0f : _flightWidth + 20.0f;
  d.y = d.baseY;
  d.pathHead = 0;
  d.pathCount = 0;
  d.lastX = d.x;
  d.lastY = d.y;
  for (uint8_t i = 0; i < FW_DRAGON_PATH; i++) {
    d.px[i] = d.x;
    d.py[i] = d.y;
  }
}

static constexpr float DRAGON_AFTERGLOW = 0.85f;

Fireworks::DragonCue Fireworks::dragonCue() const {
  const Dragon &d = _dragon;
  return {d.phase, dragonProgress(d.coilTime, 0, GOLD_BURST),
          d.finaleLeft / DRAGON_AFTERGLOW, d.used, d.used && d.coilTime >= GOLD_BURST};
}

void Fireworks::updateDragon(float dt) {
  Dragon &d = _dragon;
  if (d.finaleLeft > 0) d.finaleLeft = fmaxf(0, d.finaleLeft - dt);
  if (!d.used) return;

  d.phase += dt * 3.6f;

  // --- steering ------------------------------------------------------------
  if (d.state == 0) {
    // crossing the screen, turn around before running off the edge
    if ((d.heading == 0.0f && d.x > _flightWidth - 26.0f) ||
        (d.heading != 0.0f && d.x < 26.0f)) {
      d.state = 1;
    }
  } else if (d.state == 1) {
    // turning around, the arc dips down towards the water
    d.heading += d.turnDir * DRAGON_TURN_RATE * dt;
    if ((d.turnDir > 0.0f && d.heading >= d.turnTarget) ||
        (d.turnDir < 0.0f && d.heading <= d.turnTarget)) {
      d.heading = d.turnTarget;
      d.state = 2;
    }
  }

  const float mx = _flightWidth * 0.5f, my = (_horizon / _scale) * 0.46f;
  const float radius = 30.0f;
  if (d.state == 2 && (d.x - mx) * d.turnDir <= d.speed * dt) {
    d.state = 3;
    d.x = mx;
    d.y = my + radius;
  } else if (d.state == 3) {
    // Enter at the bottom tangent, spiral inward, then hold the pose.
    const float previous = d.coilTime;
    d.coilTime += dt;
    if (d.coilTime >= SHED_START) {
      // Emit each retired segment once, even when a frame spans several.
      int count = d.segments();
      int before = visibleSegments(previous, count);
      int after = visibleSegments(d.coilTime, count);
      for (int k = before - 1; k >= after; --k) {
        int i = (d.pathHead + FW_DRAGON_PATH - k) % FW_DRAGON_PATH;
        for (int j = 0; j < 2; ++j) {
          addParticle(d.px[i] * _scale, d.py[i] * _scale, random(-15, 16), random(-22, 9),
                      1.2f + random(0, 46) * 0.01f, j ? 0xFFDA : 0xFE60,
                      FW_SPARK, 30.0f);
        }
      }
      if (previous < GOLD_BURST && d.coilTime >= GOLD_BURST) {
        addFlash(d.x * _scale, d.y * _scale, 34.0f, 0.42f, 0xFFDA);
        for (int i = 0; i < 72; ++i) {
          float a = 6.2831853f * i / 72;
          float speed = random(102, 124);
          addParticle(d.x * _scale, d.y * _scale, cosf(a) * speed, sinf(a) * speed,
                      1.65f, i % 3 ? 0xFEA0 : 0xFFDA, FW_SPARK, 36.0f);
        }
      }
      if (d.coilTime >= COLOR_BURST) {
        d.used = false;
        d.finaleLeft = DRAGON_AFTERGLOW;
        explodeDragon(d.x * _scale, d.y * _scale);
        // Keep the finale clear without shortening a longer fixed interval.
        uint32_t resume = millis() + 1500;
        if (_shellInterval == RandomInterval || (int32_t)(resume - _nextAutoAt) > 0)
          _nextAutoAt = resume;
      }
      return;
    }
    float t = fminf(1.0f, d.coilTime / COIL_END);
    float u = t * (0.72f + 0.28f * t);
    float a = 9.424778f * u;  // 1.5 revolutions
    float r = radius - 22.0f * u;
    float x = mx - d.turnDir * r * sinf(a);
    float y = my + r * cosf(a);
    if (x != d.x || y != d.y) d.heading = atan2f(y - d.y, x - d.x);
    d.x = x;
    d.y = y;
  } else {
    float oldY = d.y;
    float stepY = sinf(d.heading) * d.speed * dt;
    d.x += cosf(d.heading) * d.speed * dt;
    d.arcY += stepY;
    if (d.state == 2) d.arcY = fmaxf(0.0f, d.arcY - 26.0f * dt);
    d.baseY += d.drift * dt;
    d.y = d.baseY + d.arcY + d.amp * sinf(d.phase)
                          + d.amp * 0.34f * sinf(d.phase * 2.3f + 1.1f);
    if (d.state == 2) {
      float u = fminf(1.0f, fabsf(d.x - mx) / 120.0f);
      d.y = my + radius + (d.y - my - radius) * u * u * (3.0f - 2.0f * u);
    }

    // Follow the actual rise and fall, including drift and the return curve.
    // Ignore the spawn jump and subtract the turn already present in heading.
    if (d.pathCount && dt > 0.f) {
      float slope = (d.y - oldY - stepY) / (d.speed * dt);
      slope = fmaxf(-1.2f, fminf(1.2f, slope));
      d.swimSlope += (slope - d.swimSlope) * (dt / (0.04f + dt));
    }
  }

  // record the head path every few pixels; the body is sampled back from it
  float ddx = d.x - d.lastX, ddy = d.y - d.lastY;
  float distance = sqrtf(ddx * ddx + ddy * ddy);
  while (distance >= FW_DRAGON_STEP) {
    float step = FW_DRAGON_STEP / distance;
    d.lastX += ddx * step;
    d.lastY += ddy * step;
    distance -= FW_DRAGON_STEP;
    ddx = d.x - d.lastX;
    ddy = d.y - d.lastY;
    d.pathHead = (uint8_t)((d.pathHead + 1) % FW_DRAGON_PATH);
    d.px[d.pathHead] = d.lastX;
    d.py[d.pathHead] = d.lastY;
    if (d.pathCount < FW_DRAGON_PATH) d.pathCount++;
  }

  // shed embers off the body, hot ones drift upwards
  d.sparkAt -= dt;
  if (d.sparkAt <= 0.0f) {
    d.sparkAt = 0.030f;
    uint8_t k = (uint8_t)random(0, FW_EMBER_SEGS);
    if (k < d.pathCount) {
      uint8_t idx = (uint8_t)((d.pathHead + FW_DRAGON_PATH - k) % FW_DRAGON_PATH);
      float f = 1.0f - (float)k / FW_EMBER_SEGS;
      uint16_t c = scaleCol(lerpCol(0xF800, 0xFFE0, (uint16_t)(256 * f)),
                            (uint16_t)(230.0f * d.fade));
      bool up = (random(0, 100) < 45);
      addParticle((d.px[idx] + (float)random(-30, 30) / 10.0f) * _scale,
                  (d.py[idx] + (float)random(-30, 30) / 10.0f) * _scale,
                  (float)random(-26, 26), up ? (float)random(-70, -10)
                                            : (float)random(-30, 16),
                  0.50f + random(0, 55) / 100.0f, c, FW_SPARK, 34.0f);
    }
  }
}

// The dragon turns into a big firework in the middle of the sky.
void Fireworks::explodeDragon(float x, float y) {
  addFlash(x, y, 56.0f, 0.60f, 0xFFE0);
  addFlash(x, y, 24.0f, 0.85f, 0xFFFF);

  // Scale all layers together if a manual salvo is still in the air.
  int available = FW_MAX_PARTICLES - _particleCount;
  float budget = fminf(1.0f, available / 388.0f);
  int n = (int)(170 * budget);
  for (int i = 0; i < n; i++) {
    float a = 6.2831853f * i / n;
    float z = random(-1000, 1000) / 1000.0f;
    float r = sqrtf(1.0f - z * z);
    float sp = 86.0f + random(0, 78);
    uint16_t c = hsvColor((float)i / n);
    addParticle(x, y, cosf(a) * r * sp, sinf(a) * r * sp,
                1.70f + random(0, 70) / 100.0f, c, FW_SPARK, 44.0f);
  }

  // two rings through it, one flat and one upright
  int m = (int)(84 * budget);
  for (int i = 0; i < m; i++) {
    float a = 6.2831853f * i / m;
    uint16_t c = hsvColor(a / 6.2831853f + 0.5f);
    addParticle(x, y, cosf(a) * 146.0f, sinf(a) * 146.0f,
                1.30f + random(0, 30) / 100.0f, c, FW_SPARK, 38.0f);
    addParticle(x, y, cosf(a) * 120.0f, sinf(a) * 120.0f * 0.25f,
                1.30f + random(0, 30) / 100.0f, c, FW_SPARK, 38.0f);
  }

  // willow strands that fall down out of the burst
  for (int i = 0; i < (int)(50 * budget); i++) {
    float a = (float)random(0, 628) / 100.0f;
    float sp = 26.0f + random(0, 34);
    addParticle(x, y, cosf(a) * sp, sinf(a) * sp,
                2.30f + random(0, 80) / 100.0f, 0xFFE0, FW_WILLOWSPARK, 96.0f);
  }
}

void Fireworks::dragonBlob(float cx, float cy, float r, uint16_t c) {
  cx *= _scale; cy *= _scale; r *= _scale;
  int16_t ri = (int16_t)(r + 0.5f);
  if (ri < 0) ri = 0;
  int16_t x0 = (int16_t)cx - ri, x1 = (int16_t)cx + ri;
  int16_t y0 = (int16_t)cy - ri, y1 = (int16_t)cy + ri;
  for (int16_t y = y0; y <= y1; y++) {
    float dy = y - cy;
    for (int16_t x = x0; x <= x1; x++) {
      float dx = x - cx;
      if (dx * dx + dy * dy <= (float)ri * ri) plot(x, y, c);
    }
  }
}

void Fireworks::dragonStroke(float x0, float y0, float w0, float x1, float y1,
                             float w1, uint16_t c) {
  x0 *= _scale; y0 *= _scale; w0 *= _scale;
  x1 *= _scale; y1 *= _scale; w1 *= _scale;
  // A tapered band: walk along the longer axis and fill the cross section
  // there.  Drawing a row of short cross bars instead would leave gaps and
  // the body would look like a string of beads.
  float dx = x1 - x0, dy = y1 - y0;
  float adx = fabsf(dx), ady = fabsf(dy);
#ifdef FW_WAVESHARE_216
  // Tapered whiskers and tail strokes bypass plot(), including the spans
  // between adjacent path samples. Track their actual extent as well.
  int pad = (int)ceilf(fmaxf(w0, w1)) + 1;
  int left = (int)fminf(x0, x1) - pad, right = (int)fmaxf(x0, x1) + pad;
  int top = (int)fminf(y0, y1) - pad, bottom = (int)fmaxf(y0, y1) + pad;
  expandDirty(left, top);
  expandDirty(right, bottom);
  markTiles(left, top, right, bottom);
#endif
  int steps = (int)ceilf(adx > ady ? adx : ady);
  if (steps < 1) steps = 1;
  // The full path is already marked dirty. Clip once per span.
  const uint16_t pixel = swap16(c);
  const float invSteps = 1.f / steps;
  for (int i = 0; i <= steps; i++) {
    float t = i * invSteps;
    float x = x0 + dx * t;
    float y = y0 + dy * t;
    float w = w0 + (w1 - w0) * t;
    if (adx >= ady) {
      int16_t xi = (int16_t)x;
      int16_t ya = (int16_t)(y - w), yb = (int16_t)(y + w);
      if (xi < 0 || xi >= _w) continue;
      if (ya < 0) ya = 0;
      if (yb >= _h) yb = _h - 1;
      for (int yy = ya; yy <= yb; ++yy) scanline(yy)[xi] = pixel;
    } else {
      int16_t yi = (int16_t)y;
      int16_t xa = (int16_t)(x - w), xb = (int16_t)(x + w);
      if (yi < 0 || yi >= _h) continue;
      if (xa < 0) xa = 0;
      if (xb >= _w) xb = _w - 1;
      uint16_t *row = scanline(yi);
      for (int xx = xa; xx <= xb; ++xx) row[xx] = pixel;
    }
  }
}

// Right-facing profile, pivot at (15,12). Palette indices keep the fine
// antlers, brow, fangs and beard aligned when the head turns.
void Fireworks::dragonHead(float hx, float hy, float tx, float ty, uint16_t fade) {
  static const char face[][34] = {
    "     7      7",
    "  77 76     67",
    "   67776    5677",
    "     56677   4567",
    "  4    456777 4567",
    "   554   4456774561",
    "  345655432145666711",
    "    23456654457776651   1111",
    "  443123455677776555511156651",
    "   455544356611177655556761451",
    "  2345666545177111566666666551",
    "    1234565411611455555444441",
    "  34566543465444554117111711",
    "  432234556666554111 1   1   56",
    "    34565444344111        56777",
    "   4543234565544111111111155",
    "  43  23455445666666666551",
    "     34543 14555544444411",
    "    43   34554321111111",
    "       34543  543",
    "      43     54",
    "            4"
  };
  const uint16_t palette[] = {0, scaleCol(0x2005, fade), scaleCol(0x7807, fade),
    scaleCol(0xD128, fade), scaleCol(0xFB00, fade), scaleCol(0xFDC4, fade),
    scaleCol(0xFF6D, fade), scaleCol(0xFFFF, fade)};
  // Two fine, wind-swept whiskers rooted behind the nostril.
  float side = tx < 0 ? -1.f : 1.f;
  for (int strand = -1; strand <= 1; strand += 2) {
    float x = hx + tx * 11, y = hy + ty * 11;
    float flutter = sinf(_dragon.phase * 1.7f + strand);
    static const int8_t curve[][2] = {{15,4},{16,8},{13,11},{9,12},{5,14},{4,17}};
    for (int i = 0; i < 6; ++i) {
      float a = curve[i][0] + flutter * i * 0.6f;
      float b = curve[i][1] * strand * side * (strand < 0 ? 1.f : 0.76f);
      float ex = hx + tx * a + ty * b, ey = hy + ty * a - tx * b;
      dragonStroke(x, y, 0.35f, ex, ey, 0.08f, i < 3 ? 0xFFB1 : 0xFE45);
      x = ex; y = ey;
    }
  }
  // Inverse sample in Q10. Mirror the profile for leftward travel.
  int ax = (int)roundf(tx * 1024 / _scale), ay = (int)roundf(ty * 1024 / _scale);
  int bx = tx < 0 ? ay : -ay, by = abs(ax);
  int x0 = (int)roundf(hx * _scale), y0 = (int)roundf(hy * _scale);
  int radius = (int)ceilf(18 * _scale);
  // Limit the scan to the projected height of the profile on straight runs.
  int top = ay == 0 ? -(int)(12.5f * _scale) : -radius;
  int bottom = ay == 0 ? (int)(9.5f * _scale) : radius;
  for (int y = top; y <= bottom; ++y) {
    if (y0 + y < 0 || y0 + y >= _h) continue;
    uint16_t *row = scanline((y0 + y));
    int u = (15 << 10) + 512 + y * ay - radius * ax;
    int v = (12 << 10) + 512 + y * by - radius * bx;
    for (int x = -radius; x <= radius; ++x, u += ax, v += bx) {
      if ((unsigned)v >= sizeof(face) / sizeof(face[0]) * 1024 ||
          (unsigned)u >= 33 * 1024) continue;
      char index = face[v >> 10][u >> 10];
      if (index >= '1' && x0 + x >= 0 && x0 + x < _w)
        row[x0 + x] = swap16(palette[index - '0']);
    }
  }
}

void Fireworks::renderDragon() {
  Dragon &d = _dragon;
  if (!d.used) return;

  uint16_t fade = (uint16_t)(255.0f * d.fade);
  float charge = dragonProgress(d.coilTime, COIL_END, SHED_START);
  float pearl = dragonProgress(d.coilTime, PEARL_START, GOLD_BURST);
  float release = dragonProgress(d.coilTime, GOLD_BURST, COLOR_BURST);
  if (d.coilTime >= GOLD_BURST) {
    dragonBlob(d.x, d.y, 8.0f - 5.0f * release, 0xFE80);
    dragonBlob(d.x, d.y, 6.0f - 4.0f * release, 0xFFFF);
    return;
  }

  // --- the body, sampled back from the path the head travelled ------------
  const int N = d.segments();
  float cx[FW_DRAGON_PATH], cy[FW_DRAGON_PATH], cr[FW_DRAGON_PATH];
  int n = 0;
  const int visible = visibleSegments(d.coilTime, N);
  for (int k = 1; k < visible; k++) {
    if (k > d.pathCount) break;
    uint8_t i0 = (uint8_t)((d.pathHead + FW_DRAGON_PATH - k) % FW_DRAGON_PATH);
    uint8_t i1 = (uint8_t)((d.pathHead + FW_DRAGON_PATH - (k + 1)) % FW_DRAGON_PATH);

    float sx = d.px[i0], sy = d.py[i0];
    float tx = sx - d.px[i1], ty = sy - d.py[i1];
    float len = sqrtf(tx * tx + ty * ty);
    if (len < 0.001f) { tx = 1.0f; ty = 0.0f; } else { tx /= len; ty /= len; }
    float nx = -ty, ny = tx;                       // sideways

    float f = 1.0f - (float)k / N;                 // 1 at the head
    float wob = sinf(d.phase * 3.0f + k * 0.42f) * 1.45f * f;
    wob *= 1.0f - 0.75f * fminf(d.coilTime, 1.0f);
    cx[n] = sx + nx * wob;
    cy[n] = sy + ny * wob;
    // Full chest, long waist and a late taper into the tail plume.
    float u = 1.f - f;
    cr[n] = u < 0.2f ? 4.f + 2.f * u : u < 0.65f ? 4.4f - 2.2f * (u - 0.2f)
                                                : fmaxf(1.f, 3.41f - 13.f * (u - 0.65f));
    n++;
  }

  // Anchor the fan to the original tail, so shedding consumes it tip first.
  // Each rib follows the local path normal, even when the dragon turns back.
  const int root = N - 8;
  const float spread = 1.0f - 0.56f * dragonProgress(d.coilTime, 0, COIL_END);
  float normalX[7], normalY[7];
  for (int i = root; i < n; ++i) {
    int j = i - root;
    float dx = cx[i] - cx[i - 1], dy = cy[i] - cy[i - 1];
    float inv = 1.f / fmaxf(0.1f, sqrtf(dx * dx + dy * dy));
    normalX[j] = -dy * inv;
    normalY[j] = dx * inv;
  }
  for (int i = root; i < n; ++i) {
    int j = i - root;
    float t = j / 6.f;
    float wave = spread * t * 3.2f * sinf(d.phase * 2.1f - j * 0.85f);
    cx[i] += normalX[j] * wave;
    cy[i] += normalY[j] * wave;
    cr[i] = 0.18f + (1.f - t) * (0.75f + 5.f * t);
  }

  // Two swept pairs of flame barbs behind the longer central pennant.
  // Offsets stay inside the existing 12-pixel dirty margin.
  static const float fan[2][6] = {
    {0, 1.9f, 3.2f, 3.8f, 3.2f, 4.4f},
    {0, 1.4f, 4.1f, 6.2f, 6.9f, 0}
  };
  for (int rib = 1; rib >= 0; --rib) {
    for (int side = -1; side <= 1; side += 2) {
      int start = root + rib;
      int end = 5 - rib - (side < 0 ? 1 : 0);
      if (start + 1 >= n) continue;
      float x = cx[start], y = cy[start], w = 0.65f;
      for (int j = 1; j <= end && start + j < n; ++j) {
        int i = start + j;
        float t = float(j) / end;
        float offset = side * spread * fan[rib][j];
        float ex = cx[i] + normalX[i - root] * offset;
        float ey = cy[i] + normalY[i - root] * offset;
        float ew = (1.f - t) * (0.75f + 2.6f * t);
        uint16_t rim = lerpCol(0xD180, 0xFE00, 256 * charge);
        uint16_t gold = lerpCol(lerpCol(0xFFAC, 0xFB60, 256 * t), 0xFFFF, 256 * charge);
        dragonStroke(x, y, w + 0.45f, ex, ey, ew + 0.25f, scaleCol(rim, fade));
        dragonStroke(x, y, w * 0.5f, ex, ey, ew * 0.5f, scaleCol(gold, fade));
        x = ex; y = ey; w = ew;
      }
    }
  }

  // Layer the scales from the tail towards the head, so the neck crosses
  // in front of the older path when the dragon curls into a spiral.
  uint16_t rim = lerpCol(0xD263, 0xFF08, 256 * charge);
  uint16_t gold = lerpCol(0xFF68, 0xFFFF, 256 * charge);
  uint16_t fire = lerpCol(0xEAE1, 0xFF80, 256 * charge);
  for (int i = n - 2; i >= 0; --i) {
    float x = cx[i], y = cy[i], r = cr[i];
    float ex = cx[i + 1], ey = cy[i + 1], er = cr[i + 1];
    if (i >= root) {
      dragonStroke(x, y, r, ex, ey, er, fire);
      dragonStroke(x, y, r * 0.45f, ex, ey, er * 0.45f, gold);
      continue;
    }
    float dx = x - ex, dy = y - ey;
    float inv = 1.f / fmaxf(0.1f, sqrtf(dx * dx + dy * dy));
    dx *= inv; dy *= inv;
    float side = dx < 0 ? -1.f : 1.f;
    float nx = -dy * side, ny = dx * side;
    if (!(i & 1) && i > 1) {
      float h = 1.65f * r + 1.6f;
      float fx = x - nx * h - dx * 4, fy = y - ny * h - dy * 4;
      dragonStroke(x - nx * r, y - ny * r, r * 0.53f, fx, fy, 0.f, fire);
      dragonStroke(x - nx * r, y - ny * r, 0.8f, fx + dx, fy + dy, 0.f, gold);
    }
    dragonStroke(x, y, r + 0.9f, ex, ey, er + 0.9f, rim);
    dragonStroke(x, y, r, ex, ey, er, fire);
    // Bright belly plates and two scalloped edges per scale.
    dragonStroke(x + nx * r * 0.72f, y + ny * r * 0.72f, 0.6f,
                 ex + nx * er * 0.72f, ey + ny * er * 0.72f, 0.6f, gold);
    float mx = x - dx * 2.3f, my = y - dy * 2.3f;
    dragonStroke(x - nx * r * 0.85f, y - ny * r * 0.85f, 0.2f,
                 mx - nx * r * 0.45f, my - ny * r * 0.45f, 0.33f, gold);
    dragonStroke(mx - nx * r * 0.45f, my - ny * r * 0.45f, 0.33f,
                 mx, my, 0.33f, gold);
    dragonStroke(mx, my, 0.33f, x + nx * r * 0.45f, y + ny * r * 0.45f, 0.2f, gold);
  }

  // --- the head ------------------------------------------------------------
  if (pearl > 0.0f) {
    // Contract the head into the pearl without dimming the background.
    dragonBlob(d.x, d.y, 12.0f - 4.0f * pearl, 0xFC60);
    dragonBlob(d.x, d.y, 8.0f - pearl, 0xFFE0);
    dragonBlob(d.x, d.y, 3.0f + 3.0f * pearl, 0xFFFF);
    return;
  }
  float hx = d.x, hy = d.y;
  float tx = cosf(d.heading), ty = sinf(d.heading);
  if (d.state != 3) {
    // Ease out the pitch near a vertical turn. The spiral already uses
    // its own path tangent. Keep a unit basis for the face and whiskers.
    ty += d.swimSlope * tx * tx;
    float inv = 1.f / sqrtf(tx * tx + ty * ty);
    tx *= inv;
    ty *= inv;
  }
  dragonHead(hx, hy, tx, ty, fade);
  float seed = dragonProgress(d.coilTime, SHED_START, PEARL_START);
  if (seed > 0.0f) {
    if (seed > 0.7f) dragonBlob(hx, hy, 12.0f * seed, 0xFC60);
    dragonBlob(hx, hy, 8.0f * seed, 0xFFE0);
    dragonBlob(hx, hy, 3.0f * seed, 0xFFFF);
  }

}

// ---------------------------------------------------------------------------
//  main tick
// ---------------------------------------------------------------------------
void Fireworks::update() {
  if (!_fb) return;
  uint32_t now = millis();
  float dt = (now - _lastUpdate) / 1000.0f;
  _lastUpdate = now;
  if (dt < 0.0f) dt = 0.0f;
  if (dt > 0.05f) dt = 0.05f;      // never simulate more than 50 ms at once
  if (dt <= 0.0f) dt = 0.001f;

  _phase += dt * 1.7f;

  // --- queued salvo -------------------------------------------------------
  if (_queueCount > 0 && (int32_t)(now - _nextQueueAt) >= 0) {
    launch(_queue[0]);
    for (uint8_t i = 0; i + 1 < _queueCount; i++) _queue[i] = _queue[i + 1];
    _queueCount--;
    _nextQueueAt = now + (uint32_t)random(90, 230);
  }

  // --- automatic show -----------------------------------------------------
  if (_dragonInterval && !_dragon.used && (int32_t)(now - _nextDragonAt) >= 0)
    launchDragon();
  if (_shellInterval && !(_dragon.used && _dragon.state == 3) &&
      (int32_t)(now - _nextAutoAt) >= 0) {
    launch((uint8_t)random(0, FW_STYLE_COUNT));
    _nextAutoAt = now + (_shellInterval == RandomInterval
                         ? (uint32_t)random(900, 2600) : _shellInterval);
  }

  // --- the fire dragon ----------------------------------------------------
  updateDragon(dt);

  // --- shells -------------------------------------------------------------
  for (uint8_t i = 0; i < FW_MAX_SHELLS; i++) {
    Shell &s = _shells[i];
    if (!s.used) continue;
    s.vy += SHELL_GRAVITY * _riseScale * dt;
    s.x += s.vx * dt;
    s.y += s.vy * dt;
    s.tx[s.trailHead] = (int16_t)s.x;
    s.ty[s.trailHead] = (int16_t)s.y;
    s.trailHead = (uint8_t)((s.trailHead + 1) % FW_TRAIL);
    if (s.trailLen < FW_TRAIL) s.trailLen++;
    if ((int32_t)(now - s.fuseAt) >= 0) {
      s.used = false;
      explode(s.x, s.y, s.color, s.style);
    }
  }

  // --- particles ----------------------------------------------------------
  float drag = 1.0f - AIR_DRAG * dt;
  const float vortexR = VORTEX_RADIUS * _scale;
  const float vortexR2 = vortexR * vortexR;
  const float vortexCore = VORTEX_CORE * _scale;
  for (uint16_t i = 0; i < _particleCount;) {
    Particle &p = _particles[i];
    p.life -= dt;
    if (p.life <= 0.0f) {
      _particles[i] = _particles[--_particleCount];
      continue;
    }
    p.vy += p.grav * dt;
    if (_vortexActive) {
      float dx = _vortexX - p.x;
      float dy = _vortexY - p.y;
      float d2 = dx * dx + dy * dy;
      if (d2 < vortexR2 && d2 > 1e-4f) {
        float d = sqrtf(d2);
        float falloff = 1.0f - d / vortexR;
        float invD = 1.0f / d;
        float rx = dx * invD;
        float ry = dy * invD;
        float radial = (d < vortexCore ? d / vortexCore : 1.0f) * VORTEX_PULL;
        float accelR = radial * falloff * _scale;
        float accelT = VORTEX_SWIRL * falloff * _scale;
        // (ry, -rx) gives clockwise swirl on screen (+y down).
        p.vx += (rx * accelR + ry * accelT) * dt;
        p.vy += (ry * accelR - rx * accelT) * dt;
      }
    }
    p.vx *= drag;
    p.vy *= drag;
    p.x += p.vx * dt;
    p.y += p.vy * dt;
    p.tx[p.trailHead] = (int16_t)p.x;
    p.ty[p.trailHead] = (int16_t)p.y;
    p.trailHead = (uint8_t)((p.trailHead + 1) % FW_TRAIL);
    if (p.trailLen < FW_TRAIL) p.trailLen++;
    i++;
  }
  if (_vortexActive) {
    static const uint16_t vortexColors[] = {0xFFFF, 0xFFDA, 0xFEA0, 0xFD20};
    for (int i = 0; i < VORTEX_SPAWN_COUNT; ++i) {
      if (_particleCount >= FW_MAX_PARTICLES) break;
      float a = (float)random(0, 628) * 0.01f;
      float r0 = (VORTEX_SPAWN_RING_MIN +
                  (VORTEX_SPAWN_RING_MAX - VORTEX_SPAWN_RING_MIN) *
                      (float)random(0, 101) * 0.01f) * _scale;
      float ca = cosf(a), sa = sinf(a);
      float outSp = VORTEX_SPAWN_SPEED * (0.6f + 0.8f * random(0, 100) * 0.01f);
      float vx = ca * outSp - sa * VORTEX_SPAWN_SWIRL;
      float vy = sa * outSp + ca * VORTEX_SPAWN_SWIRL;
      uint16_t c = vortexColors[random(0, 4)];
      float life = VORTEX_LIFE_MIN +
                   (VORTEX_LIFE_MAX - VORTEX_LIFE_MIN) * (random(0, 101) * 0.01f);
      addParticle(_vortexX + ca * r0, _vortexY + sa * r0,
                  vx, vy, life, c, FW_SPARK, SPARK_GRAVITY);
    }
  }

  // --- flashes ------------------------------------------------------------
  for (uint8_t i = 0; i < FW_MAX_FLASHES; i++) {
    Flash &f = _flashes[i];
    if (!f.used) continue;
    f.life -= dt;
    if (f.life <= 0.0f) f.used = false;
  }

  // --- stars --------------------------------------------------------------
  updateStars(now);

#ifdef FW_AMOLED
  _trackTiles = !_forceFull && _w <= 1024 && _h <= 512;
#endif
  // --- work out which part of the sky changed -----------------------------
  _dx0 = _w; _dy0 = _h; _dx1 = -1; _dy1 = -1;
  updateMeteors(now);
  for (uint16_t i = 0; i < _particleCount; i++) {
    Particle &p = _particles[i];
    expandDirty((int16_t)p.x, (int16_t)p.y);
    uint8_t n = p.trailLen;
    for (uint8_t k = 0; k < n; k++) {
      expandDirty(p.tx[(p.trailHead + FW_TRAIL - n + k) % FW_TRAIL],
                  p.ty[(p.trailHead + FW_TRAIL - n + k) % FW_TRAIL]);
    }
  }
  for (uint8_t i = 0; i < FW_MAX_SHELLS; i++) {
    Shell &s = _shells[i];
    if (!s.used) continue;
    expandDirty((int16_t)s.x, (int16_t)s.y);
    uint8_t n = s.trailLen;
    for (uint8_t k = 0; k < n; k++) {
      expandDirty(s.tx[(s.trailHead + FW_TRAIL - n + k) % FW_TRAIL],
                  s.ty[(s.trailHead + FW_TRAIL - n + k) % FW_TRAIL]);
    }
  }
  for (uint8_t i = 0; i < FW_MAX_FLASHES; i++) {
    Flash &f = _flashes[i];
    if (!f.used) continue;
    float t = 1.0f - f.life / f.maxLife;
    float r = f.maxR * (0.25f + 0.75f * t) + 1.0f;
    expandDirty((int16_t)(f.x - r), (int16_t)(f.y - r));
    expandDirty((int16_t)(f.x + r), (int16_t)(f.y + r));
  }
  if (_hint[0] || _hintErase) {
    int16_t hw = (int16_t)(strlen(_hint) * 6 + 8);
    expandDirty(overlayInsetX, overlayInsetY);
    expandDirty(overlayInsetX + hw, overlayInsetY + 12);
#ifdef FW_AMOLED
    markTiles(overlayInsetX, overlayInsetY, overlayInsetX + hw, overlayInsetY + 12);
#endif
  }
  // Include the whole dragon. The previous frame's box clears its trail.
  if (_dragon.used) {
    const Dragon &d = _dragon;
    int head = (int)ceilf(21 * _scale);
    int side = (int)ceilf(12 * _scale);
    int top = (int)ceilf(18 * _scale);
    int x = (int)(d.x * _scale), y = (int)(d.y * _scale);
    expandDirty(x - head, y - head);
    expandDirty(x + head, y + head);
#ifdef FW_AMOLED
    markTiles(x - head, y - head, x + head, y + head);
#endif
    int count = visibleSegments(d.coilTime, d.segments());
    for (int k = 1; k < count && k <= d.pathCount; ++k) {
      int i = (d.pathHead + FW_DRAGON_PATH - k) % FW_DRAGON_PATH;
      x = (int)(d.px[i] * _scale);
      y = (int)(d.py[i] * _scale);
      expandDirty(x - side, y - top);
      expandDirty(x + side, y + side);
#ifdef FW_AMOLED
      markTiles(x - side, y - top, x + side, y + side);
#endif
    }
  }

  // the area that has to be repainted: what changed now plus what changed
  // last frame (the old sparks have to be wiped out)
  int16_t rx0 = _dx0 < _pdx0 ? _dx0 : _pdx0;
  int16_t ry0 = _dy0 < _pdy0 ? _dy0 : _pdy0;
  int16_t rx1 = _dx1 > _pdx1 ? _dx1 : _pdx1;
  int16_t ry1 = _dy1 > _pdy1 ? _dy1 : _pdy1;
  if (_forceFull) {
    rx0 = 0; ry0 = 0; rx1 = (int16_t)(_w - 1); ry1 = (int16_t)(_horizon - 1);
    _forceFull = false;
  }
  if (rx0 < 0) rx0 = 0;
  if (ry0 < 0) ry0 = 0;
  if (rx1 > _w - 1) rx1 = (int16_t)(_w - 1);
  if (ry1 > _horizon - 1) ry1 = (int16_t)(_horizon - 1);
#ifdef FW_WAVESHARE_216
  if (_trackTiles && rx0 <= rx1 && ry0 <= ry1) {
    rx0 &= ~31;
    ry0 &= ~15;
    rx1 = min(int(_w)-1, rx1 | 31);
    ry1 = min(int(_horizon)-1, ry1 | 15);
  }
#endif

  // --- draw ---------------------------------------------------------------
  uint32_t t0 = micros();

  if (rx1 >= rx0) {
    drawSkyRegion(rx0, ry0, rx1, ry1);
  }
  drawTwinklingStars();
  for (const Meteor &m : _meteors) renderMeteor(m, now);
  renderShells();
  renderParticles();
  renderFlashes();
  renderDragon();
#if !defined(FW_AMOLED) || defined(FW_WAVESHARE_216)
  // plot() and direct strokes can extend beyond the predicted box.
  // Include them before compositing buildings and transferring the frame.
  rx0 = max(0, min(int(rx0), int(_dx0)));
  ry0 = max(0, min(int(ry0), int(_dy0)));
  rx1 = min(int(_w)-1, max(int(rx1), int(_dx1)));
  ry1 = min(int(_horizon)-1, max(int(ry1), int(_dy1)));
#endif
  if (rx1 >= rx0) {
    // the skyline stands in front of the fireworks
    drawSkyline(rx0, ry0, rx1, ry1);
  }
  updateLights(now);
  if (_changedWindow >= 0) {
    const Window &wd = _windows[_changedWindow];
    drawWindow(wd);
#ifdef FW_AMOLED
    markTiles(wd.x, wd.y, wd.x, wd.y);
#endif
  }
  drawHint(now);
  uint32_t t1 = micros();

#ifdef FW_PARALLEL_WATER
  _waterPending = _waterTask != nullptr;
  if (_waterPending) xTaskNotifyGive(_waterTask);
  else
#endif
    drawWater();
  uint32_t t2 = micros();

  pushFrame(rx0, ry0, rx1, ry1);
  uint32_t t3 = micros();

  _tBg = t1 - t0;
  _tDraw = t2 - t1;
#ifdef FW_PARALLEL_WATER
  // This time overlaps push, which includes any wait for the reflection.
  if (_waterTask) _tDraw = _waterUs;
#endif
  _tPush = t3 - t2;
  _hintErase = false;

  // remember what was drawn so it can be wiped out next frame
  _pdx0 = _dx0; _pdy0 = _dy0; _pdx1 = _dx1; _pdy1 = _dy1;
}

#ifdef FW_AMOLED
void Fireworks::pushSky(int x, int y, int w, int h) {
#ifdef FW_WAVESHARE_216
  while (h > 0) {
    int rows = min(h, 16 - (y & 15));
    _tft->pushRegion(x, y, w, rows, scanline(y) + x, _w);
    y += rows;
    h -= rows;
  }
#else
  _tft->pushRegion(x, y, w, h, scanline(y) + x, _w);
#endif
}

// Dragon strokes write spans directly, bypassing plot().
void Fireworks::markTiles(int x0, int y0, int x1, int y1) {
  if (!_trackTiles || x1 < 0 || y1 < 0 || x0 >= _w || y0 >= _horizon) return;
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x1 >= _w) x1 = _w - 1;
  if (y1 >= _horizon) y1 = _horizon - 1;
  uint32_t mask = (~0u << (x0 >> 5)) & (~0u >> (31 - (x1 >> 5)));
  for (int i = y0 >> 4; i <= (y1 >> 4); ++i) _tiles[i] |= mask;
}

// Join adjacent tiles horizontally. Include last frame to erase old sparks.
void Fireworks::pushTiles(int x0, int y0, int x1, int y1) {
  for (int i = y0 >> 4; i <= (y1 >> 4); ++i) {
    uint32_t bits = _tiles[i] | _previousTiles[i];
    int top = i * 16, bottom = top + 15;
    if (top < y0) top = y0;
    if (bottom > y1) bottom = y1;
    for (int j = x0 >> 5; j <= (x1 >> 5); ++j) {
      if (!(bits & (1u << j))) continue;
      int left = j * 32;
      while (j < (x1 >> 5) && (bits & (1u << (j + 1)))) ++j;
      int right = j * 32 + 31;
      if (left < x0) left = x0;
      if (right > x1) right = x1;
      pushSky(left, top, right - left + 1, bottom - top + 1);
    }
  }
}
#endif

#ifdef FW_T_EMBED_CC1101
void Fireworks::pushOutsideBadge(int x, int y, int w, int h) {
  const int right = x + w, bottom = y + h;
  auto rows = [&](int left, int top, int end, int stop) {
    if (left >= end || top >= stop) return;
    if (left == 0 && end == _w) {
      _tft->pushImage(0, top, _w, stop - top, scanline(top));
      return;
    }
    for (int row = top; row < stop; ++row)
      _tft->pushImage(left, row, end - left, 1, scanline(row) + left);
  };
  const int left = max(x, _badge.left), end = min(right, _badge.right);
  const int top = max(y, _badge.top), stop = min(bottom, _badge.bottom);
  if (left >= end || top >= stop) {
    rows(x, y, right, bottom);
    return;
  }
  // Leave the badge in panel RAM, including during full repaints.
  rows(x, y, right, top);
  rows(x, top, left, stop);
  rows(end, top, right, stop);
  rows(x, stop, right, bottom);
}
#endif

void Fireworks::pushFrame(int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
  bool oldSwap = _tft->getSwapBytes();
  _tft->setSwapBytes(false);   // the buffer holds byte swapped colours

  // sky: only the rectangle that changed
  if (x1 >= x0 && y1 >= y0) {
    int32_t w = (int32_t)(x1 - x0 + 1);
    int32_t h = (int32_t)(y1 - y0 + 1);
#ifdef FW_AMOLED
    if (_trackTiles && w * h > 20000) pushTiles(x0, y0, x1, y1);
    else pushSky(x0, y0, w, h);
#elif defined(FW_T_EMBED_CC1101)
    pushOutsideBadge(x0, y0, w, h);
#else
    if (x0 == 0 && w == _w) {
      // full width: a single block copy is enough
      _tft->pushImage(x0, y0, w, h, _fb + (int32_t)y0 * _w + x0);
    } else {
      // narrow region: copy row by row, the same way the library pushes a
      // cropped sprite
      for (int16_t y = y0; y <= y1; y++) {
        _tft->pushImage(x0, y, w, 1, _fb + (int32_t)y * _w + x0);
      }
    }
#endif
    _lastW = (int16_t)w;
    _lastH = (int16_t)h;
  } else {
    _lastW = 0;
    _lastH = 0;
  }

#ifdef FW_AMOLED
  if (_trackTiles) memcpy(_previousTiles, _tiles, sizeof(_tiles));
  else memset(_previousTiles, 0xFF, sizeof(_previousTiles));
  memset(_tiles, 0, sizeof(_tiles));
#endif

  // the stars that flared up are pushed on their own, a few pixels each, so
  // that they do not widen the rectangle of the whole frame
  for (uint8_t i = 0; i < _starCount; i++) {
    Star &s = _stars[i];
    if (!s.touched) continue;
    s.touched = false;
    int16_t sx0 = s.x - 1, sx1 = s.x + 1;
    int16_t sy0 = s.y - 1, sy1 = s.y + 1;
    if (sx0 < 0) sx0 = 0;
    if (sy0 < 0) sy0 = 0;
    if (sx1 > _w - 1) sx1 = (int16_t)(_w - 1);
    if (sy1 > _horizon - 1) sy1 = (int16_t)(_horizon - 1);
    if (sx1 < sx0 || sy1 < sy0) continue;
#ifdef FW_AMOLED
    pushSky(sx0, sy0, sx1 - sx0 + 1, sy1 - sy0 + 1);
#elif defined(FW_T_EMBED_CC1101)
    pushOutsideBadge(sx0, sy0, sx1 - sx0 + 1, sy1 - sy0 + 1);
#else
    // The source stride is the display width, not the width of the star.
    for (int16_t y = sy0; y <= sy1; ++y)
      _tft->pushImage(sx0, y, (int16_t)(sx1 - sx0 + 1), 1, scanline(y) + sx0);
#endif
  }

  // A single changed room must not widen the sky rectangle.
  if (_changedWindow >= 0) {
    const Window &wd = _windows[_changedWindow];
    if (wd.x < x0 || wd.x > x1 || wd.y < y0 || wd.y > y1) {
      uint16_t *pixel = scanline(wd.y) + wd.x;
#ifdef FW_AMOLED
      _tft->pushRegion(wd.x, wd.y, 1, 1, pixel, _w);
#else
      _tft->pushImage(wd.x, wd.y, 1, 1, pixel);
#endif
    }
  }

  // water: full width band
#ifdef FW_PARALLEL_WATER
  if (_waterPending) {
    xSemaphoreTake(_waterDone, portMAX_DELAY);
    _waterPending = false;
  }
#endif
  if (_h > _horizon) {
#ifdef FW_AMOLED
    _tft->pushRegion(0, _horizon, _w, _h - _horizon, _fb + _horizon * _w, _w);
#else
    _tft->pushImage(0, _horizon, _w, _h - _horizon, _fb + (int32_t)_horizon * _w);
#endif
  }

  _tft->setSwapBytes(oldSwap);
}
