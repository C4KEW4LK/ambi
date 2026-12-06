#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Fractal zoom
// An endless dive into the Mandelbrot set, Julia sets, the Burning Ship, the Tricorn or the cubic /
// quartic Mandelbrots. A frame can't be computed whole every 1/30 s on the ESP32, so each "keyframe"
// is computed at twice the panel's resolution, a slice per frame, while the previous keyframe is shown
// zooming in towards it (2x per keyframe). Each next centre is picked on the busiest part of the edge
// of the set in the middle of the view, so the dive keeps finding detail. Floats run out of precision
// at about 2^15 zoom: then the dive fades out and a new one starts. Amount = which fractal,
// amount2 = how fast the colours cycle.
class FractalZoom : public Effect {
  enum { MANDEL, JULIA, SHIP, TRICORN, CUBIC, QUARTIC, NTYPE };
  struct View { float cx, cy, s; int maxIt; };  // s: half the view's height
  uint16_t *cur = nullptr, *nxt = nullptr;     // colour position (0..255 in steps of 1/255, +1); 0 = inside the set
  int KW = 0, KH = 0, cursor = 0;
  View cv{}, nv{};
  bool haveCur = false, nextReady = false, ending = false;
  float t = 0, shown = 0, power = 2;
  int type = MANDEL, depth = 0, maxDepth = 15, divesDone = 0;
  float jr = -0.8f, ji = 0.156f;  // Julia constant
  RGB lut[256];
  struct Pal { Col c[5]; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{{10, 4, 40}, {40, 90, 220}, {240, 250, 255}, {255, 170, 30}, {120, 20, 10}}},   // classic blue / gold
        {{{20, 0, 0}, {200, 20, 0}, {255, 150, 0}, {255, 250, 190}, {90, 10, 30}}},       // fire
        {{{0, 20, 30}, {0, 160, 170}, {190, 255, 230}, {40, 80, 220}, {10, 10, 70}}},     // ocean
        {{{60, 0, 90}, {255, 40, 140}, {255, 220, 60}, {40, 220, 120}, {20, 60, 200}}},   // psychedelic
        {{{4, 20, 6}, {30, 110, 40}, {180, 230, 100}, {255, 240, 180}, {70, 50, 20}}},     // forest
        {{{0, 4, 20}, {30, 80, 200}, {180, 230, 255}, {255, 255, 255}, {80, 60, 180}}},    // ice
        {{{30, 4, 40}, {190, 30, 90}, {255, 140, 50}, {255, 230, 140}, {80, 20, 100}}},    // sunset
        {{{6, 6, 8}, {70, 70, 80}, {170, 170, 180}, {255, 255, 255}, {40, 40, 50}}},       // mono
    };
    return P[i % NUM_PALETTES];
  }
  int typeFor(float amount) const { return optIndex(amount, NTYPE); }  // the choices in the order of the enum
  // smooth escape count of the point (re, im), 0 = inside
  float escape(float re, float im, int maxIt) const {
    float zx, zy, cr, ci;
    if (type == JULIA) { zx = re; zy = im; cr = jr; ci = ji; }
    else {
      zx = zy = 0; cr = re; ci = im;
      if (type == MANDEL) {  // inside the main cardioid or the period-2 bulb: no need to iterate
        const float xq = re - 0.25f, q = xq * xq + im * im;
        if (q * (q + xq) < 0.25f * im * im || (re + 1.f) * (re + 1.f) + im * im < 0.0625f) return 0;
      }
    }
    const float B = 256.f;
    int i = 0;
    float x2 = zx * zx, y2 = zy * zy;
    switch (type) {
      case SHIP:
        for (; i < maxIt && x2 + y2 < B; i++) { zy = 2.f * fabsf(zx * zy) + ci; zx = x2 - y2 + cr; x2 = zx * zx; y2 = zy * zy; }
        break;
      case TRICORN:
        for (; i < maxIt && x2 + y2 < B; i++) { zy = -2.f * zx * zy + ci; zx = x2 - y2 + cr; x2 = zx * zx; y2 = zy * zy; }
        break;
      case CUBIC:
        for (; i < maxIt && x2 + y2 < B; i++) { const float nx = zx * (x2 - 3.f * y2) + cr; zy = zy * (3.f * x2 - y2) + ci; zx = nx; x2 = zx * zx; y2 = zy * zy; }
        break;
      case QUARTIC:
        for (; i < maxIt && x2 + y2 < B; i++) {
          const float ax = x2 - y2, ay = 2.f * zx * zy;  // z^2, then squared again
          zx = ax * ax - ay * ay + cr; zy = 2.f * ax * ay + ci; x2 = zx * zx; y2 = zy * zy;
        }
        break;
      default:
        for (; i < maxIt && x2 + y2 < B; i++) { zy = 2.f * zx * zy + ci; zx = x2 - y2 + cr; x2 = zx * zx; y2 = zy * zy; }
    }
    if (i >= maxIt) return 0;
    const float mu = i + 1.f - logf(0.5f * logf(x2 + y2) / logf(16.f)) / logf(power);  // smooth, ~0 at the bailout
    return fmaxf(mu, 0.01f);
  }
  void startDive(float amount) {
    type = typeFor(amount);
    power = type == CUBIC ? 3.f : (type == QUARTIC ? 4.f : 2.f);
    static const float J[][2] = {{-0.8f, 0.156f}, {0.285f, 0.01f}, {-0.7269f, 0.1889f}, {-0.4f, 0.6f}, {-0.835f, -0.2321f}, {0.355f, 0.355f}, {-0.1f, 0.651f}};
    const int j = (int)(rng.f() * 7) % 7;
    jr = J[j][0]; ji = J[j][1];
    static const float V[NTYPE][3] = {{-0.6f, 0.f, 1.25f}, {0.f, 0.f, 1.2f}, {-0.45f, -0.45f, 1.1f}, {-0.3f, 0.f, 1.35f}, {0.f, 0.f, 1.25f}, {-0.1f, 0.f, 1.2f}};
    nv = {V[type][0], V[type][1], V[type][2], 64};
    if (type == SHIP && rng.f() < 0.7f) nv = {-1.762f, -0.045f, 0.055f, 96};  // usually from the little ship off its bow
    haveCur = false; nextReady = false; ending = false; cursor = 0; t = 0; shown = 0; depth = 0;
    maxDepth = 12 + (int)(rng.f() * 4);
    divesDone++;
  }
  // after a keyframe is done: where to go next. Best is right on the edge of the set (an escaping point
  // next to points inside it: spirals, mini copies), near the middle; else the slowest escaping point.
  bool pickNext() {
    int best = -1; float bestS = -1e9f;
    for (int k = 0; k < 600; k++) {
      const int i = KW / 4 + (int)(rng.f() * (KW / 2)), j = KH / 4 + (int)(rng.f() * (KH / 2));
      const uint16_t v = cur[j * KW + i];
      if (!v) continue;  // inside: not interesting
      int in = 0;
      float lo = 1e9f, hi = -1e9f;  // spread of colours around it: big = noisy, chaotic region
      for (int dj = -2; dj <= 2; dj++)
        for (int di = -2; di <= 2; di++) {
          const uint16_t w = cur[(j + dj) * KW + (i + di)];
          if (!w) { in++; continue; }
          const float c = (w - 1) / 255.f;
          lo = fminf(lo, c); hi = fmaxf(hi, c);
        }
      float spread = hi - lo;
      if (spread > 128.f) spread = 256.f - spread;  // (colours wrap round)
      const float di = (i - KW * 0.5f) / KW, dj = (j - KH * 0.5f) / KH;
      const float edge = in > 0 && in < 20 ? 100.f : 0.f;  // some of each: on the edge
      const float sc = edge - (type == SHIP ? 0.25f : 0.6f) * spread - 60.f * (di * di + dj * dj) + 25.f * rng.f();
      if (sc > bestS) { bestS = sc; best = j * KW + i; }
    }
    if (best < 0) return false;  // all inside: nothing to dive into
    const int i = best % KW, j = best / KW;
    const float hw = cv.s * W / H;
    nv.cx = cv.cx + ((i + 0.5f) / KW * 2.f - 1.f) * hw;
    nv.cy = cv.cy + ((j + 0.5f) / KH * 2.f - 1.f) * cv.s;
    nv.s = cv.s * 0.5f;
    nv.maxIt = (int)fminf(700.f, 64.f + 40.f * (depth + 1));
    // floats: stop before the pixel spacing gets near the precision of the coordinates
    const float mag = fmaxf(0.3f, fmaxf(fabsf(nv.cx), fabsf(nv.cy)));
    return nv.s / KH > mag * 4e-7f;
  }
  void swapIn() {
    uint16_t* tmp = cur; cur = nxt; nxt = tmp;
    cv = nv; haveCur = true; nextReady = false; cursor = 0; t = 0;
    if (depth >= maxDepth || !pickNext()) ending = true;
    depth++;
  }
  // compute up to `budget` iterations' worth of the next keyframe
  void compute(int budget) {
    const float hw = nv.s * W / H;
    const int n = KW * KH;
    while (cursor < n && budget > 0) {
      const int i = cursor % KW, j = cursor / KW;
      const float re = nv.cx + ((i + 0.5f) / KW * 2.f - 1.f) * hw;
      const float im = nv.cy + ((j + 0.5f) / KH * 2.f - 1.f) * nv.s;
      const float mu = escape(re, im, nv.maxIt);
      if (mu > 0) {  // colour position: log of the count, so deep zooms (high counts) keep their bands
        const float c = fmodf(logf(mu + 1.f) * 55.f, 256.f);
        nxt[cursor] = (uint16_t)(1 + (int)(c * 255.f));
      } else nxt[cursor] = 0;
      budget -= mu > 0 ? (int)mu + 4 : nv.maxIt + 4;
      cursor++;
    }
    if (cursor >= n) nextReady = true;
  }

 public:
  ~FractalZoom() { release(); }
  void release() override { free(cur); free(nxt); cur = nxt = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    KW = 2 * W; KH = 2 * H;
    if (!cur) cur = (uint16_t*)malloc(sizeof(uint16_t) * KW * KH);
    if (!nxt) nxt = (uint16_t*)malloc(sizeof(uint16_t) * KW * KH);
    divesDone = (int)(rng.f() * NTYPE);
    startDive(0.5f);
    lastAmount = -1;
  }
  float lastAmount = -1;
  bool atBreak() const override { return ending; }  // the dive is fading out
  int customBase() const override { return 1; }  // custom colours recolour the Fire palette (dark to bright)
  void step(float dt, const Params& p) override {
    T += dt;
    if (!cur || !nxt) return;
    if (lastAmount >= 0 && typeFor(p.amount) != typeFor(lastAmount)) startDive(p.amount);  // a new choice: start over
    if (lastAmount < 0) startDive(p.amount);
    lastAmount = p.amount;
    if (!ending && !nextReady) compute(100000);  // a few ms a frame on the ESP32-S3
    if (!haveCur) { if (nextReady) swapIn(); return; }
    shown += dt;
    // 2x zoom every 2.5 s (5 s at 1x), but never past what has been computed of the next keyframe
    float nt = t + dt / 2.5f;
    if (!ending) nt = fminf(nt, nextReady ? 1.f : (float)cursor / (KW * KH));
    t = fmaxf(t, fminf(nt, 1.f));
    if (t >= 1.f) {
      if (ending) startDive(p.amount);
      else if (nextReady) swapIn();
    }
  }
  void draw(RGB* out, const Params& p) override {
    if (!cur || !haveCur) { for (int i = 0; i < W * H; i++) out[i] = {0, 0, 0}; return; }
    const Pal& P = pal(p.palette);
    const Col stops[6] = {P.c[0], P.c[1], P.c[2], P.c[3], P.c[4], P.c[0]};
    float fade = fminf(1.f, shown / 1.2f);
    if (ending) fade *= 1.f - t;
    for (int i = 0; i < 256; i++) { const Col c = gradient(stops, 6, i / 256.f); lut[i] = {(uint8_t)(c.r * fade), (uint8_t)(c.g * fade), (uint8_t)(c.b * fade)}; }
    const RGB inside = {0, 0, 0};
    // the view now: centre moving towards the next keyframe's, size halving
    const float s = cv.s * exp2f(-t), cx = cv.cx + (nv.cx - cv.cx) * t, cy = cv.cy + (nv.cy - cv.cy) * t;
    const float hwK = cv.s * W / H, hw = s * W / H;
    const int icyc = (int)fmodf(T * (0.02f + 0.5f * p.amount2 * p.amount2) * 256.f, 256.f);
    for (int y = 0; y < H; y++) {
      const float im = cy + ((y + 0.5f) / H * 2.f - 1.f) * s;
      float fj = ((im - cv.cy) / cv.s + 1.f) * KH * 0.5f - 0.5f;
      fj = clampf(fj, 0.f, KH - 1.001f);
      const int j0 = (int)fj; const float bj = fj - j0;
      const int j1 = j0 + 1 < KH ? j0 + 1 : j0;
      for (int x = 0; x < W; x++) {
        const float re = cx + ((x + 0.5f) / W * 2.f - 1.f) * hw;
        float fi = ((re - cv.cx) / hwK + 1.f) * KW * 0.5f - 0.5f;
        fi = clampf(fi, 0.f, KW - 1.001f);
        const int i0 = (int)fi; const float bi = fi - i0;
        const int i1 = i0 + 1 < KW ? i0 + 1 : i0;
        const uint16_t v[4] = {cur[j0 * KW + i0], cur[j0 * KW + i1], cur[j1 * KW + i0], cur[j1 * KW + i1]};
        const float w[4] = {(1 - bi) * (1 - bj), bi * (1 - bj), (1 - bi) * bj, bi * bj};
        float r = 0, g = 0, b = 0;
        for (int k = 0; k < 4; k++) {
          RGB c = inside;
          if (v[k]) c = lut[((v[k] - 1) / 255 + icyc) & 255];
          r += c.r * w[k]; g += c.g * w[k]; b += c.b * w[k];
        }
        out[y * W + x] = toRGB({r, g, b});
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(fractal, fx::effect<fx::FractalZoom>("fractal", "Fractal zoom")
    .group("maths", 10)
    .amount(0)
    .cycleChoices(30)
    .card(R"card(cl:['Deep','Middle','Bright'],amt:'Fractal',amtOpts:['Mandelbrot','Julia sets','Burning ship','Tricorn','Cubic Mandelbrot','Quartic Mandelbrot'],amt2:'Colour cycling',pals:[['Classic','#2858dc','#ffaa1e'],['Fire','#c81400','#fffabe'],['Ocean','#00a0aa','#beffe6'],['Psychedelic','#ff288c','#28dc78'],['Forest','#1e6e28','#b4e664'],['Ice','#1e50c8','#b4e6ff'],['Sunset','#be1e5a','#ff8c32'],['Mono','#464650','#ffffff']])card"));
