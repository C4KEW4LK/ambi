#pragma GCC optimize("O2")
#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Moire
// Two patterns of fine lines laid over each other and moved slowly: where their lines fall in and out of
// step, large ghostly bands appear. Amount = pattern (rings, lines, spokes, grid), amount2 = line
// spacing, flag = colour layers (each pattern its own colour, adding where they cross; off: the patterns
// as dark sheets with clear lines, light showing only where both are clear).
class Moire : public Effect {
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {
        {{255, 255, 255}, {255, 255, 255}, {0, 0, 0}},    // black and white
        {{255, 40, 40}, {40, 120, 255}, {0, 0, 0}},       // red and blue
        {{255, 0, 200}, {0, 230, 255}, {10, 0, 20}},      // neon
        {{255, 140, 0}, {255, 230, 120}, {20, 5, 0}},     // amber
        {{40, 255, 120}, {40, 160, 255}, {0, 10, 10}},    // green and blue
        {{255, 80, 170}, {170, 80, 255}, {10, 0, 15}},    // pink and violet
        {{255, 210, 120}, {200, 220, 255}, {0, 0, 0}},    // gold and silver
        {{255, 60, 0}, {0, 200, 255}, {0, 0, 0}},         // orange and cyan
    };
    return P[i % NUM_PALETTES];
  }
  // a line pattern 0..1 from a stripe coordinate v (in periods): bright thin lines with soft edges
  static float lines(float v) {
    v -= floorf(v);
    const float d = fabsf(v - 0.5f);  // 0 on the line .. 0.5 between
    return clampf((0.22f - d) * 8.f, 0.f, 1.f);
  }
  // the same, averaged over w periods centred on v (a pixel's width across the lines): fine lines grey out
  // smoothly instead of flickering as they slide between pixels. From the running integral of lines().
  static float Hd(float d) {  // integral of lines() from the line's centre out to d (0..0.5)
    if (d <= 0.095f) return d;
    if (d >= 0.22f) return 0.1575f;
    return 0.095f + 8.f * (0.22f * (d - 0.095f) - 0.5f * (d * d - 0.009025f));
  }
  static float Fi(float v) {  // integral of lines() from 0 to v
    const float f = floorf(v), u = v - f;
    return f * 0.315f + (u <= 0.5f ? 0.1575f - Hd(0.5f - u) : 0.1575f + Hd(u - 0.5f));
  }
  static float linesAA(float v, float w) {
    if (w < 0.02f) return lines(v);
    return fminf(1.f, (Fi(v + 0.5f * w) - Fi(v - 0.5f * w)) / w);
  }
  // linesAA as a table, made once: 33 widths (0..2 periods) x 64 phases, 0..255
  static const int LW = 32, LP = 64;
  static const uint8_t* lut() {
    static uint8_t* L = nullptr;
    if (!L) {
      L = (uint8_t*)malloc((LW + 1) * (LP + 1));
      if (!L) return nullptr;
      for (int wi = 0; wi <= LW; wi++)
        for (int k = 0; k <= LP; k++) L[wi * (LP + 1) + k] = (uint8_t)(linesAA((float)k / LP, wi * (2.f / LW)) * 255.f + 0.5f);
    }
    return L;
  }
  // the line pattern at stripe coordinate v, averaged over w periods
  static inline float prof(const uint8_t* L, float v, float w) {
    const int wi = (int)(w * (LW * 0.5f) + 0.5f);
    if (wi > LW) return 0.315f;  // many lines in a pixel: their average
    v -= floorf(v);
    const float f = v * LP;
    const int k = (int)f;
    const uint8_t* r = L + wi * (LP + 1) + k;
    return (r[0] + (r[1] - r[0]) * (f - k)) * (1.f / 255.f);
  }

  // a pixel's samples: per layer (0, and 2; the grid's second set of lines 1 and 3) the stripe coordinate
  // at the pixel's centre, its gradient (periods a pixel) and the width a sample spans
  struct S {
    const uint8_t* L;
    int n, nl;
    bool avg, colour;
    float off[3], v[4], gx[4], gy[4], w[4];
    inline float layer(int j, float ox, float oy) const {
      float a = 0;
      for (int i = 0; i < nl; i++) {
        const int q = 2 * j + i;
        const float vv = v[q] + gx[q] * ox + gy[q] * oy;
        const float e = avg ? prof(L, vv, w[q]) : lines(vv);
        a = a + e - a * e;  // the union of the grid's two sets of lines
      }
      return a;
    }
    // averages: first pattern, second, the brighter of the two (colour layers), or where neither has a line
    void run(float& sA, float& sB, float& sM, float& sQ) const {
      sA = sB = sM = sQ = 0;
      for (int sy = 0; sy < n; sy++)
        for (int sx = 0; sx < n; sx++) {
          const float l0 = layer(0, off[sx], off[sy]), l1 = layer(1, off[sx], off[sy]);
          if (colour) { sA += l0; sB += l1; sM += fmaxf(l0, l1); }
          else sQ += (1.f - l0) * (1.f - l1);
        }
      const float inv = 1.f / (n * n);
      sA *= inv; sB *= inv; sM *= inv; sQ *= inv;
    }
  };

 public:
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override { W = w; H = h; T = 0; lut(); }
  void step(float dt, const Params&) override { T += dt; }
  void draw(RGB* out, const Params& p) override {
    const uint8_t* L = lut();
    const int pattern = optIndex(p.amount, 4);
    const float sc = 64.f / (W < H ? W : H);
    const float spacing = (2.5f + 6.f * p.amount2) / sc;  // pixels between lines
    const float isp = 1.f / spacing;
    Col C[3];
    for (int k = 0; k < 3; k++) C[k] = p.direct ? directCol(p, k) : pal(p.palette)[k];
    const bool colour = p.flag;
    const float t = T * 0.25f;
    // layer centres drift round the middle, in opposite directions
    const float m = (W < H ? W : H) * 0.22f;
    const float ax = W * 0.5f + fcos(t) * m * 1.3f, ay = H * 0.5f + fsin(t * 0.8f) * m;
    const float bx = W * 0.5f - fcos(t * 0.9f) * m * 1.3f, by = H * 0.5f - fsin(t * 0.7f) * m;
    // line directions turn slowly against each other
    const float th1 = t * 0.35f, th2 = -t * 0.3f + 0.15f;
    const float c1 = fcos(th1), s1 = fsin(th1), c2 = fcos(th2), s2 = fsin(th2);
    const int spokes = (int)(6.2832f * (W < H ? W : H) * 0.4f * isp);  // about the spacing apart mid-way out
    const float spk = spokes * 0.15915494f;
    // Each line is averaged over the width a pixel spans (from the table): fine lines grey out smoothly
    // instead of flickering as they slide between pixels. Measured against an 8 x 8 supersampled picture,
    // the frame-to-frame flicker of the error falls from 4..5 to 1..1.6 for next to no time on the board.
    // (n x n samples a pixel, stepped from the pixel's coordinates and their gradients, are better still:
    // 2 x 2 to 0.5..0.8, but take two to three times as long, too slow on the board.)
    const int variant = L ? 1 : 0;  // 0: plain samples (no table), 1: averaged; n > 1: n x n averaged
    const int n = variant <= 1 ? 1 : variant;
    const float iss = 1.f / n;
    const Col mid = mix(C[0], C[1], 0.5f);
    const bool grid = pattern == 3;
    const float wl = isp * iss;  // lines, rings, grid: the same width everywhere
    S smp;
    smp.L = L; smp.n = n; smp.avg = variant >= 1; smp.nl = grid ? 2 : 1; smp.colour = colour;
    for (int k = 0; k < n; k++) smp.off[k] = (k + 0.5f) * iss - 0.5f;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        const float px = x + 0.5f, py = y + 0.5f;
        float* v = smp.v; float* gx = smp.gx; float* gy = smp.gy; float* w = smp.w;
        switch (pattern) {
          case 0: {  // rings round two moving centres
            const float dx1 = px - ax, dy1 = py - ay, dx2 = px - bx, dy2 = py - by;
            const float r1 = sqrtf(dx1 * dx1 + dy1 * dy1) + 1e-3f, r2 = sqrtf(dx2 * dx2 + dy2 * dy2) + 1e-3f;
            const float k1 = isp / r1, k2 = isp / r2;
            v[0] = r1 * isp; gx[0] = dx1 * k1; gy[0] = dy1 * k1; w[0] = wl;
            v[2] = r2 * isp; gx[2] = dx2 * k2; gy[2] = dy2 * k2; w[2] = wl;
            break;
          }
          case 1:  // straight lines at slowly changing angles
            v[0] = (px * c1 + py * s1) * isp; gx[0] = c1 * isp; gy[0] = s1 * isp; w[0] = wl;
            v[2] = (px * c2 + py * s2) * isp + t; gx[2] = c2 * isp; gy[2] = s2 * isp; w[2] = wl;
            break;
          case 2: {  // spokes from two moving centres
            const float dx1 = px - ax, dy1 = py - ay, dx2 = px - bx, dy2 = py - by;
            const float d1 = dx1 * dx1 + dy1 * dy1 + 0.25f, d2 = dx2 * dx2 + dy2 * dy2 + 0.25f;
            const float q1 = spk / d1, q2 = spk / d2;
            v[0] = fastAtan2(dy1, dx1) * spk; gx[0] = -dy1 * q1; gy[0] = dx1 * q1;
            v[2] = fastAtan2(dy2, dx2) * spk; gx[2] = -dy2 * q2; gy[2] = dx2 * q2;
            if (smp.avg) { w[0] = spk * iss / sqrtf(d1); w[2] = spk * iss / sqrtf(d2); }
            break;
          }
          default: {  // square grids, turned against each other
            const float X = px - W * 0.5f, Y = py - H * 0.5f;
            v[0] = (X * c1 + Y * s1) * isp; gx[0] = c1 * isp; gy[0] = s1 * isp;
            v[1] = (-X * s1 + Y * c1) * isp; gx[1] = -s1 * isp; gy[1] = c1 * isp;
            v[2] = (X * c2 + Y * s2) * isp; gx[2] = c2 * isp; gy[2] = s2 * isp;
            v[3] = (-X * s2 + Y * c2) * isp; gx[3] = -s2 * isp; gy[3] = c2 * isp;
            w[0] = w[1] = w[2] = w[3] = wl;
            break;
          }
        }
        float sA, sB, sM, sQ;
        smp.run(sA, sB, sM, sQ);
        Col c;
        if (colour) c = add(add(mul(C[2], 1.f - sM), mul(C[0], sA * 0.8f)), mul(C[1], sB * 0.8f));
        else c = mix(C[2], mid, sQ);  // light where neither has a line
        out[y * W + x] = toRGB(c);
      }
  }
};

}  // namespace fx

FX_REGISTER(moire, fx::effect<fx::Moire>("moire", "Moire")
    .group("maths", 106)
    .amount(0)
    .amount2(20)
    .card(R"card(tog2:'Colour layers',cc:['First pattern','Second pattern','Background'],cl:['First pattern','Second pattern','Background'],amt:'Pattern',amtOpts:['Rings','Lines','Spokes','Grid'],amt2:'Line spacing',pals:[['Black and white','#000000','#ffffff'],['Red and blue','#ff2828','#2878ff'],['Neon','#ff00c8','#00e6ff'],['Amber','#ff8c00','#ffe678'],['Green and blue','#28ff78','#28a0ff'],['Pink and violet','#ff50aa','#aa50ff'],['Gold and silver','#ffd278','#c8dcff'],['Orange and cyan','#ff3c00','#00c8ff']])card"));
