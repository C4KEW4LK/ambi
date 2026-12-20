#include "../fx.h"

namespace fx {

// The plate's modes, for a W x H plate with free edges, driven from its centre (a vibrator underneath,
// as in most demonstrations). Within the usual cosine approximation a mode is
// cos(m pi x / W) cos(n pi y / H), x and y from a corner, which leaves every edge flat (free), and its
// frequency goes as (m/W)^2 + (n/H)^2. A centre drive only excites modes whose centre moves: m and n
// even, so every figure is symmetric about both centre lines. Two modes this close in frequency couple
// into their sum or difference (on a square plate the classic (m,n) +/- (n,m) figures), keeping the
// combination whose centre moves. The plate steps through them from low to high frequency.
namespace chladni {
const int NM = 16;
struct Mode { int8_t m1, n1, m2, n2, s; };  // s = 0: a single mode; else m1,n1 + s * m2,n2
inline int buildModes(int W, int H, Mode* out) {
  const float iw = 1.f / W, ih = 1.f / H;
  auto q = [&](int m, int n) { return m * m * iw * iw + n * n * ih * ih; };
  auto cen = [](int m, int n) { return ((m / 2 + n / 2) & 1) ? -1 : 1; };  // cos(m pi/2) cos(n pi/2), m, n even
  // the even modes whose lines are at least 6 px apart, in order of frequency
  int8_t mm[64], nn[64]; int k = 0;
  for (int m = 0; m <= W / 6; m += 2)
    for (int n = 0; n <= H / 6; n += 2)
      if ((m || n) && k < 64) { mm[k] = m; nn[k] = n; k++; }
  for (int i = 1; i < k; i++)
    for (int j = i; j > 0 && q(mm[j], nn[j]) < q(mm[j - 1], nn[j - 1]); j--) {
      int8_t t = mm[j]; mm[j] = mm[j - 1]; mm[j - 1] = t; t = nn[j]; nn[j] = nn[j - 1]; nn[j - 1] = t;
    }
  Mode all[64]; int na = 0;
  for (int i = 0; i < k;) {
    if (i + 1 < k && q(mm[i + 1], nn[i + 1]) - q(mm[i], nn[i]) <= 0.12f * q(mm[i + 1], nn[i + 1])) {
      for (int sg = 1; sg >= -1; sg -= 2)  // the combination whose centre moves (or both, if both do)
        if (cen(mm[i], nn[i]) + sg * cen(mm[i + 1], nn[i + 1]) != 0 && na < 64)
          all[na++] = {mm[i], nn[i], mm[i + 1], nn[i + 1], (int8_t)sg};
      i += 2;
    } else {
      if (mm[i] && nn[i] && na < 64) all[na++] = {mm[i], nn[i], 0, 0, 0};  // a lone mode: a grid, if not just stripes
      i++;
    }
  }
  if (na <= NM) { for (int i = 0; i < na; i++) out[i] = all[i]; return na; }
  for (int i = 0; i < NM; i++) out[i] = all[(i * (na - 1) + (NM - 1) / 2) / (NM - 1)];  // spread over the range
  return NM;
}
struct Pal { Col plate, edge, sand, glow; };
inline const Pal& pal(int i) {
  static const Pal P[Effect::NUM_PALETTES] = {
      {{46, 30, 14}, {14, 8, 3}, {245, 228, 190}, {255, 140, 40}},    // brass
      {{30, 34, 42}, {8, 10, 14}, {235, 240, 255}, {80, 160, 255}},   // steel
      {{6, 5, 4}, {0, 0, 0}, {255, 200, 90}, {255, 120, 30}},         // black and gold
      {{4, 10, 30}, {1, 3, 10}, {120, 240, 255}, {200, 80, 255}},     // blueprint
      {{50, 20, 12}, {14, 5, 3}, {255, 220, 190}, {255, 100, 60}},    // copper
      {{4, 30, 20}, {1, 10, 6}, {220, 255, 230}, {60, 255, 150}},     // emerald
      {{24, 8, 40}, {8, 2, 14}, {255, 220, 255}, {220, 90, 255}},     // violet
      {{20, 22, 24}, {6, 6, 8}, {255, 255, 255}, {200, 200, 210}},    // chalk
  };
  return P[i % Effect::NUM_PALETTES];
}
// the plate's shape in one mode, peak 1
inline void pattern(const Mode& md, float* f, int W, int H) {
  const float kx = 3.14159265f / W, ky = 3.14159265f / H, w2 = md.s ? 0.5f : 1.f;
  for (int y = 0; y < H; y++) {
    const float yc = y + 0.5f, c1 = cosf(md.n1 * ky * yc) * w2, c2 = cosf(md.n2 * ky * yc) * w2 * md.s;
    for (int x = 0; x < W; x++) {
      const float xc = x + 0.5f;
      f[y * W + x] = cosf(md.m1 * kx * xc) * c1 + (md.s ? cosf(md.m2 * kx * xc) * c2 : 0.f);
    }
  }
}
// "Time per pattern" choices, in real seconds: the speed slider changes how fast things move, not this
const float SECS[8] = {10, 15, 30, 45, 60, 90, 120, 180};
inline float holdSecs(const Params& p) { return SECS[optIndex(p.amount2, 8)]; }
// the plate's brushed metal, darker toward its edges
inline Col plateAt(const Pal& P, int x, int y, int W, int H) {
  const float S = fminf(W, H);
  float ex = fminf(x + 0.5f, W - x - 0.5f) / S, ey = fminf(y + 0.5f, H - y - 0.5f) / S;
  Col c = mix(P.edge, P.plate, smoothstepf(0.f, 0.18f, fminf(ex, ey)));
  return mul(c, 0.9f + 0.2f * hash1(y * 131 + (x >> 3)));
}
}  // namespace chladni

// ---------------------------------------------------------------- Chladni plates
// Sand on a vibrating metal plate: grains are bounced off wherever the plate moves and come to rest
// on the still (nodal) lines, drawing the plate's pattern. The plate steps through its frequencies,
// so the sand keeps scattering and gathering into new figures. Amount = sand, amount2 = how long each
// pattern lasts, flag = show where the plate is vibrating, flag2 = smooth lines: no grains, the still
// lines drawn directly as glowing lines that bend, split and rejoin into each new figure.
class Chladni : public Effect {
  static const int MAXG = 6000;
  chladni::Mode modes[chladni::NM];
  int nm = 1;
  struct Gr { float x, y; };
  Gr* gr = nullptr;
  float* mem = nullptr;
  float *fo = nullptr, *fn = nullptr, *fa = nullptr;  // old pattern, new pattern, the plate now
  uint16_t* cnt = nullptr;                             // drawing scratch: grains per pixel
  int n = 0, mode = -1;
  float holdT = 0, blend = 1.f;
  float amp(float x, float y) const {  // bilinear, so the sand lines come out smooth
    x = clampf(x - 0.5f, 0.f, W - 1.001f); y = clampf(y - 0.5f, 0.f, H - 1.001f);
    int ix = (int)x, iy = (int)y; float fx = x - ix, fy = y - iy;
    const float* a = fa + iy * W + ix;
    return fabsf(lerpf(lerpf(a[0], a[1], fx), lerpf(a[W], a[W + 1], fx), fy));
  }
  // smooth lines: drawn straight from the plate's shape, no grains; amount (sand) = how thick
  void drawLines(RGB* out, const Params& p, const chladni::Pal& P) {
    const float w = 0.6f + 2.f * clampf(p.amount, 0.f, 1.f);  // half thickness, pixels
    const float halo = 1.f / (2.5f + 1.5f * w);
    const float shimmer = 0.75f + 0.25f * fsin(T * 50.f);
    for (int y = 0; y < H; y++) {
      const float* r = fa + y * W;
      const float* up = fa + (y > 0 ? y - 1 : y) * W;
      const float* dn = fa + (y < H - 1 ? y + 1 : y) * W;
      const float sy = (y > 0 && y < H - 1) ? 0.5f : 1.f;
      for (int x = 0; x < W; x++) {
        const int o = y * W + x;
        const int xl = x > 0 ? x - 1 : x, xr = x < W - 1 ? x + 1 : x;
        const float gx = (r[xr] - r[xl]) * ((xr - xl) == 2 ? 0.5f : 1.f), gy = (dn[x] - up[x]) * sy;
        // distance to the nearest still line, in pixels: |f| / |grad f| (one Newton-refined rsqrt, no divide)
        const float a = fabsf(r[x]);
        const float ig = fastRsqrt(gx * gx + gy * gy + 1e-7f), d = a * ig;
        Col c = chladni::plateAt(P, x, y, W, H);
        if (p.flag) c = add(c, mul(P.glow, 0.22f * a * a * shimmer));
        float v = clampf(w + 0.5f - d, 0.f, 1.f);                 // the line, anti-aliased
        float g = clampf(1.f - (d - w) * halo, 0.f, 1.f);          // its soft glow
        float k = fmaxf(v, 0.3f * g * g);
        // a still line lying along the plate's edge isn't drawn (a real plate's edges are free; the sand
        // version can't show one either): fade lines that run parallel to an edge within 2 px of it
        const float ey = fminf(y + 0.5f, H - y - 0.5f), ex = fminf(x + 0.5f, W - x - 0.5f);
        if (ey < 2.5f) { float al = gy * ig; k *= 1.f - al * al * (1.f - smoothstepf(0.5f, 2.5f, ey)); }
        if (ex < 2.5f) { float al = gx * ig; k *= 1.f - al * al * (1.f - smoothstepf(0.5f, 2.5f, ex)); }
        if (k > 0.f) c = mix(c, P.sand, fminf(1.f, k));
        out[o] = toRGB(c);
      }
    }
  }
 public:
  ~Chladni() { free(gr); free(mem); }
  void release() override { free(gr); free(mem); gr = nullptr; mem = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; mode = -1;
    free(gr); free(mem);
    gr = (Gr*)malloc(sizeof(Gr) * MAXG);
    mem = (float*)malloc(sizeof(float) * 3 * w * h + sizeof(uint16_t) * w * h);
    if (!gr || !mem) return;
    fo = mem; fn = fo + w * h; fa = fn + w * h; cnt = (uint16_t*)(fa + w * h);
    for (int i = 0; i < MAXG; i++) gr[i] = {rng.f() * w, rng.f() * h};
    nm = chladni::buildModes(w, h, modes);
    if (nm < 1) { nm = 1; modes[0] = {2, 2, 0, 0, 0}; }
    mode = 0; chladni::pattern(modes[0], fn, w, h); memcpy(fa, fn, sizeof(float) * w * h); memcpy(fo, fn, sizeof(float) * w * h);
    holdT = 0; blend = 1.f;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!gr || !mem) return;
    n = 800 + (int)(p.amount * (MAXG - 800));
    // next frequency: the plate's pattern slides from the old one into the new one.
    // amount2 picks the time per pattern, in real seconds whatever the speed.
    holdT += p.realDt;
    const float hold = chladni::holdSecs(p);
    if (holdT > hold) {
      holdT = 0;
      memcpy(fo, fa, sizeof(float) * W * H);
      mode = (mode + 1) % nm;
      chladni::pattern(modes[mode], fn, W, H);
      blend = 0;
    }
    if (blend < 1.f) {
      // sand: 1.5 s of effect time, at most a third of the time per pattern; smooth lines morph slower
      // (2.5 s, at most half), since the morph is what they show
      const float m = p.flag2 ? 2.5f : 1.5f, cap = p.flag2 ? 0.5f : 0.33f;
      blend = fminf(1.f, blend + fmaxf(dt / m, p.realDt / (cap * hold)));
      float e = smoothstepf(0.f, 1.f, blend);
      for (int i = 0; i < W * H; i++) fa[i] = lerpf(fo[i], fn[i], e);
    }
    if (p.flag2) return;  // smooth lines: no grains to move
    // grains hop about where the plate moves and drift toward the still lines
    const float J = 2.4f * fminf(3.f, dt / 0.0083f), D = 1.2f * fminf(3.f, dt / 0.0083f);
    for (int i = 0; i < n; i++) {
      Gr& g = gr[i];
      float a = amp(g.x, g.y);
      // a little jiggle even on a still line spreads the sand evenly along it
      float r = (a + 0.04f) * J;
      g.x += (rng.f() - 0.5f) * 2.f * r; g.y += (rng.f() - 0.5f) * 2.f * r;
      // drift downhill toward the line (but not along it once there, or it would gather in clumps)
      float gx = amp(g.x + 1.f, g.y) - amp(g.x - 1.f, g.y), gy = amp(g.x, g.y + 1.f) - amp(g.x, g.y - 1.f);
      float dk = D * smoothstepf(0.f, 0.06f, a) + D * 0.35f;
      g.x -= gx * dk; g.y -= gy * dk;
      if (g.x < 0) g.x = -g.x;
      if (g.y < 0) g.y = -g.y;
      if (g.x >= W) g.x = 2.f * W - g.x - 0.01f;
      if (g.y >= H) g.y = 2.f * H - g.y - 0.01f;
      g.x = clampf(g.x, 0.f, W - 0.01f); g.y = clampf(g.y, 0.f, H - 0.01f);
    }
  }
  void draw(RGB* out, const Params& p) override {
    const chladni::Pal& P = chladni::pal(p.palette);
    if (!gr || !mem) { for (int i = 0; i < W * H; i++) out[i] = toRGB(P.plate); return; }
    if (p.flag2) { drawLines(out, p, P); return; }
    memset(cnt, 0, sizeof(uint16_t) * W * H);
    for (int i = 0; i < n; i++) cnt[(int)gr[i].y * W + (int)gr[i].x]++;
    const float shimmer = 0.75f + 0.25f * fsin(T * 50.f);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        int o = y * W + x;
        Col c = chladni::plateAt(P, x, y, W, H);
        if (p.flag) { float a = fa[o]; c = add(c, mul(P.glow, 0.22f * a * a * shimmer)); }
        if (cnt[o]) c = mix(c, P.sand, 1.f - expf(-0.55f * cnt[o]));
        out[o] = toRGB(c);
      }
  }
};


}  // namespace fx

FX_REGISTER(chladni, fx::effect<fx::Chladni>("chladni", "Chladni plate")
    .smoothSmall()
    .group("science", 30)
    .card(R"card(tog2:'Show vibration',tog3:'Smooth lines',cl:['Plate','Plate edge','Sand'],amt:'Sand',amt2:'Time per pattern',amt2Opts:['10 s','15 s','30 s','45 s','1 min','1 min 30 s','2 min','3 min'],pals:[['Brass','#2e1e0e','#f5e4be'],['Steel','#1e222a','#ebf0ff'],['Black and gold','#060504','#ffc85a'],['Blueprint','#040a1e','#78f0ff'],['Copper','#32140c','#ffdcbe'],['Emerald','#041e14','#dcffe6'],['Violet','#180828','#ffdcff'],['Chalk','#141618','#ffffff']])card"));

