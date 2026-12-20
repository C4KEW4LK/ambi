// fx.h - the shared core of Ambi's effects: colours, parameters, helpers, the Effect base class and
// the registry. Each effect is one file in src/effects/ that includes this header and registers itself
// with FX_REGISTER (see the end of this file and src/effects/README.md). Hardware independent: the same
// files build for the board and for the PC renderer in tools/gallery.
// Each effect renders into a W x H RGB buffer (row-major, y = 0 is the top).
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <new>

namespace fx {
struct RGB { uint8_t r, g, b; };
struct Col { float r, g, b; };

// Optional timing of an effect's phases, for /api/bench: the sketch points fxNowUs at its microsecond
// clock; elsewhere it stays null, reads 0 and costs nothing. fxProf: microseconds per phase, added up until read.
inline uint32_t (*fxNowUs)() = nullptr;
#define FX_NOW_US() (fx::fxNowUs ? fx::fxNowUs() : 0u)
inline uint32_t fxProf[12] = {};
// Memory for an effect's busiest buffers. On the board the sketch points fxFastCallocFn at internal RAM
// while there is room (PSRAM, where large blocks go otherwise, is ~10x slower for scattered reads), else
// PSRAM. Effects ask for their hottest buffers first. Freed with free() like any other.
inline void* (*fxFastCallocFn)(size_t n, size_t size) = nullptr;
#define FX_FAST_CALLOC(n, s) (fx::fxFastCallocFn ? fx::fxFastCallocFn(n, s) : calloc(n, s))
// Run job(ctx, 0..n-1), chunks that don't depend on each other, on both cores: on the board the sketch sets
// fxRunN, where a worker on the other core takes chunks as it is free while this core takes the rest; elsewhere
// (or before it starts) they just run here in order.
using FxJob = void (*)(void* ctx, int chunk);
inline void (*fxRunN)(FxJob job, void* ctx, int n) = nullptr;
inline void fxParallel(FxJob job, void* ctx, int n) { if (fxRunN) fxRunN(job, ctx, n); else for (int i = 0; i < n; i++) job(ctx, i); }
#define FX_PROF(k, stmt) do { const uint32_t t0_ = FX_NOW_US(); stmt; fx::fxProf[k] += FX_NOW_US() - t0_; } while (0)

// What the microphones hear, analysed (filled by audio.h on the board, faked in tests). Levels are
// 0..1 after automatic gain, so quiet and loud rooms both fill the display.
struct AudioFrame {
  static const int NB = 64, NW = 256;
  bool ok = false;          // microphones working
  uint32_t seq = 0;         // counts analyses (about 90 a second)
  float bands[NB] = {0};    // spectrum, log-spaced 40 Hz .. 16 kHz
  float level = 0;          // overall loudness
  float levelL = 0, levelR = 0;  // each microphone (for VU meters)
  float bass = 0, mid = 0, treble = 0;
  float beat = 0;           // 1 on a beat, falling back to 0
  uint32_t beats = 0;       // counts beats
  float wave[NW] = {0};     // the latest samples, -1..1 (gain adjusted), triggered on a rising edge
  float xl[NW] = {0}, xr[NW] = {0};  // the latest samples of each microphone, untriggered (stereo field)
  float pitch = 0;          // the main note's frequency in Hz (0: no clear note)
  float pitchConf = 0;      // 0..1 how clear it is
  uint32_t claps = 0, doubleClaps = 0;  // counts handclaps (in a quiet room) and pairs of them
};

struct Params {
  uint8_t palette = 0;
  float amount = 0.5f;  // 0..1: lava = number of blobs, fire = flame height, wave = tilt angle
  float amount2 = 0.3f; // 0..1: second slider, only used by some effects (pool light = intensity)
  float amount3 = 0.5f; // 0..1: third slider, only a few effects (pendulum tail length)
  float amount4 = 0.5f; // 0..1: fourth slider (blinking lights: spacing)
  // custom colours used as they are (effects that take named colours, e.g. vortex street: top, bottom,
  // smoke 1, smoke 2), 4 x RGB; nullptr: draw the palette as usual
  const uint8_t* direct = nullptr;
  bool flag = false;    // on / off option, only used by some effects (snow / leaves: settled layer)
  bool flag2 = false;   // a second on / off option (Voronoi: borders only)
  bool flag3 = false;   // a third (murmuration: trees)
  // real seconds since the last step, whatever the speed slider says: for settings that are times
  // ("Time per pattern", "Every 2 min"), which the step's dt (scaled by the speed) would shorten
  float realDt = 0.f;
  bool secondary = false;  // an extra drawing of the same frame (palette cross-fade): don't change any state
  // accelerometer "down" in the effect's own (rotated) frame, in g: x right, y down.
  // Only used by the tilt tank; imu = false when there is no (working) IMU.
  bool imu = false;
  float gx = 0.f, gy = 1.f;
  const AudioFrame* audio = nullptr;  // the sound effects' input (nullptr: no microphone)
  // the time, for the clock effects. epoch = 0: not known yet.
  uint32_t epoch = 0;       // UTC seconds
  float secFrac = 0;        // fraction of the current second
  int tzMin = 0;            // local time minus UTC, minutes
  int8_t hour = 0, minute = 0, second = 0;  // local
  uint8_t month = 1, mday = 1, wday = 0;   // 1-12, 1-31, 0 = Sunday
  bool h24 = true;          // the clock's 12 / 24 hour choice
  float lat = NAN, lon = NAN;  // the weather location, if one is set
};

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
// Division and square root are slow on the ESP32-S3 (~60-80 cycles each, against ~1 for a multiply),
// so inner loops use these: 1 / sqrt(x) to ~0.2 % (one Newton step), and 1 / x to ~1e-6 (two steps).
inline float fastRsqrt(float x) {
  union { float f; uint32_t i; } u{x};
  u.i = 0x5f3759df - (u.i >> 1);
  return u.f * (1.5f - 0.5f * x * u.f * u.f);
}
inline float fastRecip(float x) {
  union { float f; uint32_t i; } u{x};
  u.i = 0x7EF311C3 - u.i;  // first guess, then Newton: r = r (2 - x r)
  float r = u.f;
  r = r * (2.f - x * r);
  r = r * (2.f - x * r);
  return r * (2.f - x * r);
}
// slider position -> option index; must match the page's rounding (Math.round(v / 100 * (n - 1)))
inline int optIndex(float v, int n) { return (int)(clampf(v, 0.f, 1.f) * (n - 1) + 0.5f); }
inline float smoothstepf(float e0, float e1, float x) {
  float t = clampf((x - e0) / (e1 - e0), 0.f, 1.f);
  return t * t * (3.f - 2.f * t);
}
inline Col mix(Col a, Col b, float t) { return {lerpf(a.r, b.r, t), lerpf(a.g, b.g, t), lerpf(a.b, b.b, t)}; }
inline Col add(Col a, Col b) { return {a.r + b.r, a.g + b.g, a.b + b.b}; }
inline Col mul(Col a, float s) { return {a.r * s, a.g * s, a.b * s}; }
// Dithering: effects work in float, the panel takes 8 bits per channel. Plain rounding turns slow dark
// gradients (snow sky, lava liquid) into wide horizontal bands. A per-pixel offset in [0,1) before
// truncating mixes the two nearest levels so gradients come out smooth. The sequence restarts every
// frame (ditherReset), so for effects that draw in a fixed order the pattern stays still: no shimmer.
inline uint32_t ditherIdx = 0;
inline void ditherReset() { ditherIdx = 0; }
inline float ditherNext() {
  uint32_t x = (ditherIdx++) * 0x9E3779B9u;
  x ^= x >> 15; x *= 0x2C1B3C6Du; x ^= x >> 12; x *= 0x297A2D39u; x ^= x >> 15;
  return (x >> 8) * (1.f / 16777216.f);
}
inline RGB toRGB(Col c) {
  const float d = ditherNext();  // same offset on all three channels keeps the hue
  return {(uint8_t)clampf(c.r + d, 0.f, 255.f), (uint8_t)clampf(c.g + d, 0.f, 255.f), (uint8_t)clampf(c.b + d, 0.f, 255.f)};
}
inline Col gradient(const Col* stops, int n, float t) {
  t = clampf(t, 0.f, 1.f) * (n - 1);
  int i = (int)t;
  if (i >= n - 1) return stops[n - 1];
  return mix(stops[i], stops[i + 1], t - i);
}

struct Rng {
  uint32_t s = 0x9E3779B9u;
  uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
  float f() { return (next() >> 8) * (1.0f / 16777216.0f); }
};

inline float hash1(int i) {
  uint32_t x = (uint32_t)i * 0x9E3779B1u;
  x ^= x >> 15; x *= 0x85EBCA77u; x ^= x >> 13;
  return (x & 0xFFFF) / 65535.0f;
}
// smooth 1D value noise in [0,1]
inline float noise1(float x) {
  float fl = floorf(x);
  int i = (int)fl;
  float f = x - fl, u = f * f * (3.f - 2.f * f);
  return lerpf(hash1(i), hash1(i + 1), u);
}

inline float hash2(int x, int y) { return hash1((int)((uint32_t)x * 7919u + (uint32_t)y * 104729u)); }
// smooth 2D value noise in [0,1]
inline float noise2(float x, float y) {
  float fx = floorf(x), fy = floorf(y);
  int ix = (int)fx, iy = (int)fy;
  float u = x - fx, v = y - fy;
  u = u * u * (3.f - 2.f * u); v = v * v * (3.f - 2.f * v);
  float a = lerpf(hash2(ix, iy), hash2(ix + 1, iy), u);
  float b = lerpf(hash2(ix, iy + 1), hash2(ix + 1, iy + 1), u);
  return lerpf(a, b, v);
}

// custom colour k as the effect gets it (p.direct, 3 bytes each), and the other way for paletteColours()
inline Col directCol(const Params& p, int k) { const uint8_t* c = p.direct + 3 * k; return {(float)c[0], (float)c[1], (float)c[2]}; }
// what the colours are now, for effects that build things from them: the palette, or a hash of the custom colours
inline uint32_t colourKey(const Params& p) {
  if (!p.direct) return p.palette;
  uint32_t h = 2166136261u;
  for (int i = 0; i < 12; i++) h = (h ^ p.direct[i]) * 16777619u;
  return h | 0x80000000u;
}
inline void putCol(uint8_t* rgb, int k, Col c) {
  rgb[3 * k] = (uint8_t)clampf(c.r + 0.5f, 0.f, 255.f); rgb[3 * k + 1] = (uint8_t)clampf(c.g + 0.5f, 0.f, 255.f); rgb[3 * k + 2] = (uint8_t)clampf(c.b + 0.5f, 0.f, 255.f);
}

class Effect {
 public:
  virtual ~Effect() {}
  virtual void reset(int w, int h) = 0;
  virtual void step(float dt, const Params& p) = 0;  // dt in seconds, already scaled by speed
  virtual void draw(RGB* out, const Params& p) = 0;
  virtual void release() {}  // free buffers while the effect isn't shown; reset() re-allocates
  // For "cycle through these" (the sketch stepping the first setting through its choices): false while
  // switching now would cut something short (a maze half built, dominoes still falling). Effects that run
  // in rounds return true between rounds; the sketch waits for that once the time is up.
  virtual bool atBreak() const { return true; }
  // Custom colours (the "Custom" palette). Most effects are drawn with customBase() - a built-in palette
  // that runs dark to bright - and then recoloured by brightness: dark parts take the first colour, the
  // middle the second, bright parts the third. Effects made of separate things in their own colours
  // (pendulums, firework shells, inks) take the colours as they are instead: customColours() says how
  // many (the page names them), p.direct holds them (see directCol), and paletteColours() gives a built-in
  // palette's equivalents, for "start from".
  virtual int customBase() const { return 0; }
  virtual int customColours() const { return 0; }
  // the sketch seeds each effect from the hardware at boot, so the first showing isn't the same every time
  void seed(uint32_t s) { rng.s = s ? s : 0x9E3779B9u; }
  virtual void paletteColours(int pal, uint8_t* rgb) const { (void)pal; memset(rgb, 0, 12); }
  // React to sound (the effect's "React to sound" switch): the sketch already pushes the speed and the
  // brightness; an effect can also push its own settings here. level, bass: 0..1; beat: 1 on a beat, falling.
  virtual void react(Params& p, float level, float bass, float beat) const { (void)p; (void)level; (void)bass; (void)beat; }
  // The panel was turned upside down while this effect showed (only called for effects registered with
  // .turnsOver(): the hourglass turns its sand over instead of the picture rotating).
  virtual void turnOver() {}
  // "Extra brightness": while the frame has a brief, bright flash (a lightning bolt, a firework bursting),
  // mark where it is - cols[x] = 1 for each column it touches, rows[y] = 1 for each row (both start at 0;
  // W and H entries) - and return true. The sketch then lights only the panel rows the flash is on, for
  // more of each refresh, so it comes out several times brighter; the rest goes dark for that moment.
  // The fewer panel rows it covers, the bigger the gain. Only for short flashes: the sketch limits how
  // long and how often.
  virtual bool boostMask(const Params& p, uint8_t* cols, uint8_t* rows) const { (void)p; (void)cols; (void)rows; return false; }
  // With boostMask: true, draw() draws the picture as usual, and the panel adds light to the flash, which
  // boostFlash draws on its own, for boostFrames 120ths of a second: either on its own between whole
  // refreshes, or on top of the picture (boostOnTop). Each colour channel of the flash is either on (128
  // and up) or off there. False: draw() shows only the flash, on black, for that frame.
  virtual bool boostKeepsPicture() const { return false; }
  // With boostKeepsPicture: how long the panel adds the extra light, in 120ths of a second, and how.
  virtual int boostFrames(const Params& p) const { (void)p; return 1; }
  virtual bool boostOnTop(const Params& p) const { (void)p; return false; }
  // With boostKeepsPicture: draws the flash alone into out (W x H, all black to start); false: none.
  virtual bool boostFlash(const Params& p, RGB* out) const { (void)p; (void)out; return false; }
  // The 13 choices of an "Extra brightness" dropdown (off; on top of the picture, then on its own, each 1
  // to 8 frames), from its setting, 0..1: whether it is on, on top, and for how many 120ths of a second.
  static int flashChoice(float v) { return (int)(v * 12.f + 0.5f); }
  static bool flashOn(float v) { return flashChoice(v) > 0; }
  static bool flashOnTop(float v) { return flashChoice(v) >= 1 && flashChoice(v) <= 6; }
  static int flashFrames(float v) { static const int F[6] = {1, 2, 3, 4, 6, 8}; const int c = flashChoice(v); return c ? F[(c - 1) % 6] : 1; }
  static const int NUM_PALETTES = 8;

 protected:
  int W = 0, H = 0;
  float T = 0;
  Rng rng;
};

// Step blending for effects that move in whole steps (sand grains): after each simulation step the
// state is drawn into `cur`, the previous drawing kept in `prev`, and frames in between show a mix.
// Grains then glide between cells instead of hopping.
struct StepBlend {
  RGB *prev = nullptr, *cur = nullptr;
  int n = 0;
  bool valid = false;
  void alloc(int count) {
    release();
    n = count; prev = (RGB*)calloc(n, sizeof(RGB)); cur = (RGB*)calloc(n, sizeof(RGB));
  }
  void release() { free(prev); free(cur); prev = cur = nullptr; n = 0; valid = false; }
  template <class F> void stepped(F render) {  // call after each simulation step
    RGB* t = prev; prev = cur; cur = t;
    ditherReset();
    render(cur);
    if (!valid) { memcpy(prev, cur, sizeof(RGB) * n); valid = true; }
  }
  void out(RGB* o, float t) const {  // t: 0 = previous step, 1 = latest step
    if (!valid) return;
    t = t * t * (3.f - 2.f * t);
    const int k = (int)(clampf(t, 0.f, 1.f) * 256.f);
    for (int i = 0; i < n; i++) {
      o[i].r = (uint8_t)(prev[i].r + (((cur[i].r - prev[i].r) * k) >> 8));
      o[i].g = (uint8_t)(prev[i].g + (((cur[i].g - prev[i].g) * k) >> 8));
      o[i].b = (uint8_t)(prev[i].b + (((cur[i].b - prev[i].b) * k) >> 8));
    }
  }
};

// ================================================================ shared helpers for the newer effects
// fast sine via table (the ESP32's sinf is slow when called per pixel)
inline float fsin(float x) {
  static float tab[1025];
  static bool init = false;
  if (!init) { for (int i = 0; i <= 1024; i++) tab[i] = sinf(i * 6.2831853f / 1024.f); init = true; }
  float t = x * (1024.f / 6.2831853f);
  t -= floorf(t / 1024.f) * 1024.f;
  int i = (int)t;
  float f = t - i;
  i &= 1023;  // rounding can leave t at exactly 1024 (the same angle as 0): tab[i + 1] would read past the end
  return tab[i] + (tab[i + 1] - tab[i]) * f;
}
inline float fcos(float x) { return fsin(x + 1.5707963f); }
inline float hash2f(int x, int y, int s) {
  return hash1((int)(((uint32_t)x * 73856093u) ^ ((uint32_t)y * 19349663u) ^ ((uint32_t)s * 83492791u)));
}
inline void blendPx(RGB* out, int W, int H, int x, int y, Col c, float a) {
  if (x < 0 || y < 0 || x >= W || y >= H || a <= 0.f) return;
  RGB& o = out[y * W + x];
  Col oc = {(float)o.r, (float)o.g, (float)o.b};
  o = toRGB(mix(oc, c, clampf(a, 0.f, 1.f)));
}

// 3 x 5 capitals for small labels (4 px per letter)
inline void tinyText(RGB* out, int W, int H, int x, int y, const char* s, Col c, float a) {
  static const char* G[26] = {
      "010101111101101", "110101110101110", "011100100100011", "110101101101110", "111100110100111",
      "111100110100100", "011100101101011", "101101111101101", "111010010010111", "001001001101010",
      "101101110101101", "100100100100111", "101111111101101", "110101101101101", "010101101101010",
      "110101110100100", "010101101110011", "110101110101101", "011100010001110", "111010010010010",
      "101101101101111", "101101101101010", "101101111111101", "101101010101101", "101101010010010",
      "111001010100111"};
  for (; *s; s++, x += 4) {
    char ch = *s;
    if (ch >= 'a' && ch <= 'z') ch -= 32;
    static const char* D[10] = {"111101101101111", "010110010010111", "111001111100111", "111001111001111", "101101111001001",
                                "111100111001111", "111100111101111", "111001001010010", "111101111101111", "111101111001111"};
    const char* g = nullptr;
    if (ch >= 'A' && ch <= 'Z') g = G[ch - 'A'];
    else if (ch >= '0' && ch <= '9') g = D[ch - '0'];
    else if (ch == '#') g = "101111101111101";
    else if (ch == ':') g = "000010000010000";
    else if (ch == '-') g = "000000111000000";
    else if (ch == '.') g = "000000000000010";
    else if (ch == '/') g = "001001010100100";
    else if (ch == '*') g = "000101010101000";
    if (!g) continue;
    for (int k = 0; k < 15; k++)
      if (g[k] == '1') blendPx(out, W, H, x + k % 3, y + k / 3, c, a);
  }
}

// Grain motion for the sand effects: each simulation step records which grains moved where, so
// frames between steps can draw moving grains part way along their path (soft-edged), instead of
// cross-fading cell colours (which in a dense stream reads as no motion, or even backwards).
struct GrainMotion {
  uint16_t *from = nullptr, *to = nullptr;
  uint8_t* arrived = nullptr;  // 1 = this cell's grain moved in during the last step
  uint16_t* left = nullptr;    // per cell: 1 + the move whose grain left it during the last step (0: none)
  float* sum = nullptr;        // per pixel while drawing: colour x coverage (r, g, b) and coverage
  int n = 0, cap = 0;
  void alloc(int cells) {
    release();
    cap = cells;
    from = (uint16_t*)malloc(sizeof(uint16_t) * cells); to = (uint16_t*)malloc(sizeof(uint16_t) * cells);
    arrived = (uint8_t*)calloc(cells, 1);
    left = (uint16_t*)calloc(cells, sizeof(uint16_t));
    sum = (float*)calloc(cells * 4, sizeof(float));
  }
  void release() {
    free(from); free(to); free(arrived); free(left); free(sum);
    from = to = nullptr; arrived = nullptr; left = nullptr; sum = nullptr; n = cap = 0;
  }
  void begin() {  // start of a simulation step: forget the previous step's moves
    if (!arrived) return;
    for (int i = 0; i < n; i++) { arrived[to[i]] = 0; left[from[i]] = 0; }
    n = 0;
  }
  void move(int a, int b) {
    if (!arrived) return;
    if (arrived[a]) {  // the same grain moving twice in one step: extend its path
      for (int i = n - 1; i >= 0; i--)
        if (to[i] == a) { to[i] = (uint16_t)b; arrived[a] = 0; arrived[b] = 1; return; }
    }
    if (n < cap) { from[n] = (uint16_t)a; to[n] = (uint16_t)b; left[a] = (uint16_t)(n + 1); n++; arrived[b] = 1; }
  }
  void clear() { begin(); }
  // draw the moving grains at fraction t (0 = where they started, 1 = where they are now). Each grain
  // is spread over the (up to) four pixels it overlaps; the coverage of all grains is added up per
  // pixel first and drawn once, so a stream of grains between cells stays solid instead of dimming
  // (two half-covered grains blended one after the other gave 75%: bands flashing at the step rate).
  // A chain of grains moving together (each one into the cell the one ahead of it just left) moves as
  // one: a cell that is full both before and after the step stays solid, its colour changing from the
  // grain that left to the grain that came in, and only the chain's front and back glide. Drawn grain
  // by grain, the half-way positions of a diagonal chain left dark 45 degree lines between them.
  template <class ColourOf> void draw(RGB* out, int W, int H, const uint8_t* g, float t, ColourOf colourOf) const {
    const int dx[4] = {0, 1, 0, 1}, dy[4] = {0, 0, 1, 1};
    auto add = [&](int px, int py, Col c, float w, bool second) {
      if (px < 0 || py < 0 || px >= W || py >= H || w <= 0.f) return;
      if (!sum) { if (!second) blendPx(out, W, H, px, py, c, w); return; }
      float* s = sum + 4 * (py * W + px);
      if (!second) { s[0] += c.r * w; s[1] += c.g * w; s[2] += c.b * w; s[3] += w; }
      else if (s[3] > 0.f) {  // second pass: draw each touched pixel once, then clear it
        const float inv = 1.f / s[3];
        blendPx(out, W, H, px, py, {s[0] * inv, s[1] * inv, s[2] * inv}, fminf(1.f, s[3]));
        s[0] = s[1] = s[2] = s[3] = 0.f;
      }
    };
    for (int pass = 0; pass < 2; pass++)
      for (int i = 0; i < n; i++) {
        uint8_t v = g[to[i]];
        if (!v) continue;
        const bool refilled = arrived[from[i]] && g[from[i]];  // another grain took this one's place
        const bool intoFull = left[to[i]] != 0;                // it took the place of one that left
        if (refilled) {  // the cell it left stays full: solid, fading to the grain that came in
          const Col c = pass ? Col{} : mix(colourOf(v), colourOf(g[from[i]]), t);
          add(from[i] % W, from[i] / W, c, 1.f, pass);
        }
        if (refilled && intoFull) continue;  // inside a chain: both its cells are drawn solid
        float x = (from[i] % W) + ((to[i] % W) - (from[i] % W)) * t;
        float y = (from[i] / W) + ((to[i] / W) - (from[i] / W)) * t;
        int x0 = (int)floorf(x), y0 = (int)floorf(y);
        float fx = x - x0, fy = y - y0;
        const float w[4] = {(1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy};
        const Col c = pass ? Col{} : colourOf(v);
        for (int k = 0; k < 4; k++) add(x0 + dx[k], y0 + dy[k], c, w[k], pass);
      }
  }
};

inline void addPx(RGB* out, int W, int H, int x, int y, Col c, float a) {
  if (x < 0 || y < 0 || x >= W || y >= H || a <= 0.f) return;
  RGB& o = out[y * W + x];
  o = toRGB({o.r + c.r * a, o.g + c.g * a, o.b + c.b * a});
}
// soft dot with sub-pixel position
inline void dot(RGB* out, int W, int H, float x, float y, float r, Col c, float a, bool additive) {
  int x0 = (int)floorf(x - r - 1), x1 = (int)ceilf(x + r + 1), y0 = (int)floorf(y - r - 1), y1 = (int)ceilf(y + r + 1);
  for (int yy = y0; yy <= y1; yy++)
    for (int xx = x0; xx <= x1; xx++) {
      float dx = xx + 0.5f - x, dy = yy + 0.5f - y, d = sqrtf(dx * dx + dy * dy);
      float k = clampf(r + 0.5f - d, 0.f, 1.f);
      if (additive) addPx(out, W, H, xx, yy, c, k * a); else blendPx(out, W, H, xx, yy, c, k * a);
    }
}

// soft additive point: spreads a fractional position over 4 pixels
inline void splat4(RGB* out, int W, int H, float x, float y, Col c, float a) {
  int x0 = (int)floorf(x - 0.5f), y0 = (int)floorf(y - 0.5f);
  float fx = x - 0.5f - x0, fy = y - 0.5f - y0;
  addPx(out, W, H, x0, y0, c, a * (1 - fx) * (1 - fy));
  addPx(out, W, H, x0 + 1, y0, c, a * fx * (1 - fy));
  addPx(out, W, H, x0, y0 + 1, c, a * (1 - fx) * fy);
  addPx(out, W, H, x0 + 1, y0 + 1, c, a * fx * fy);
}
// soft additive line (streaks, bolts)
inline void softLine(RGB* out, int W, int H, float x0, float y0, float x1, float y1, Col c, float a) {
  float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
  int n = (int)(len * 2.f) + 1;
  for (int i = 0; i <= n; i++) {
    float t = (float)i / n;
    splat4(out, W, H, x0 + dx * t, y0 + dy * t, c, a * 0.5f);
  }
}
// fractal noise: a few octaves of noise2, 0..1
inline float fbm2(float x, float y, int oct) {
  float s = 0, amp = 0.5f, tot = 0;
  for (int i = 0; i < oct; i++) { s += amp * noise2(x, y); tot += amp; x *= 2.03f; y *= 2.03f; amp *= 0.5f; }
  return s / tot;
}

// ---------------------------------------------------------------- Weather data
// The current weather, filled in by the sketch (Open-Meteo) for the weather effect.
struct WeatherNow {
  bool valid = false;
  int code = 0;            // WMO weather code
  float temp = 0;          // in the chosen unit
  bool day = true;
  float cloud = 0;         // 0..100 %
  float wind = 0;          // km/h
  float precip = 0;        // mm
  bool fahrenheit = false;
};
inline WeatherNow weather;

// ---------------------------------------------------------------- Globe settings
// Per-body settings for the globe effect, filled in by the sketch (stored with the other settings).
struct GlobeSettings {
  static const int N = 8;      // bodies
  uint8_t body = 0;            // 0..7 = Earth, Moon, Mars, Jupiter, Saturn, Neptune, Sun, black hole; 8 = cycle
  uint8_t light[N] = {1, 1, 1, 1, 1, 1, 0, 0};   // lighting 0 lit, 1 half, 2 crescent, 3 night (Sun, black hole: colour)
  uint8_t rot[N] = {25, 15, 25, 35, 30, 25, 20, 35};
  uint8_t a[N] = {61, 50, 0, 0, 55, 0, 30, 25};   // Earth: pole towards us (0..100 = 90 S .. 90 N); Moon: phase; Saturn: ring tilt; Sun: activity; black hole: view tilt
  uint8_t b[N] = {0, 0, 0, 0, 0, 0, 30, 50};      // Sun: eruptions; black hole: disc size
  uint8_t flag[N] = {1, 1, 0, 1, 0, 1, 0, 1};    // Earth: atmosphere; Moon: today's phase; Jupiter: red spot; Neptune: streaks; black hole: Doppler beaming
  uint8_t cycleIdx = 1;        // time on each body in cycle mode: 30 s, 1, 2, 5, 10 min
  bool stars = true;
  float moonToday = -1;        // today's moon phase 0..1 (0 = new, 0.5 = full), -1 = unknown time
  uint8_t cityLights = 1;      // Earth: city lights on the night side (added in 1.12: Settings migrates older layouts)
};
inline GlobeSettings globeSet;
inline int globeShown = -1;  // the body the globe effect is showing now (-1 none yet), for the web page

// ================================================================ shared helpers
// 2 x 2 supersampled convex polygon (any winding), blended
inline void fillConvex(RGB* out, int W, int H, const float* px, const float* py, int n, Col c, float a) {
  if (a <= 0.f) return;
  float x0 = px[0], x1 = px[0], y0 = py[0], y1 = py[0], area = 0;
  for (int i = 0; i < n; i++) {
    x0 = fminf(x0, px[i]); x1 = fmaxf(x1, px[i]); y0 = fminf(y0, py[i]); y1 = fmaxf(y1, py[i]);
    int j = (i + 1) % n;
    area += px[i] * py[j] - px[j] * py[i];
  }
  const float sg = area < 0 ? -1.f : 1.f;
  int ix0 = (int)floorf(x0), ix1 = (int)ceilf(x1), iy0 = (int)floorf(y0), iy1 = (int)ceilf(y1);
  ix0 = ix0 < 0 ? 0 : ix0; iy0 = iy0 < 0 ? 0 : iy0;
  ix1 = ix1 > W - 1 ? W - 1 : ix1; iy1 = iy1 > H - 1 ? H - 1 : iy1;
  for (int y = iy0; y <= iy1; y++)
    for (int x = ix0; x <= ix1; x++) {
      int hits = 0;
      for (int s = 0; s < 4; s++) {
        float sx = x + 0.25f + 0.5f * (s & 1), sy = y + 0.25f + 0.5f * (s >> 1);
        bool in = true;
        for (int i = 0; i < n && in; i++) {
          int j = (i + 1) % n;
          if (((px[j] - px[i]) * (sy - py[i]) - (py[j] - py[i]) * (sx - px[i])) * sg < 0) in = false;
        }
        hits += in;
      }
      if (hits) blendPx(out, W, H, x, y, c, a * hits * 0.25f);
    }
}
// anti-aliased line, blended (not additive): width ~1 px
inline void blendLine(RGB* out, int W, int H, float x0, float y0, float x1, float y1, Col c, float a) {
  float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
  int n = (int)(len * 2.f) + 1;
  for (int i = 0; i <= n; i++) {
    float t = (float)i / n, x = x0 + dx * t - 0.5f, y = y0 + dy * t - 0.5f;
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float fx = x - xi, fy = y - yi;
    blendPx(out, W, H, xi, yi, c, a * 0.55f * (1 - fx) * (1 - fy));
    blendPx(out, W, H, xi + 1, yi, c, a * 0.55f * fx * (1 - fy));
    blendPx(out, W, H, xi, yi + 1, c, a * 0.55f * (1 - fx) * fy);
    blendPx(out, W, H, xi + 1, yi + 1, c, a * 0.55f * fx * fy);
  }
}
// atan2 to about 0.005 rad, without the library call (spirals, tunnels, radar)
inline float fastAtan2(float y, float x) {
  const float ax = fabsf(x), ay = fabsf(y), mx = ax > ay ? ax : ay, mn = ax > ay ? ay : ax;
  if (mx <= 0.f) return 0.f;
  const float a = mn * fastRecip(mx), s = a * a;
  float r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
  if (ay > ax) r = 1.57079637f - r;
  if (x < 0) r = 3.14159274f - r;
  return y < 0 ? -r : r;
}
// The scrolling message's text, printable ASCII (the sketch keeps it in its settings, the page edits it)
inline char fxMessage[161] = "Hello from Ambi!";
inline Col hueCol(float h) {  // fully saturated hue 0..1
  h -= floorf(h);
  float r = clampf(fabsf(h * 6.f - 3.f) - 1.f, 0.f, 1.f), g = clampf(2.f - fabsf(h * 6.f - 2.f), 0.f, 1.f), b = clampf(2.f - fabsf(h * 6.f - 4.f), 0.f, 1.f);
  return {r * 255.f, g * 255.f, b * 255.f};
}
// shaded ball with a soft edge: lit from the upper left, with a highlight
inline void shadedBall(RGB* out, int W, int H, float cx, float cy, float r, Col c, float a = 1.f) {
  int x0 = (int)floorf(cx - r - 1), x1 = (int)ceilf(cx + r + 1), y0 = (int)floorf(cy - r - 1), y1 = (int)ceilf(cy + r + 1);
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      float dx = (x + 0.5f - cx) / r, dy = (y + 0.5f - cy) / r, d2 = dx * dx + dy * dy;
      float cov = clampf((1.f - sqrtf(d2)) * r + 0.5f, 0.f, 1.f);
      if (cov <= 0.f) continue;
      float nz = sqrtf(fmaxf(0.f, 1.f - d2));
      float lam = clampf(-0.45f * dx - 0.55f * dy + 0.7f * nz, 0.f, 1.f);
      float spec = powf(clampf(-0.35f * dx - 0.45f * dy + 0.82f * nz, 0.f, 1.f), 18.f);
      Col k = add(mul(c, 0.28f + 0.72f * lam), mul({255, 255, 255}, spec * 0.8f));
      blendPx(out, W, H, x, y, k, cov * a);
    }
}


inline const AudioFrame* heard(const Params& p) { return p.audio && p.audio->ok ? p.audio : nullptr; }
// no sound to show: a quiet note in the middle of the screen. No AudioFrame at all means the
// microphone is switched off in the page; one that isn't ok means none answered.
inline void noMic(RGB* out, int W, int H, const Params& p) {
  const char* msg = p.audio ? "NO MIC" : "MIC OFF";
  const int w = (int)strlen(msg) * 4 - 1, x0 = (W - w) / 2, y0 = H / 2 - 2;
  for (int y = y0 - 2; y < y0 + 7; y++)
    for (int x = x0 - 3; x < x0 + w + 3; x++) blendPx(out, W, H, x, y, {0, 0, 0}, 0.85f);
  tinyText(out, W, H, x0, y0, msg, {110, 110, 120}, 0.9f);
}
// a band value read between the 64 bands (t = 0..1 across them)
inline float bandAt(const float* b, float t) {
  float x = clampf(t, 0.f, 1.f) * (AudioFrame::NB - 1);
  int i = (int)x; float f = x - i;
  return i + 1 < AudioFrame::NB ? lerpf(b[i], b[i + 1], f) : b[i];
}
// smoothing for bars: quick up, slower down
inline void follow(float* v, const float* src, int n, float dt, float fall) {
  for (int i = 0; i < n; i++) {
    if (src[i] > v[i]) v[i] += (src[i] - v[i]) * fminf(1.f, dt * 40.f);
    else v[i] += (src[i] - v[i]) * fminf(1.f, dt / fall);
  }
}

// lets a range-for walk a heap array (nothing when it isn't allocated)
template <class T> struct Span { T* b; int n; T* begin() const { return b; } T* end() const { return b + (b ? n : 0); } };

// 5 x 7 capitals and digits (one byte per row, bit 4 = left)
inline const uint8_t* glyph57(char c) {
  static const uint8_t A[26][7] = {
      {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}, {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E},
      {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}, {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10},
      {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}, {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E},
      {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}, {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F},
      {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11}, {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},
      {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}, {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}, {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11},
      {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}, {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}, {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},
      {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}, {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}, {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11},
      {0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}};
  static const uint8_t D[10][7] = {
      {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}, {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F},
      {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}, {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
      {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}, {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E},
      {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}};
  static const uint8_t COLON[7] = {0, 0x04, 0x04, 0, 0x04, 0x04, 0};
  if (c >= 'a' && c <= 'z') c -= 32;
  if (c >= 'A' && c <= 'Z') return A[c - 'A'];
  if (c >= '0' && c <= '9') return D[c - '0'];
  if (c == ':') return COLON;
  return nullptr;
}
// a 5 x 7 character, each dot a s x s square
inline void char57(RGB* out, int W, int H, int x, int y, char ch, int s, Col c, float a) {
  const uint8_t* g = glyph57(ch);
  if (!g) return;
  for (int r = 0; r < 7; r++)
    for (int k = 0; k < 5; k++)
      if (g[r] & (0x10 >> k))
        for (int yy = 0; yy < s; yy++)
          for (int xx = 0; xx < s; xx++) blendPx(out, W, H, x + k * s + xx, y + r * s + yy, c, a);
}

// A 5 x 7 font with every printable character (scrolling message, neon sign): five columns each, bit 0
// the top row, for 32 (space) to 126 (~); anything else draws as '?'.
inline const uint8_t* font5x7(char ch) {
  static const uint8_t F[95][5] = {
      {0x00, 0x00, 0x00, 0x00, 0x00}, {0x00, 0x00, 0x5F, 0x00, 0x00}, {0x00, 0x07, 0x00, 0x07, 0x00}, {0x14, 0x7F, 0x14, 0x7F, 0x14},
      {0x24, 0x2A, 0x7F, 0x2A, 0x12}, {0x23, 0x13, 0x08, 0x64, 0x62}, {0x36, 0x49, 0x55, 0x22, 0x50}, {0x00, 0x05, 0x03, 0x00, 0x00},
      {0x00, 0x1C, 0x22, 0x41, 0x00}, {0x00, 0x41, 0x22, 0x1C, 0x00}, {0x08, 0x2A, 0x1C, 0x2A, 0x08}, {0x08, 0x08, 0x3E, 0x08, 0x08},
      {0x00, 0x50, 0x30, 0x00, 0x00}, {0x08, 0x08, 0x08, 0x08, 0x08}, {0x00, 0x60, 0x60, 0x00, 0x00}, {0x20, 0x10, 0x08, 0x04, 0x02},
      {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00}, {0x42, 0x61, 0x51, 0x49, 0x46}, {0x21, 0x41, 0x45, 0x4B, 0x31},
      {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39}, {0x3C, 0x4A, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03},
      {0x36, 0x49, 0x49, 0x49, 0x36}, {0x06, 0x49, 0x49, 0x29, 0x1E}, {0x00, 0x36, 0x36, 0x00, 0x00}, {0x00, 0x56, 0x36, 0x00, 0x00},
      {0x08, 0x14, 0x22, 0x41, 0x00}, {0x14, 0x14, 0x14, 0x14, 0x14}, {0x00, 0x41, 0x22, 0x14, 0x08}, {0x02, 0x01, 0x51, 0x09, 0x06},
      {0x32, 0x49, 0x79, 0x41, 0x3E}, {0x7E, 0x11, 0x11, 0x11, 0x7E}, {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22},
      {0x7F, 0x41, 0x41, 0x22, 0x1C}, {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 0x09, 0x09, 0x09, 0x01}, {0x3E, 0x41, 0x49, 0x49, 0x7A},
      {0x7F, 0x08, 0x08, 0x08, 0x7F}, {0x00, 0x41, 0x7F, 0x41, 0x00}, {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41},
      {0x7F, 0x40, 0x40, 0x40, 0x40}, {0x7F, 0x02, 0x0C, 0x02, 0x7F}, {0x7F, 0x04, 0x08, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E},
      {0x7F, 0x09, 0x09, 0x09, 0x06}, {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 0x09, 0x19, 0x29, 0x46}, {0x46, 0x49, 0x49, 0x49, 0x31},
      {0x01, 0x01, 0x7F, 0x01, 0x01}, {0x3F, 0x40, 0x40, 0x40, 0x3F}, {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F},
      {0x63, 0x14, 0x08, 0x14, 0x63}, {0x07, 0x08, 0x70, 0x08, 0x07}, {0x61, 0x51, 0x49, 0x45, 0x43}, {0x00, 0x7F, 0x41, 0x41, 0x00},
      {0x02, 0x04, 0x08, 0x10, 0x20}, {0x00, 0x41, 0x41, 0x7F, 0x00}, {0x04, 0x02, 0x01, 0x02, 0x04}, {0x40, 0x40, 0x40, 0x40, 0x40},
      {0x00, 0x01, 0x02, 0x04, 0x00}, {0x20, 0x54, 0x54, 0x54, 0x78}, {0x7F, 0x48, 0x44, 0x44, 0x38}, {0x38, 0x44, 0x44, 0x44, 0x20},
      {0x38, 0x44, 0x44, 0x48, 0x7F}, {0x38, 0x54, 0x54, 0x54, 0x18}, {0x08, 0x7E, 0x09, 0x01, 0x02}, {0x0C, 0x52, 0x52, 0x52, 0x3E},
      {0x7F, 0x08, 0x04, 0x04, 0x78}, {0x00, 0x44, 0x7D, 0x40, 0x00}, {0x20, 0x40, 0x44, 0x3D, 0x00}, {0x7F, 0x10, 0x28, 0x44, 0x00},
      {0x00, 0x41, 0x7F, 0x40, 0x00}, {0x7C, 0x04, 0x18, 0x04, 0x78}, {0x7C, 0x08, 0x04, 0x04, 0x78}, {0x38, 0x44, 0x44, 0x44, 0x38},
      {0x7C, 0x14, 0x14, 0x14, 0x08}, {0x08, 0x14, 0x14, 0x18, 0x7C}, {0x7C, 0x08, 0x04, 0x04, 0x08}, {0x48, 0x54, 0x54, 0x54, 0x20},
      {0x04, 0x3F, 0x44, 0x40, 0x20}, {0x3C, 0x40, 0x40, 0x20, 0x7C}, {0x1C, 0x20, 0x40, 0x20, 0x1C}, {0x3C, 0x40, 0x30, 0x40, 0x3C},
      {0x44, 0x28, 0x10, 0x28, 0x44}, {0x0C, 0x50, 0x50, 0x50, 0x3C}, {0x44, 0x64, 0x54, 0x4C, 0x44}, {0x00, 0x08, 0x36, 0x41, 0x00},
      {0x00, 0x00, 0x7F, 0x00, 0x00}, {0x00, 0x41, 0x36, 0x08, 0x00}, {0x08, 0x04, 0x08, 0x10, 0x08}};
  const int i = (uint8_t)ch - 32;
  return F[i >= 0 && i < 95 ? i : 31];  // anything else: '?'
}
// the columns of a character that have dots (a space: 3 columns), and where they start
inline void font5x7Span(char ch, int& first, int& width) {
  const uint8_t* g = font5x7(ch);
  int a = 0, b = 4;
  while (a <= 4 && !g[a]) a++;
  if (a > 4) { first = 0; width = 3; return; }
  while (!g[b]) b--;
  first = a; width = b - a + 1;
}

// ================================================================ registering effects
// Each effect file ends with FX_REGISTER, which adds the effect to the list the sketch builds its effects
// from at boot. Nothing else needs editing: drop a new file into src/effects/ and build.
//
//   FX_REGISTER(lava, fx::effect<fx::Lava>("lava", "Lava")   // id (saved settings key), tab name
//       .group("glow", 10)                                     // tab row (FX_GROUPS) and place in it
//       .amount(55)                                            // defaults that differ from the usual
//       .card(R"card(amt:'Blobs',pals:[...])card"));           // the web page's settings card
//
// The id keys the effect's saved settings: never change it once the effect has been on a panel.

// The rows of tabs on the web page, in order (the panel's buttons step through effects the same way).
// state: the id of a status note the page fills in after the row's title ('' = none).
struct FxGroup { const char* key; const char* title; const char* state; };
inline const FxGroup FX_GROUPS[] = {
    {"glow", "Glow and light", ""},         {"water", "Water", ""},
    {"sky", "Sky and space", ""},           {"nature", "Nature and seasons", ""},
    {"physics", "Physics toys", ""},        {"science", "Science", ""},
    {"maths", "Maths and patterns", ""},    {"computers", "Computers and games", ""},
    {"sound", "Sound (needs the microphone)", "micState"},
    {"clocks", "Clocks", "clockState"},     {"internet", "Needs internet", "netState"},
    {"test", "Panel test", ""}};
inline const int FX_NUM_GROUPS = sizeof(FX_GROUPS) / sizeof(FX_GROUPS[0]);

struct EffectInfo {
  const char* id = nullptr;       // stable key for its saved settings
  const char* name = nullptr;     // tab name on the web page
  const char* groupKey = "";      // FX_GROUPS key; unknown keys land in a row called Other
  int order = 1000;               // place in its row, smaller first
  const char* cardText = "";      // the settings card: the fields of a JS object (see src/effects/README.md)
  struct Defaults { uint8_t amount = 50, amount2 = 30, amount3 = 50, amount4 = 50, speed = 50, flag = 0, flag2 = 0, flag3 = 0, palette = 0; } def;
  uint16_t cycleSecs = 0;         // > 0: by default it cycles through its first setting's choices, this long on each
  bool inPsram = false;           // build the effect object in PSRAM (big objects that touch little per frame)
  bool fixed = false;             // runs at 1x whatever the speed slider says (clocks, sound)
  bool internet = false;          // needs the internet: skipped while the panel is off your WiFi
  bool turns = false;             // turned upside down, it calls turnOver() instead of rotating
  bool dbl = false;               // drawn at twice the size and shrunk on small panels (drawsDouble)
  size_t size = 0;
  Effect* (*construct)(void* mem) = nullptr;  // builds the effect in size bytes at mem

  EffectInfo& group(const char* key, int place) { groupKey = key; order = place; return *this; }
  EffectInfo& card(const char* js) { cardText = js; return *this; }
  EffectInfo& amount(int v) { def.amount = (uint8_t)v; return *this; }    // 0..100 %
  EffectInfo& amount2(int v) { def.amount2 = (uint8_t)v; return *this; }
  EffectInfo& amount3(int v) { def.amount3 = (uint8_t)v; return *this; }
  EffectInfo& amount4(int v) { def.amount4 = (uint8_t)v; return *this; }
  EffectInfo& speed(int v) { def.speed = (uint8_t)v; return *this; }      // 50 = 1x
  EffectInfo& flag(int v) { def.flag = (uint8_t)v; return *this; }        // 0 / 1
  EffectInfo& flag2(int v) { def.flag2 = (uint8_t)v; return *this; }
  EffectInfo& flag3(int v) { def.flag3 = (uint8_t)v; return *this; }
  EffectInfo& palette(int v) { def.palette = (uint8_t)v; return *this; }
  EffectInfo& cycleChoices(int secs) { cycleSecs = (uint16_t)secs; return *this; }
  EffectInfo& psram() { inPsram = true; return *this; }
  EffectInfo& fixedSpeed() { fixed = true; return *this; }
  EffectInfo& needsInternet() { internet = true; return *this; }
  EffectInfo& turnsOver() { turns = true; return *this; }
  // On small panels, draw it at twice the width and height and shrink it (drawsDouble): smoother edges.
  // For effects of lines and round shapes; not for text, pixel art, single-pixel sparks or extra brightness.
  EffectInfo& smoothSmall() { dbl = true; return *this; }
};

// Drawing at twice the size (smoothSmall): on panels with at most a quarter of 128 x 64's pixels, such an
// effect is set up and drawn at twice the width and height, the same work as a 128 x 64 panel, and each
// 2 x 2 block shrunk to one pixel (shrinkHalf), which smooths its edges.
inline bool drawsDouble(const EffectInfo& i, int w, int h) { return i.dbl && 4 * w * h <= 128 * 64; }
// src (2w x 2h) -> dst (w x h): each pixel the average of its 2 x 2 block in linear light, so a thin bright
// line keeps its brightness instead of going dark at the edges.
inline void shrinkHalf(const RGB* src, RGB* dst, int w, int h) {
  static uint16_t lin[256];  // 0..255 -> linear light 0..65535 (gamma 2.2)
  if (!lin[255]) for (int v = 0; v < 256; v++) lin[v] = (uint16_t)(powf(v / 255.f, 2.2f) * 65535.f + 0.5f);
  auto back = [](uint32_t l) -> uint8_t {  // linear light -> the nearest 0..255
    int lo = 0, hi = 255;
    while (lo < hi) { const int m = (lo + hi + 1) >> 1; if (lin[m] <= l) lo = m; else hi = m - 1; }
    return (uint8_t)(lo < 255 && lin[lo + 1] - l < l - lin[lo] ? lo + 1 : lo);
  };
  const int W2 = 2 * w;
  for (int y = 0; y < h; y++) {
    const RGB* a = src + 2 * y * W2; const RGB* b = a + W2; RGB* o = dst + y * w;
    for (int x = 0; x < w; x++, a += 2, b += 2) {
      o[x].r = back((lin[a[0].r] + lin[a[1].r] + lin[b[0].r] + lin[b[1].r] + 2) >> 2);
      o[x].g = back((lin[a[0].g] + lin[a[1].g] + lin[b[0].g] + lin[b[1].g] + 2) >> 2);
      o[x].b = back((lin[a[0].b] + lin[a[1].b] + lin[b[0].b] + lin[b[1].b] + 2) >> 2);
    }
  }
}

template <class T> EffectInfo effect(const char* id, const char* name) {
  EffectInfo i;
  i.id = id; i.name = name; i.size = sizeof(T);
  i.construct = [](void* mem) -> Effect* { return new (mem) T(); };
  return i;
}

// Every registered effect, in a list built before setup() runs (file order is up to the linker: the
// sketch puts them in order).
struct Registered {
  EffectInfo info;
  Registered* next;
  explicit Registered(const EffectInfo& i) : info(i), next(head()) { head() = this; }
  static Registered*& head() { static Registered* h = nullptr; return h; }
};
#define FX_REGISTER(var, ...) static ::fx::Registered fxRegistered_##var(__VA_ARGS__)

// The registered effects as a list: count, and the i-th (in the linker's order)
inline int registeredCount() { int n = 0; for (Registered* r = Registered::head(); r; r = r->next) n++; return n; }
inline const EffectInfo* findRegistered(const char* id) {
  for (Registered* r = Registered::head(); r; r = r->next) if (!strcmp(r->info.id, id)) return &r->info;
  return nullptr;
}
inline int groupIndex(const char* key) {
  for (int g = 0; g < FX_NUM_GROUPS; g++) if (!strcmp(FX_GROUPS[g].key, key)) return g;
  return FX_NUM_GROUPS;  // "Other", after the rest
}
// Browsing order: by row, then place in the row, then name
inline bool browsesBefore(const EffectInfo& a, const EffectInfo& b) {
  const int ga = groupIndex(a.groupKey), gb = groupIndex(b.groupKey);
  if (ga != gb) return ga < gb;
  if (a.order != b.order) return a.order < b.order;
  return strcmp(a.name, b.name) < 0;
}
// How many choices a card's first setting has (its amtOpts list), 0 if none
inline int cardChoices(const char* card) {
  const char* s = strstr(card, "amtOpts:[");
  if (!s) return 0;
  s += 9;
  int n = 0, depth = 0; char q = 0; bool any = false;
  for (; *s; s++) {
    const char c = *s;
    if (q) { if (c == '\\' && s[1]) s++; else if (c == q) q = 0; continue; }
    if (c == '\'' || c == '"') { q = c; any = true; continue; }
    if (c == '[') depth++;
    else if (c == ']') { if (!depth--) break; }
    else if (c == ',' && !depth) n++;
    else if (c > ' ') any = true;
  }
  return any ? n + 1 : 0;
}

}  // namespace fx
