#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Sand art bottle
// Moving spouts pour coloured sand that builds up in layers; when the bottle is full the floor
// opens, the sand sinks away and it starts again.
class SandArt : public Effect {
  uint8_t* g = nullptr;  // 0 empty, else 1 + colour*4 + shade
  float acc = 0, colT = 0, drainT = 0;
  int colour = 0;
  bool draining = false;
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][5] = {
        {{230, 60, 40}, {250, 160, 30}, {250, 230, 120}, {60, 170, 200}, {120, 60, 170}},  // carnival
        {{200, 120, 60}, {240, 200, 150}, {150, 80, 40}, {220, 170, 110}, {110, 60, 30}},  // desert
        {{30, 90, 200}, {60, 200, 220}, {230, 240, 255}, {20, 50, 130}, {110, 160, 240}},  // ocean
        {{255, 120, 180}, {200, 160, 255}, {150, 230, 220}, {255, 220, 160}, {180, 240, 160}}, // pastel
        {{40, 90, 40}, {120, 170, 70}, {200, 210, 120}, {80, 60, 30}, {160, 190, 100}},     // forest
        {{220, 60, 70}, {250, 140, 60}, {255, 210, 110}, {150, 40, 100}, {90, 30, 80}},     // sunset
        {{40, 40, 45}, {110, 110, 115}, {200, 200, 205}, {250, 250, 250}, {150, 150, 155}}, // mono
        {{255, 0, 160}, {0, 220, 255}, {255, 240, 0}, {130, 0, 255}, {0, 255, 140}},        // neon
    };
    return P[i % NUM_PALETTES];
  }
  float spoutX(int k) const {
    float ph = k * 2.1f;
    return W * (0.5f + 0.42f * fsin(T * (0.11f + 0.05f * k) + ph) * (0.6f + 0.4f * fsin(T * 0.03f + k)));
  }
  void update(float rate) {
    motion.begin();
    bool ltr = rng.next() & 1;
    if (draining)
      for (int x = 0; x < W; x++) if (g[(H - 1) * W + x] && (rng.next() & 3) == 0) g[(H - 1) * W + x] = 0;
    for (int y = H - 2; y >= 0; y--)
      for (int i = 0; i < W; i++) {
        int x = ltr ? i : W - 1 - i;
        uint8_t v = g[y * W + x];
        if (!v) continue;
        if ((rng.next() & 15) == 0) continue;  // now and then a grain hesitates: no columns moving in lockstep
        if (!g[(y + 1) * W + x]) { g[(y + 1) * W + x] = v; g[y * W + x] = 0; motion.move(y * W + x, (y + 1) * W + x); continue; }
        int d = (rng.next() & 1) ? 1 : -1;
        for (int k = 0; k < 2; k++, d = -d) {
          int nx = x + d;
          if (nx < 0 || nx >= W) continue;
          if (!g[(y + 1) * W + nx]) { g[(y + 1) * W + nx] = v; g[y * W + x] = 0; motion.move(y * W + x, (y + 1) * W + nx); break; }
        }
      }
    if (!draining) {
      for (int k = 0; k < 2; k++) {
        if (rng.f() > rate) continue;
        int x = (int)clampf(spoutX(k) + (rng.f() - 0.5f) * 2.f, 0.f, W - 1.f);
        if (!g[x]) g[x] = 1 + ((colour + k * 2) % 5) * 4 + (rng.next() & 3);
      }
    }
  }
 public:
  GrainMotion motion;
  int palIdx = 0;
  ~SandArt() { free(g); motion.release(); }
  void release() override { free(g); g = nullptr; motion.release(); }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; acc = 0; colT = 0; colour = 0; draining = false;
    free(g); g = (uint8_t*)calloc(w * h, 1);
    motion.alloc(w * h);
  }
  void step(float dt, const Params& p) override {
    T += dt;
    colT += dt;
    if (colT > 6.f) { colT = 0; colour = (colour + 1) % 5; }
    acc += dt;
    float rate = 0.3f + 0.7f * p.amount;
    palIdx = p.palette;
    if (acc > 4.f / 30.f) acc = 4.f / 30.f;  // at most 4 steps per frame
    while (acc > 1.f / 30.f) {
      acc -= 1.f / 30.f;
      update(rate);
    }
    // full when sand has piled up near the top
    if (!draining) {
      int n = 0;
      for (int x = 0; x < W; x++) n += g[(H / 8) * W + x] != 0;
      if (n > W / 4) { draining = true; drainT = 0; }
    } else {
      int n = 0;
      for (int i = 0; i < W * H; i++) n += g[i] != 0;
      if (n == 0) { drainT += dt; if (drainT > 1.f) draining = false; }
    }
  }
  // amount2 >= 0.5: smooth steps (grains glide between cells)
  void draw(RGB* out, const Params& p) override {
    const bool smooth = p.amount2 >= 0.5f;
    render(out, p.palette, smooth ? motion.arrived : nullptr);
    if (smooth) {
      // grains that moved this step, drawn part way along their path
      const Col* P = pal(p.palette);
      motion.draw(out, W, H, g, clampf(acc * 30.f, 0.f, 1.f), [&](uint8_t v) {
        int ci = (v - 1) / 4, sh = (v - 1) & 3;
        return mul(P[ci % 5], 0.75f + 0.08f * sh);
      });
    }
  }
  void render(RGB* out, int palette, const uint8_t* hide) {
    const Col* P = pal(palette);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        uint8_t v = g[y * W + x];
        if (hide && hide[y * W + x]) v = 0;  // drawn separately, in motion
        Col c = {3, 3, 5};
        if (v) { int ci = (v - 1) / 4, sh = (v - 1) & 3; c = mul(P[ci % 5], 0.75f + 0.08f * sh); }
        out[y * W + x] = toRGB(c);
      }
    if (!draining)
      for (int k = 0; k < 2; k++) {  // spout markers along the top edge
        int x = (int)spoutX(k);
        addPx(out, W, H, x, 0, P[(colour + k * 2) % 5], 0.8f);
      }
  }
};

}  // namespace fx

FX_REGISTER(sandart, fx::effect<fx::SandArt>("sandart", "Sand art")
    .group("physics", 30)
    .amount2(100)
    .card(R"card(cl:['Background','Dark sand','Light sand'],amt:'Pour rate',tog:'Smooth steps',pals:[['Carnival','#e63c28','#3caac8'],['Desert','#c8783c','#f0c896'],['Ocean','#1e5ac8','#e6f0ff'],['Pastel','#ff78b4','#b4f0a0'],['Forest','#285a28','#c8d278'],['Sunset','#dc3c46','#ffd26e'],['Mono','#28282d','#fafafa'],['Neon','#ff00a0','#00dcff']])card"));
