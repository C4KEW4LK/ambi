// The build is -Os (size) by default; this effect is all tight loops, so this file is built for speed
#pragma GCC optimize("O2")
#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Grass
// A field of grass filling the panel, blowing in the wind: gusts sweep across it as visible waves
// (bent blades catch the light). Amount = grass density, amount2 = wind, flag = flowers.
// Up to 2,600 blades a frame: each is two soft lines drawn with integer blending straight into the
// frame (one sample per pixel of length, shared among the four pixels round it). What doesn't
// change between frames is worked out when the field is built; no divides or library floors per blade
// (both are slow on the ESP32).
class Grass : public Effect {
  // the whole panel is the field: blades scattered over it, drawn back (top) to front (bottom),
  // a little bigger towards the bottom, the wind's gusts rolling across them
  static const int MAXB = 2600;
#ifndef GRASS_LINE_A
#define GRASS_LINE_A 240
#endif
  static const int LINE_A = GRASS_LINE_A;  // a line's weight (of 256)
  // what doesn't change from frame to frame is worked out once, when the field is built
  struct Blade { float x, y, h, tint, ph, frad; uint8_t kind; };  // kind 0 grass, 1..3 flower
  Blade* bl = nullptr;
  int nb = 0, builtFor = -1;
  float gustX = 0, swayPh = 0;
  struct Pal { Col ground0, ground1, grass0, grass1, tip, flower[3]; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{8, 30, 8}, {22, 60, 14}, {20, 70, 20}, {60, 150, 40}, {170, 230, 100}, {{255, 230, 60}, {255, 255, 255}, {230, 80, 160}}},       // meadow
        {{50, 34, 10}, {100, 74, 22}, {110, 80, 20}, {200, 160, 50}, {255, 230, 140}, {{230, 40, 30}, {120, 140, 255}, {255, 250, 220}}},  // wheat
        {{2, 12, 16}, {6, 28, 32}, {6, 30, 34}, {20, 80, 80}, {80, 170, 150}, {{220, 255, 120}, {200, 210, 255}, {255, 160, 220}}},        // twilight
        {{30, 44, 54}, {64, 88, 100}, {60, 90, 110}, {150, 185, 200}, {235, 245, 255}, {{255, 255, 255}, {200, 230, 255}, {255, 210, 230}}},  // frost
        {{20, 36, 10}, {40, 70, 20}, {40, 110, 30}, {110, 200, 60}, {220, 255, 140}, {{255, 240, 80}, {255, 150, 200}, {170, 140, 255}}},  // spring
        {{40, 20, 8}, {80, 44, 16}, {100, 50, 15}, {190, 110, 30}, {255, 200, 90}, {{230, 60, 30}, {255, 200, 60}, {200, 90, 160}}},      // autumn
        {{2, 4, 10}, {6, 12, 24}, {8, 20, 30}, {40, 70, 100}, {150, 190, 230}, {{230, 240, 255}, {170, 190, 255}, {255, 230, 200}}},       // moonlit
        {{70, 50, 30}, {120, 90, 55}, {120, 110, 50}, {190, 170, 90}, {240, 230, 170}, {{255, 120, 60}, {255, 220, 80}, {230, 90, 160}}},   // dry
    };
    return P[i % NUM_PALETTES];
  }
  float hScale() const { return fmaxf(4.f, fminf(W, H) * 0.16f); }
  void build(float amount) {
    nb = (int)((0.35f + 0.65f * amount) * MAXB * fminf(1.f, W * H / 8192.f));
    if (nb > MAXB) nb = MAXB;
    const float hs = hScale();
    for (int i = 0; i < nb; i++) {
      Blade& b = bl[i];
      b.x = -2.f + rng.f() * (W + 4.f);
      b.y = rng.f() * (H + hs * 0.9f);  // roots below the bottom edge too, so their tips fill it
      const int len = 120 + rng.next() % 136, tint = rng.next() & 255;
      uint32_t r = rng.next() % 100;
      b.kind = r < 3 ? (uint8_t)(1 + r) : 0;
      const float depth = 0.7f + 0.5f * b.y / (H + hs);  // nearer (lower) = bigger
      b.h = hs * depth * (0.6f + 0.8f * len / 255.f);
      b.tint = (0.75f + 0.5f * tint / 255.f) * (0.75f + 0.3f * depth);
      b.ph = tint * 0.1f;
      b.frad = 0.55f + 0.3f * depth;
    }
    for (int i = 1; i < nb; i++) {  // back to front
      Blade t = bl[i]; int j = i - 1;
      while (j >= 0 && bl[j].y > t.y) { bl[j + 1] = bl[j]; j--; }
      bl[j + 1] = t;
    }
  }
  // sine from a table, for angles within a few hundred radians of 0
  static float sinT(float x) {
    static float tab[1025];
    static bool init = false;
    if (!init) { for (int i = 0; i <= 1024; i++) tab[i] = sinf(i * 6.2831853f / 1024.f); init = true; }
    const float t = x * (1024.f / 6.2831853f) + 65536.f;
    const int i = (int)t;
    const float f = t - (float)i;
    const int k = i & 1023;
    return tab[k] + (tab[k + 1] - tab[k]) * f;
  }
  static inline int ifloor(float v) { const int i = (int)v; return v < (float)i ? i - 1 : i; }
  // blend colour (r, g, b) into one pixel with weight a (0..256)
  static inline void px(RGB* out, int W, int H, int x, int y, int r, int g, int b, int a) {
    if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H || a <= 0) return;
    RGB& o = out[y * W + x];
    o.r = (uint8_t)(o.r + (((r - o.r) * a) >> 8));
    o.g = (uint8_t)(o.g + (((g - o.g) * a) >> 8));
    o.b = (uint8_t)(o.b + (((b - o.b) * a) >> 8));
  }
  // a soft line: one sample per pixel of length, each shared among the four pixels round it by how
  // near their centres it falls (pixel centres at +0.5), so the line is smooth across and along, ends
  // included, and glides as it moves. Fixed point (16.16) inside; a = 0..256. first = 1 leaves out the
  // starting point (already drawn as the end of the line before).
  static void line(RGB* out, int W, int H, float x0, float y0, float x1, float y1, int r, int g, int b, int a, int first) {
    // nearer blades are tinted brighter, which can take a channel past 255: the 8-bit blend would
    // wrap that round to a dark, wrongly coloured pixel
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    static float rec[64];
    if (rec[1] == 0.f) for (int i = 1; i < 64; i++) rec[i] = 1.f / i;
    const float dx = x1 - x0, dy = y1 - y0, adx = fabsf(dx), ady = fabsf(dy);
    int n = (int)(adx > ady ? adx : ady) + 1;  // steps of at most a pixel
    if (n > 63) n = 63;
    int X = (int)((x0 - 0.5f) * 65536.f), Y = (int)((y0 - 0.5f) * 65536.f);
    const int SX = (int)(dx * rec[n] * 65536.f), SY = (int)(dy * rec[n] * 65536.f);
    X += SX * first; Y += SY * first;
    for (int i = first; i <= n; i++, X += SX, Y += SY) {
      const int xi = X >> 16, yi = Y >> 16, fx = (X >> 8) & 255, fy = (Y >> 8) & 255;
      const int top = (a * (256 - fy)) >> 8, bot = (a * fy) >> 8;
      px(out, W, H, xi, yi, r, g, b, (top * (256 - fx)) >> 8);
      px(out, W, H, xi + 1, yi, r, g, b, (top * fx) >> 8);
      px(out, W, H, xi, yi + 1, r, g, b, (bot * (256 - fx)) >> 8);
      px(out, W, H, xi + 1, yi + 1, r, g, b, (bot * fx) >> 8);
    }
  }
  // the noise's lattice values (hash2's, with a multiply instead of a slow divide)
  static inline float lattice(int x, int y) {
    uint32_t v = ((uint32_t)x * 7919u + (uint32_t)y * 104729u) * 0x9E3779B1u;
    v ^= v >> 15; v *= 0x85EBCA77u; v ^= v >> 13;
    return (v & 0xFFFF) * (1.f / 65535.f);
  }
  // a flower: a small soft disc
  static void flower(RGB* out, int W, int H, float x, float y, float r, Col c, float a) {
    const int x0 = ifloor(x - r - 1), x1 = ifloor(x + r + 1) + 1, y0 = ifloor(y - r - 1), y1 = ifloor(y + r + 1) + 1;
    for (int yy = y0; yy <= y1; yy++)
      for (int xx = x0; xx <= x1; xx++) {
        const float dx = xx + 0.5f - x, dy = yy + 0.5f - y, d = sqrtf(dx * dx + dy * dy);
        const float k = clampf(r + 0.5f - d, 0.f, 1.f) * a;
        if (k > 0.f) px(out, W, H, xx, yy, (int)c.r, (int)c.g, (int)c.b, (int)(k * 256.f));
      }
  }
  // how far the gusts bend the grass here (value noise, as noise2, with fast floors)
  float bend(float x, float y, float wind) const {
    const float nx = x * 0.045f - gustX * 1.6f, ny = y * 0.06f + gustX * 0.4f;
    const int ix = ifloor(nx), iy = ifloor(ny);
    float u = nx - ix, v = ny - iy;
    u = u * u * (3.f - 2.f * u); v = v * v * (3.f - 2.f * v);
    const float a = lerpf(lattice(ix, iy), lattice(ix + 1, iy), u);
    const float c = lerpf(lattice(ix, iy + 1), lattice(ix + 1, iy + 1), u);
    float g = clampf((lerpf(a, c, v) - 0.35f) * 2.f, 0.f, 1.f);
    g = g * g * (3.f - 2.f * g);
    return wind * (0.25f + 0.9f * g);
  }
 public:
  ~Grass() { free(bl); }
  void release() override { free(bl); bl = nullptr; builtFor = -1; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; gustX = 0; swayPh = 0;
    free(bl);
    bl = (Blade*)malloc(sizeof(Blade) * MAXB);
    builtFor = -1;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    int want = (int)(p.amount * 20.f);
    if (want != builtFor && bl) { rng.s = 0x1234567u; build(p.amount); builtFor = want; }
    gustX += dt * (0.4f + 1.2f * p.amount2);
    swayPh = fmodf(swayPh + dt * 5.f, 6.2831853f);  // each blade's own small sway
  }
  void draw(RGB* out, const Params& p) override {
    if (!bl || builtFor < 0) return;
    const Pal& P = pal(p.palette);
    const uint32_t t0 = FX_NOW_US();
    for (int y = 0; y < H; y++) {  // ground showing between the blades: darker far away (almost all hidden)
      const RGB c = toRGB(mix(P.ground0, P.ground1, (float)y / H));
      RGB* row = out + y * W;
      for (int x = 0; x < W; x++) row[x] = c;
    }
    const uint32_t t1 = FX_NOW_US();
    fxProf[0] += t1 - t0;
    const float wind = 0.1f + 0.9f * p.amount2;
    for (int i = 0; i < nb; i++) {
      const Blade& b = bl[i];
      const float h = b.h;
      const float bd = bend(b.x, b.y, wind) + 0.12f * sinT(swayPh + b.ph) * wind;
      const float ang = clampf(bd, -1.3f, 1.3f) * 1.1f, a4 = ang * 0.4f;
      // tip leans downwind (to the right) and drops as it bends
      const float tx = b.x + sinT(ang) * h, ty = b.y - sinT(ang + 1.5707963f) * h;
      const float mx = b.x + sinT(a4) * h * 0.55f, my = b.y - sinT(a4 + 1.5707963f) * h * 0.55f;
      const float t = b.tint, lit = clampf(0.25f + bd * 0.6f, 0.f, 1.f);  // bent blades catch the light
      const Col base = mul(P.grass0, t), mid = mul(P.grass1, t);
      const Col tip = mix(mid, P.tip, lit);
      const Col c1 = mix(base, mid, 0.5f), c2 = mix(mid, tip, 0.6f);
      line(out, W, H, b.x, b.y, mx, my, (int)c1.r, (int)c1.g, (int)c1.b, LINE_A, 0);
      line(out, W, H, mx, my, tx, ty, (int)c2.r, (int)c2.g, (int)c2.b, LINE_A, 1);
      if (b.kind && p.flag) flower(out, W, H, tx, ty, b.frad, P.flower[b.kind - 1], 0.95f);
    }
    fxProf[1] += FX_NOW_US() - t1;
  }
};

}  // namespace fx

FX_REGISTER(grass, fx::effect<fx::Grass>("grass", "Grass")
    .group("nature", 50)
    .amount2(40)
    .flag(1)
    .card(R"card(cl:['Ground','Grass','Tips'],amt:'Density',amt2:'Wind',tog2:'Flowers',pals:[['Meadow','#3c9628','#b4d7f0'],['Wheat','#c8a032','#fad7a0'],['Twilight','#145050','#5a3c78'],['Frost','#96b9c8','#fad2c8'],['Spring','#6ec83c','#ffaac8'],['Autumn','#be6e1e','#ffc85a'],['Moonlit','#284664','#96bee6'],['Dry','#beaa5a','#f0e6aa']])card"));
