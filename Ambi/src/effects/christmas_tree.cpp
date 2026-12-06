#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Christmas tree
// A fir tree in the snow at night, built like a real one: tiers of drooping branches all round the
// trunk, longer towards the bottom, the ones at the back darker, needles along each. Strings of small
// lights sit out on the branches and light up the needles round them in their own colour; a star
// glows on top. Amount = number of lights, amount2 = twinkle pattern, flag = falling snow (which also
// settles along the branches).
class XmasTree : public Effect {
  static const int MAXL = 90, MAXS = 70;
  struct Light { float x, y, ph, depth; uint8_t c; };
  struct Flake { float x, y, v, r; };
  Light L[MAXL];
  Flake S[MAXS];
  int nL = -1;
  RGB* base = nullptr;      // the tree, ground and sky, lit only by the night
  RGB* snowy = nullptr;     // the same with snow along the branches
  uint8_t* mask = nullptr;  // 255 = tree
  float tx = 0, ty0 = 0, ty1 = 0, hw = 0, ground = 0;
  struct Spot { float x, y, depth; };
  Spot spots[400];          // places on the branches a light can go
  int nSpots = 0;
  struct Pal { Col sky, needle, lights[5]; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{2, 3, 12}, {20, 64, 30}, {{255, 40, 30}, {255, 190, 40}, {40, 110, 255}, {40, 220, 70}, {255, 70, 190}}},       // multicolour
        {{2, 2, 8}, {20, 60, 30}, {{255, 200, 110}, {255, 185, 90}, {255, 215, 150}, {255, 195, 100}, {255, 210, 140}}},  // warm white
        {{4, 6, 16}, {18, 58, 48}, {{120, 190, 255}, {200, 235, 255}, {80, 140, 255}, {225, 245, 255}, {150, 205, 255}}}, // ice blue
        {{6, 2, 4}, {20, 60, 28}, {{255, 30, 25}, {255, 200, 100}, {255, 30, 25}, {255, 200, 100}, {255, 60, 35}}},      // red and gold
        {{2, 2, 10}, {18, 56, 40}, {{60, 110, 255}, {220, 230, 255}, {40, 80, 230}, {200, 215, 240}, {100, 150, 255}}},   // blue and silver
        {{6, 2, 4}, {20, 60, 30}, {{255, 30, 40}, {255, 240, 240}, {255, 30, 40}, {255, 240, 240}, {255, 90, 110}}},      // candy cane
        {{4, 3, 8}, {22, 60, 40}, {{255, 170, 200}, {170, 220, 255}, {200, 255, 190}, {255, 230, 160}, {220, 180, 255}}}, // pastel
        {{2, 3, 6}, {18, 58, 26}, {{60, 255, 90}, {255, 200, 60}, {120, 255, 120}, {255, 220, 110}, {40, 220, 70}}},      // green and gold
    };
    return P[i % NUM_PALETTES];
  }
  // custom colours: night sky, tree, and two colours the lights alternate between
  int customColours() const override { return 4; }
  static Pal use(const Params& p) {
    if (!p.direct) return pal(p.palette);
    const Col a = directCol(p, 2), c = directCol(p, 3);
    return {directCol(p, 0), directCol(p, 1), {a, c, a, c, mix(a, c, 0.5f)}};
  }
  void paletteColours(int i, uint8_t* rgb) const override {
    const Pal& P = pal(i);
    putCol(rgb, 0, P.sky); putCol(rgb, 1, P.needle); putCol(rgb, 2, P.lights[0]); putCol(rgb, 3, P.lights[1]);
  }
  void put(RGB* img, int x, int y, Col c, float a, bool tree) {
    if (x < 0 || y < 0 || x >= W || y >= H || a <= 0) return;
    blendPx(img, W, H, x, y, c, a);
    if (tree && a > 0.4f) mask[y * W + x] = 255;
  }
  void build(const Pal& P) {
    Rng r; r.s = 9876543u;
    // night sky with a few stars, snowy ground with soft drifts
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        Col c = mix(P.sky, mul(P.sky, 2.2f), (float)y / H);
        if (hash2(x, y) > 0.992f && y < ground - 4) c = add(c, mul({200, 210, 240}, 0.25f + 0.4f * hash2(y, x)));
        const float gy = ground + 1.2f * sinf(x * 0.09f) + 0.8f * sinf(x * 0.23f + 1.f);
        if (y >= gy) c = mix({120, 130, 160}, {60, 66, 90}, clampf((y - gy) / fmaxf(1.f, H - gy), 0.f, 1.f) * 0.8f + 0.1f * hash2(x, y));
        base[y * W + x] = toRGB(c);
        mask[y * W + x] = 0;
      }
    // trunk, mostly hidden by the lowest branches
    const float tw = fmaxf(1.5f, hw * 0.07f);
    for (int y = (int)(ty0 + (ty1 - ty0) * 0.5f); y < (int)ground + 2 && y < H; y++)
      for (int x = (int)(tx - tw); x <= (int)(tx + tw); x++)
        put(base, x, y, mul({60, 36, 20}, 0.7f + 0.3f * hash2(x, y) - 0.25f * fabsf(x - tx) / tw), 1.f, false);
    // branches, tier by tier; each tier's branches sorted back to front
    nSpots = 0;
    struct B { float th, len; };
    for (float y = ty0 + 1.f; y < ty1 - 1.f; y += 1.6f + r.f() * 1.2f) {
      const float t = (y - ty0) / (ty1 - ty0);
      const float R = hw * powf(t, 0.9f) + 1.5f;
      const int nb = 5 + (int)(t * 5.f);
      B br[12];
      for (int k = 0; k < nb; k++) br[k] = {r.f() * 6.2832f, R * (0.75f + 0.35f * r.f())};
      for (int i = 1; i < nb; i++) for (int j = i; j > 0 && cosf(br[j].th) < cosf(br[j - 1].th); j--) { B q = br[j]; br[j] = br[j - 1]; br[j - 1] = q; }
      for (int k = 0; k < nb; k++) {
        const float sn = sinf(br[k].th), depth = cosf(br[k].th);  // depth: 1 = facing us
        const float shade = 0.35f + 0.55f * (0.5f + 0.5f * depth) + 0.1f * (sn < 0 ? 1.f : 0.f);  // lit from the left a little
        const float len = br[k].len, reach = len * sn;
        const int steps = (int)(fabsf(reach) * 1.5f + len * 0.6f) + 3;
        for (int i = 0; i <= steps; i++) {
          const float s = (float)i / steps;
          // droops away from the trunk, the tip turning up a little
          const float x = tx + reach * s, yy = y + len * (0.22f * s + 0.18f * s * s - 0.12f * s * s * s) + (1.f - fabsf(depth)) * 0.5f * s;
          const float thick = 1.f - 0.6f * s;
          // the stem, then needles: short strokes angled down and out on both sides
          Col c = mul(P.needle, shade * (0.8f + 0.3f * r.f()));
          put(base, (int)x, (int)yy, mul(c, 0.8f), 1.f, true);
          const int nn = 2;
          for (int q = 0; q < nn; q++) {
            const float side = q ? 1.f : -1.f, nl = (1.2f + 1.6f * thick) * (0.6f + 0.5f * r.f());
            const float dx = (sn >= 0 ? 0.6f : -0.6f) * 0.7f + side * 0.25f, dy = side * 0.8f + 0.35f;
            for (float m = 0.6f; m <= nl; m += 0.7f) {
              const Col nc = mul(P.needle, shade * (0.75f + 0.5f * r.f()) * (side < 0 ? 1.15f : 0.85f));
              put(base, (int)(x + dx * m), (int)(yy + dy * m), nc, 0.9f, true);
            }
          }
          if (s > 0.45f && depth > -0.3f && nSpots < 400 && r.f() < 0.35f) spots[nSpots++] = {x + 0.5f, yy + 0.5f, depth};
        }
      }
    }
    // the snowy copy: snow lying on the upper side of the branches (tree pixels with sky or
    // a darker gap above them)
    memcpy(snowy, base, sizeof(RGB) * W * H);
    for (int y = 1; y < H; y++)
      for (int x = 0; x < W; x++)
        if (mask[y * W + x] && !mask[(y - 1) * W + x] && hash2(x * 3, y) > 0.35f)
          snowy[y * W + x] = toRGB(mix({210, 220, 240}, {150, 160, 190}, hash2(x, y * 7)));
  }
 public:
  ~XmasTree() { release(); }
  void release() override { free(base); base = snowy = nullptr; mask = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    tx = W * 0.5f;
    ty0 = H * 0.1f; ty1 = H * 0.86f; ground = H * 0.88f;
    hw = fminf(W * 0.44f, (ty1 - ty0) * 0.4f);
    if (!base) {
      base = (RGB*)malloc(sizeof(RGB) * W * H * 2 + W * H);
      if (!base) return;
      snowy = base + W * H; mask = (uint8_t*)(snowy + W * H);
    }
    nL = -1; built = -1;
    for (auto& f : S) f = {rng.f() * W, rng.f() * H, 3.f + 4.f * rng.f(), 0.4f + 0.5f * rng.f()};
  }
  uint32_t built = 0xffffffffu;  // colourKey of the colours the background was built in
  void step(float dt, const Params& p) override {
    T += dt;
    if (!base) return;
    if (built != colourKey(p)) { built = colourKey(p); build(use(p)); nL = -1; }
    const int want = 20 + (int)(p.amount * (MAXL - 20));
    if (want != nL) {
      nL = want < nSpots ? want : nSpots;
      Rng r; r.s = 1234567u;
      // spread the lights out: pick spots in order down the tree, skipping ahead at random
      for (int i = 0; i < nL; i++) {
        const int k = (int)((i + r.f() * 0.9f) * nSpots / nL);
        const Spot& s = spots[k < nSpots ? k : nSpots - 1];
        L[i] = {s.x, s.y, r.f() * 6.2832f, s.depth, (uint8_t)(r.next() % 5)};
      }
    }
    if (p.flag)
      for (auto& f : S) {
        f.y += f.v * dt; f.x += sinf(T * 0.7f + f.r * 9.f) * 1.5f * dt;
        if (f.y > H) { f.y = -1; f.x = rng.f() * W; }
      }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal P = use(p);
    if (!base) { for (int i = 0; i < W * H; i++) out[i] = toRGB(P.sky); return; }
    memcpy(out, p.flag ? snowy : base, sizeof(RGB) * W * H);
    const int mode = optIndex(p.amount2, 3);
    // each light: its brightness now, the needles round it lit in its colour, then the bulb
    for (int i = 0; i < nL; i++) {
      const Light& l = L[i];
      float b;
      if (mode == 0) b = 0.6f + 0.4f * sinf(T * 1.6f + l.ph);
      else if (mode == 1) b = 0.2f + 0.8f * powf(0.5f + 0.5f * sinf(T * 5.f - i * 0.6f), 3.f);
      else { const float n = noise1(T * 3.f + l.ph * 10.f); b = n > 0.75f ? 1.f : 0.4f + 0.3f * n; }
      b *= 0.55f + 0.45f * clampf(l.depth + 0.3f, 0.f, 1.f);  // lights round the back, partly hidden
      const Col c = P.lights[l.c];
      const int cx = (int)l.x, cy = (int)l.y;
      for (int y = cy - 4; y <= cy + 4; y++)
        for (int x = cx - 4; x <= cx + 4; x++) {
          if (x < 0 || y < 0 || x >= W || y >= H) continue;
          const float d2 = (x - l.x + 0.5f) * (x - l.x + 0.5f) + (y - l.y + 0.5f) * (y - l.y + 0.5f);
          const float g = expf(-d2 / 3.5f) * b * (mask[y * W + x] ? 0.7f : 0.25f);
          if (g < 0.02f) continue;
          RGB& o = out[y * W + x];
          o.r = (uint8_t)fminf(255.f, o.r + c.r * g); o.g = (uint8_t)fminf(255.f, o.g + c.g * g); o.b = (uint8_t)fminf(255.f, o.b + c.b * g);
        }
      blendPx(out, W, H, cx, cy, add(mul(c, b), mul({255, 255, 255}, 0.3f * b * b)), 1.f);
    }
    // a small star on top, glowing
    {
      const float sx = tx, sy = ty0 - 0.5f, r = fmaxf(2.f, hw * 0.1f), tw2 = 0.85f + 0.15f * sinf(T * 2.3f);
      for (int y = (int)(sy - r - 1); y <= (int)(sy + r + 1); y++)
        for (int x = (int)(sx - r - 1); x <= (int)(sx + r + 1); x++) {
          const float dx = x + 0.5f - sx, dy = y + 0.5f - sy, d = sqrtf(dx * dx + dy * dy), a = atan2f(dy, dx);
          const float rr = r * (0.45f + 0.55f * powf(fabsf(cosf(2.5f * (a + 1.5708f))), 4.f));
          const float v = clampf(rr - d + 0.5f, 0.f, 1.f);
          if (v > 0) blendPx(out, W, H, x, y, mul({255, 225, 140}, tw2), v);
        }
    }
    if (p.flag)
      for (const auto& f : S) dot(out, W, H, f.x, f.y, f.r, {230, 235, 255}, 0.8f, false);
  }
};

}  // namespace fx

FX_REGISTER(xmastree, fx::effect<fx::XmasTree>("xmastree", "Christmas tree")
    .group("nature", 30)
    .amount(60)
    .amount2(0)
    .flag(1)
    .psram()
    .card(R"card(tog2:'Falling snow',cc:['Night sky','Tree','Lights 1','Lights 2'],cl:['Night sky','Tree','Lights'],amt:'Lights',amt2:'Twinkle',amt2Opts:['Slow fade','Chase','Sparkle'],pals:[['Multicolour','#ff2818','#2878ff'],['Warm white','#ffbe5a','#ffe6aa'],['Ice blue','#78c8ff','#e6faff'],['Red and gold','#ff1e1e','#ffd778'],['Blue and silver','#3c6eff','#dce6ff'],['Candy cane','#ff1e28','#fff0f0'],['Pastel','#ffaac8','#aadcff'],['Green and gold','#3cff5a','#ffc83c']])card"));
