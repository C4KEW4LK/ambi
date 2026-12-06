#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Game of Life
class Life : public Effect {
  int CELL = 2;  // cell size in pixels, 1..8 (amount slider)
  int cw = 0, ch = 0;
  uint8_t *a = nullptr, *b = nullptr;  // cell age (0 = dead)
  float *fade = nullptr;
  float acc = 0, rate = 10.f;
  int stale = 0, lastPop = -1, gens = 0;
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {
        {{120, 255, 160}, {60, 160, 255}, {200, 80, 255}},   // aqua to violet
        {{255, 240, 140}, {255, 140, 40}, {220, 40, 60}},    // ember
        {{255, 255, 255}, {150, 170, 255}, {60, 70, 160}},   // ice
        {{255, 120, 200}, {255, 200, 120}, {120, 255, 200}}, // candy
        {{220, 255, 120}, {80, 200, 60}, {20, 90, 40}},     // forest
        {{255, 220, 120}, {255, 90, 90}, {140, 30, 140}},   // sunset
        {{180, 255, 255}, {30, 170, 220}, {10, 50, 140}},   // ocean
        {{255, 255, 255}, {160, 160, 170}, {60, 60, 70}},   // mono
    };
    return P[i % NUM_PALETTES];
  }
  void seed(float density) {
    for (int i = 0; i < cw * ch; i++) a[i] = rng.f() < density ? 1 : 0;
    stale = 0; lastPop = -1; gens = 0;
  }
  void gen() {
    int pop = 0;
    for (int y = 0; y < ch; y++)
      for (int x = 0; x < cw; x++) {
        int n = 0;
        for (int dy = -1; dy <= 1; dy++)
          for (int dx = -1; dx <= 1; dx++) {
            if (!dx && !dy) continue;
            int xx = (x + dx + cw) % cw, yy = (y + dy + ch) % ch;
            n += a[yy * cw + xx] != 0;
          }
        uint8_t v = a[y * cw + x];
        uint8_t nv = v ? ((n == 2 || n == 3) ? (v < 250 ? v + 1 : v) : 0) : (n == 3 ? 1 : 0);
        b[y * cw + x] = nv;
        pop += nv != 0;
      }
    uint8_t* t = a; a = b; b = t;
    gens++;
    // reseed when the world has settled into stillness or simple blinkers
    if (lastPop >= 0 && abs(pop - lastPop) <= 2) stale++; else stale = 0;
    lastPop = pop;
    if (stale > 40 || pop < cw * ch / 25 || gens > 1500) seed(0.3f);
  }
 public:
  ~Life() { free(a); free(b); free(fade); }
  void release() override { free(a); free(b); free(fade); a = b = nullptr; fade = nullptr; }
  static int cellFor(float amount) { int c = 1 + (int)(clampf(amount, 0.f, 1.f) * 7.f + 0.5f); return c > 8 ? 8 : c; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; acc = 0;
    cw = (w + CELL - 1) / CELL; ch = (h + CELL - 1) / CELL;
    free(a); free(b); free(fade);
    a = (uint8_t*)calloc(cw * ch, 1); b = (uint8_t*)calloc(cw * ch, 1); fade = (float*)calloc(cw * ch, sizeof(float));
    seed(0.3f);
    memcpy(b, a, cw * ch);
  }
  void step(float dt, const Params& p) override {
    int want = cellFor(p.amount);
    if (want != CELL) { CELL = want; reset(W, H); }  // new cell size: new world
    T += dt;
    acc += dt;
    if (acc > 0.5f) acc = 0.5f;
    rate = 10.f;  // generations per second at 1x; the speed slider scales it
    // at most one generation per frame, so every generation is shown (very high speeds are
    // limited by the frame rate instead of skipping generations)
    if (acc > 1.f / rate) acc = 1.f / rate;
    if (acc >= 1.f / rate) { acc = 0; gen(); }
    for (int i = 0; i < cw * ch; i++) fade[i] = a[i] ? 1.f : fade[i] * expf(-dt * 4.f);
  }
  // colour of a live cell of this age
  static Col liveCol(const Col* P, uint8_t age) {
    float k = clampf(age / 40.f, 0.f, 1.f);
    return mul(k < 0.5f ? mix(P[0], P[1], k * 2.f) : mix(P[1], P[2], k * 2.f - 1.f), 0.9f);
  }
  // Smooth steps (amount2 switch): cross-fade from the previous generation (b) to the current
  // one (a) over each step, so dying cells fade out and new ones fade in.
  void draw(RGB* out, const Params& p) override {
    const Col* P = pal(p.palette);
    const bool smooth = p.amount2 >= 0.5f;
    const float t = smoothstepf(0.f, 1.f, clampf(acc * rate, 0.f, 1.f));
    const Col bg = {2, 2, 4};
    for (int cy = 0; cy < ch; cy++)
      for (int cx = 0; cx < cw; cx++) {
        int i = cy * cw + cx;
        uint8_t age = a[i];
        float f = fade[i];
        Col c = bg;
        if (smooth) {
          Col was = b[i] ? liveCol(P, b[i]) : bg, now = age ? liveCol(P, age) : bg;
          c = mix(was, now, t);
          age = (b[i] || age) ? 1 : 0;  // keep the cell's inner shading while it fades
        } else if (f > 0.01f) {
          float k = age ? clampf(age / 40.f, 0.f, 1.f) : 1.f;
          Col base = k < 0.5f ? mix(P[0], P[1], k * 2.f) : mix(P[1], P[2], k * 2.f - 1.f);
          c = mul(base, age ? 0.9f : 0.35f * f);
        }
        RGB rc = toRGB(c);
        for (int dy = 0; dy < CELL; dy++)
          for (int dx = 0; dx < CELL; dx++) {
            int x = cx * CELL + dx, y = cy * CELL + dy;
            // a darker corner pixel separates neighbouring cells (only when cells are big enough)
            if (x < W && y < H) out[y * W + x] = (CELL >= 2 && dx == CELL - 1 && dy == CELL - 1 && age) ? toRGB(mul(c, 0.7f)) : rc;
          }
      }
  }
};

}  // namespace fx

FX_REGISTER(life, fx::effect<fx::Life>("life", "Game of Life")
    .group("computers", 20)
    .amount(14)
    .amount2(100)
    .card(R"card(cl:['Background','Fading cells','Live cells'],amt:'Cell size',amtPx:1,tog:'Smooth steps',pals:[['Aqua','#78ffa0','#c850ff'],['Ember','#fff08c','#dc283c'],['Ice','#ffffff','#3c46a0'],['Candy','#ff78c8','#78ffc8'],['Forest','#dcff78','#145a28'],['Sunset','#ffdc78','#8c1e8c'],['Ocean','#b4ffff','#0a328c'],['Mono','#ffffff','#3c3c46']])card"));
