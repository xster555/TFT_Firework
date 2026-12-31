#ifndef FIREWORKS_H
#define FIREWORKS_H

#include <Arduino.h>
#include <TFT_eSPI.h>

#ifdef FW_AMOLED
// TFT_eSPI supplies only the sprite and font. The panel uses a separate bus.
class FireworksDisplay : public TFT_eSPI {
public:
  bool beginPanel(uint8_t initialRotation = 3);
  void setRotation(uint8_t r);
  void setBrightness(uint8_t value);
  void pushRegion(int x, int y, int w, int h, uint16_t *pixels, int stride);
#ifdef FW_WAVESHARE_216
  // Borrowed sprite pixels, valid until the menu opens.
  struct Overlay {
    int x, y, w, h;
    const uint16_t *pixels;
  } fpsOverlay{}, batteryOverlay{};
#endif
};
#else
using FireworksDisplay = TFT_eSPI;
#endif

// ---------------------------------------------------------------------------
//  Fireworks engine for TFT_eSPI (320x170 reference layout).
//
//  The scene is rendered into an off-screen frame buffer (a TFT_eSprite) and
//  pushed to the panel once per frame.  Only the rectangle that actually
//  changed is pushed, so the ESP32-S3 (8 bit parallel ST7789) stays responsive.
//
//  Scene layout
//    rows 0 .. horizon-1   night sky (gradient + stars + city skyline)
//    rows horizon .. H-1   water, showing a rippling reflection of the sky
// ---------------------------------------------------------------------------

#define FW_MAX_PARTICLES 640
#define FW_MAX_SHELLS    16
#define FW_MAX_FLASHES   16
#define FW_TRAIL         7
#define FW_MAX_HINT      48

// The fire dragon
#define FW_DRAGON_SEGS   46      // body segments in flight
#define FW_EMBER_SEGS    30      // stable ember distribution and RNG sequence
#define FW_DRAGON_PATH   64      // head path history
#define FW_DRAGON_STEP   4.0f    // reference pixels between recorded path points

// Burst styles
enum FwStyle : uint8_t {
  FW_SPHERE = 0,      // classic round burst
  FW_RING,            // flat ring
  FW_WILLOW,          // slow, heavy gravity, drooping strands
  FW_CHRYSANTHEMUM,   // dense sphere with long sparkling trails
  FW_PALM,            // few thick streaks shooting upwards
  FW_DOUBLE,          // two rings at right angles
  FW_HEART,           // heart shaped burst
  FW_STAR,            // five pointed star
  FW_FLOWER,          // five petal flower
  FW_SPIRAL,          // two twisting arms
  FW_CASCADE,         // curtain of sparks falling down
  FW_CRACKLE_BALL,    // dense ball of flickering white glitter
  FW_COMET,           // fast meteor streaks in one direction
  FW_STYLE_COUNT
};

// How a single spark behaves
enum FwSparkKind : uint8_t {
  FW_SPARK = 0,       // normal, smooth fade
  FW_CRACKLE,         // flickering white glitter
  FW_WILLOWSPARK,     // long lived, droops
  FW_STREAK           // thick bright streak (palm)
};

class Fireworks {
public:
  Fireworks() = default;
  ~Fireworks() { end(); }
  Fireworks(const Fireworks &) = delete;
  Fireworks &operator=(const Fireworks &) = delete;

  // Initialise the display and select its rotation before calling begin.
  bool begin(FireworksDisplay &tft) { return begin(&tft, tft.width(), tft.height()); }
  bool begin(FireworksDisplay *tft, int16_t w, int16_t h);
  void end();

  // Advance the simulation and render one frame.  Call as often as possible.
  void update();

  // Launch a single shell.  style >= FW_STYLE_COUNT picks a random style.
  void launch(uint8_t style = 0xFF);

  // Launch a salvo of shells spread over the next second.
  void finale(uint8_t count = 8);

  // Launch seven shells together, bursting from the edges inward.
  bool launchRainbowFan();

  // Send the fire dragon across the sky.
  void launchDragon();

  // Milliseconds between launches. Zero disables each automatic effect.
  static constexpr uint32_t RandomInterval = UINT32_MAX;
  void setAutoIntervals(uint32_t shellMs, uint32_t dragonMs);
  void setMeteorInterval(uint32_t ms);  // 0 disables shooting stars
  void resumeAfterMenu();

  // Remove every particle / shell / flash.
  void clearSky();

  // Interactive fingertip vortex in native screen pixels.
  void setVortex(bool active, float x = 0.0f, float y = 0.0f);

#ifdef FW_T_EMBED_CC1101
  // Reserve a panel rectangle for an independently drawn badge.
  void reserveBadge(int x, int y, int w, int h) {
    _badge = {x, y, x + w, y + h};
  }
#endif

  // Extra clearance for both top overlays on the rounded 480x480 panel.
#ifdef FW_WAVESHARE_216
  static constexpr int overlayInsetX = 48, overlayInsetY = 24;
#else
  static constexpr int overlayInsetX = 0, overlayInsetY = 0;
#endif

  // On screen hint, drawn top left, fades away when dismissed.
  void setHint(const char *text);
  void dismissHint();

  // Change the screen orientation at runtime (repaints everything).
  bool setRotation(uint8_t rotation);
  uint8_t rotation() const { return _rotation; }

  // True while something is still on screen.
  bool busy() const;

  // Native RGB565 of the strongest active explosion, fading to black.
  uint16_t flashColor() const;

  // Number of live sparks (diagnostics).
  uint16_t particleCount() const { return _particleCount; }

  // Number of stars that are twinkling right now (diagnostics).
  uint8_t twinklingCount() const { return _twinkling; }

  // Animation cues for external effects, driven by simulation time.
  struct DragonCue {
    float phase, coil, finale;
    bool active, gold;
  };
  DragonCue dragonCue() const;

  // True while the fire dragon is on screen (diagnostics).
  bool dragonActive() const { return _dragon.used; }

  // Last frame timing in microseconds (diagnostics)
  uint32_t lastBackgroundUs() const { return _tBg; }
  uint32_t lastDrawUs() const { return _tDraw; }
  uint32_t lastPushUs() const { return _tPush; }
  int16_t lastSkyW() const { return _lastW; }
  int16_t lastSkyH() const { return _lastH; }

private:
  struct Particle {
    float x, y;
    float vx, vy;
    float life, maxLife;
    float grav;
    uint16_t color;
    uint8_t kind;
    uint8_t trailLen;
    uint8_t trailHead;
    int16_t tx[FW_TRAIL];
    int16_t ty[FW_TRAIL];
  };

  struct Shell {
    bool used;
    float x, y, vx, vy;
    uint16_t color;
    uint8_t style;
    uint32_t fuseAt;      // millis() when the shell bursts
    uint8_t trailLen;
    uint8_t trailHead;
    int16_t tx[FW_TRAIL];
    int16_t ty[FW_TRAIL];
  };

  struct Flash {
    bool used;
    float x, y;
    float r, maxR;
    float life, maxLife;
    uint16_t color;
  };

  // The fire dragon: a head that sweeps across the sky, dragging a body
  // behind it.  The body is not simulated, it is sampled from the path the
  // head has travelled.  It crosses the screen, turns around, swims back to
  // the middle and bursts into a big firework there.
  struct Dragon {
    bool used;
    float x, y;            // head position
    float heading;         // steering angle, independent of the vertical swim
    float swimSlope;       // filtered vertical motion in units of flight speed
    float turnTarget;      // heading after the turn
    float turnDir;         // +1 or -1, which way it turns
    float speed;
    float baseY;           // height of the serpentine
    float amp;             // how much it wriggles
    float drift;           // slow climb or dive over the flight
    float arcY;            // vertical offset left over from the turn
    float phase;
    float fade;            // 1 = fully visible
    float sparkAt;         // timer for the next shed spark
    uint8_t state;         // 0 = crossing, 1 = turning, 2 = swimming back, 3 = coiling
    float coilTime;
    float finaleLeft;
    int segments() const {
      return FW_DRAGON_SEGS + (int)(2 * fminf(coilTime, 1.0f));
    }
    float px[FW_DRAGON_PATH];
    float py[FW_DRAGON_PATH];
    uint8_t pathHead;      // newest point in the path history
    uint8_t pathCount;
    float lastX, lastY;    // last recorded point of the path
  };

  void explode(float x, float y, uint16_t color, uint8_t style);
  void explodeDragon(float x, float y);
  void addParticle(float x, float y, float vx, float vy, float life,
                   uint16_t color, uint8_t kind, float grav);
  void addFlash(float x, float y, float maxR, float life, uint16_t color);

  void drawSkyRegion(int16_t x0, int16_t y0, int16_t x1, int16_t y1);
  void drawSkyline(int16_t x0, int16_t y0, int16_t x1, int16_t y1);
  void drawWater();
#if defined(FW_WAVESHARE_216) && defined(ARDUINO_ARCH_ESP32)
  TaskHandle_t _waterTask = nullptr;
  SemaphoreHandle_t _waterDone = nullptr;
  bool _waterPending = false;
  uint32_t _waterUs = 0;
#endif
  void drawHint(uint32_t now);
  void renderShells();
  void renderParticles();
  void renderFlashes();
  void renderDragon();
  void updateDragon(float dt);
  void dragonBlob(float cx, float cy, float r, uint16_t c);
  void dragonStroke(float x0, float y0, float w0, float x1, float y1,
                    float w1, uint16_t c);
  void dragonHead(float hx, float hy, float tx, float ty, uint16_t fade);
#ifdef FW_T_EMBED_CC1101
  struct { int left, top, right, bottom; } _badge{};
  void pushOutsideBadge(int x, int y, int w, int h);
#endif
  void pushFrame(int16_t x0, int16_t y0, int16_t x1, int16_t y1);

  void buildStars(int count);
  void buildSkyline();
  void updateStars(uint32_t now);

  inline void plot(int16_t x, int16_t y, uint16_t c);
  inline void plotLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t c);
  inline void expandDirty(int16_t x, int16_t y);

  FireworksDisplay *_tft = nullptr;
  TFT_eSprite *_spr = nullptr;
  uint16_t *_fb = nullptr;          // direct access to the sprite pixel buffer
#ifdef FW_WAVESHARE_216
  // One pointer per row lets hot 16-row bands live in internal RAM.
  uint16_t *_rows[480]{};
  uint16_t *_bands[30]{};
#endif
  inline uint16_t *scanline(int y) {
#ifdef FW_WAVESHARE_216
    return _rows[y];
#else
    return _fb + y * _w;
#endif
  }
#ifdef FW_AMOLED
  void pushSky(int x, int y, int w, int h);
#endif
  int16_t _w, _h;
  int16_t _horizon;

  // Native pixels for the scene, uniform design units for the dragon.
  float _scale, _riseScale, _flightWidth;
  uint16_t (*_skyRow)[32] = nullptr;  // repeating sky pixels in sprite byte order
  uint16_t _waterColor;

  // A star rests at its own brightness and every now and then flares up for
  // a moment before it fades back down again.
  struct Star {
    int16_t x, y;
    uint8_t bright;      // resting brightness
    uint8_t cur;         // brightness that is on screen right now
    uint8_t peak;        // brightness at the top of a twinkle
    uint16_t dur;        // length of the twinkle in ms
    bool on;             // a twinkle is running
    bool touched;        // the brightness changed, it has to be repainted
#ifdef FW_AMOLED
    bool restore = false; // a halo or neighbouring star needs repainting
#endif
    uint32_t startAt;    // millis() when the twinkle started
    uint32_t nextAt;     // millis() when the next twinkle starts
  };
  Star *_stars = nullptr;
  uint8_t _starCount;
  uint8_t _twinkling = 0;               // stars that are flaring up right now
  void drawStar(const Star &s, int16_t x0, int16_t y0, int16_t x1, int16_t y1);
  void drawTwinklingStars();

  struct Building { int16_t x, w, top; };
  Building _buildings[16];
  uint8_t _buildingCount;
  struct Window { int16_t x, y; bool warm, lit; };
  Window _windows[192];
  uint8_t _windowCount, _litCount;
  int16_t _changedWindow;
  uint32_t _nextLightAt, _lightSeed;
  void updateLights(uint32_t now);
  void drawWindow(const Window &wd);

  Particle _particles[FW_MAX_PARTICLES];
  uint16_t _particleCount = 0;
  Shell _shells[FW_MAX_SHELLS];
  Flash _flashes[FW_MAX_FLASHES];
  Dragon _dragon{};

  uint8_t _queue[FW_MAX_SHELLS];   // pending shells of a salvo
  uint8_t _queueCount = 0;
  uint32_t _nextQueueAt;

  uint32_t _lastUpdate;
  uint32_t _nextAutoAt = 0, _nextDragonAt = 0;
  uint32_t _shellInterval = RandomInterval, _dragonInterval = 0;
  uint32_t _meteorInterval = 0, _nextMeteorAt = 0, _meteorSeed = 0;
  struct Meteor {
    uint32_t start, duration;
    float x, y, dx, dy;
    float tail, brightness, spread;
    int radius;
    uint16_t tint;
    bool fragments;
  } _meteors[3]{};
  float meteorSample();
  void scheduleMeteor(uint32_t now);
  void updateMeteors(uint32_t now);
  void startMeteor(Meteor &m, uint32_t start);
  void renderMeteor(const Meteor &m, uint32_t now);
  float _phase;            // ripple phase

  int16_t _dx0, _dy0, _dx1, _dy1;   // bbox of the content drawn this frame
  int16_t _pdx0, _pdy0, _pdx1, _pdy1;   // bbox of the content drawn last frame

#ifdef FW_AMOLED
  // Each bit covers 32 x 16 pixels. Fall back to a single rectangle
  // for larger panels, the first frame and rotation changes.
  uint32_t _tiles[32]{}, _previousTiles[32]{};
  bool _trackTiles = false;
  void markTiles(int x0, int y0, int x1, int y1);
  void pushTiles(int x0, int y0, int x1, int y1);
#endif

  char _hint[FW_MAX_HINT]{};
  uint32_t _hintFadeAt = 0;
  bool _hintFading = false;
  bool _hintErase;

  uint32_t _tBg = 0, _tDraw = 0, _tPush = 0;
  int16_t _lastW = 0, _lastH = 0;
  uint8_t _rotation = 0;
  bool _forceFull;

  bool _vortexActive = false;
  float _vortexX = 0.0f, _vortexY = 0.0f;
};

#endif // FIREWORKS_H
