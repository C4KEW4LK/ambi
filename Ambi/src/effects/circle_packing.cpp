#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Circle packing
// Circles of all sizes stamped at random wherever they fit, each popping in, until there is no room
// left for even the smallest; the finished picture holds, fades, and it starts again. A distance map
// (how far each pixel is from the nearest circle, up to the largest radius) says how big a circle can
// go where. Amount = largest circle, amount2 = gap between circles, flag = outlines only.
class CirclePack : public Effect {
  struct Circ { float x, y, r, age; float tone; };
  static const int MAXC = 3000;
  Circ* c = nullptr;
  float* dist = nullptr;
  int nc = 0, phase = 0;  // 0 filling, 1 full (holding), 2 fading out
  float budget = 0, phT = 0, cap = 0;
  struct Pal { Col bg0, bg1, a, b, c; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{4, 4, 10}, {10, 10, 22}, {}, {}, {}, true},                                          // rainbow
        {{1, 6, 16}, {4, 16, 34}, {10, 60, 140}, {40, 150, 220}, {170, 235, 255}, false},      // ocean
        {{8, 2, 0}, {22, 6, 2}, {150, 30, 0}, {240, 120, 20}, {255, 220, 120}, false},         // ember
        {{30, 26, 34}, {44, 38, 50}, {255, 180, 200}, {255, 230, 170}, {180, 220, 255}, false}, // pastel
        {{2, 6, 2}, {6, 18, 8}, {30, 90, 40}, {110, 180, 60}, {220, 240, 140}, false},      // forest
        {{6, 2, 12}, {16, 6, 28}, {90, 30, 170}, {200, 80, 220}, {255, 190, 240}, false},   // violet
        {{10, 2, 8}, {24, 6, 16}, {200, 40, 90}, {255, 130, 60}, {255, 220, 130}, false},   // sunset
        {{4, 4, 6}, {12, 12, 16}, {70, 72, 80}, {160, 165, 175}, {245, 245, 250}, false},   // mono
    };
    return P[i % NUM_PALETTES];
  }
  void start() {
    nc = 0; phase = 0; phT = 0; budget = 0; cap = -1;  // dist is filled in on the first step (it needs the sizes)
  }
  void place(const Circ& k) {
    c[nc++] = k;
    const int r = (int)(k.r + cap) + 1;
    for (int y = (int)k.y - r; y <= (int)k.y + r; y++) {
      if (y < 0 || y >= H) continue;
      for (int x = (int)k.x - r; x <= (int)k.x + r; x++) {
        if (x < 0 || x >= W) continue;
        const float dx = x + 0.5f - k.x, dy = y + 0.5f - k.y, d = sqrtf(dx * dx + dy * dy) - k.r;
        float& m = dist[y * W + x];
        if (d < m) m = d;
      }
    }
  }
  // a new circle: somewhere with room for at least the smallest, as big as its (random) size allows
  bool addOne(float maxR, float gap) {
    const float minR = 0.8f, need = minR + gap;
    int at = -1;
    for (int t = 0; t < 40 && at < 0; t++) { const int k = (int)(rng.f() * W * H) % (W * H); if (dist[k] >= need) at = k; }
    if (at < 0) {  // few places left: pick one of them
      int cnt = 0;
      for (int k = 0; k < W * H; k++) cnt += dist[k] >= need;
      if (!cnt) return false;
      int pick = (int)(rng.f() * cnt) % cnt;
      for (int k = 0; k < W * H; k++) if (dist[k] >= need && pick-- == 0) { at = k; break; }
    }
    const float want = minR + (maxR - minR) * powf(rng.f(), 1.5f);
    const float r = fminf(want, dist[at] - gap);
    place({at % W + 0.5f, at / W + 0.5f, r, 0.f, rng.f()});
    return true;
  }
 public:
  ~CirclePack() { release(); }
  void release() override { free(c); free(dist); c = nullptr; dist = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    release();
    c = (Circ*)malloc(sizeof(Circ) * MAXC);
    dist = (float*)malloc(sizeof(float) * w * h);
    start();
  }
  bool atBreak() const override { return phase >= 1; }  // the picture is complete
  int customBase() const override { return 1; }  // custom colours recolour the Ocean palette (dark to bright)
  void step(float dt, const Params& p) override {
    T += dt;
    if (!c || !dist) return;
    const float maxR = 1.5f + clampf(p.amount, 0.f, 1.f) * fminf(W, H) * 0.42f, gap = clampf(p.amount2, 0.f, 1.f) * 3.f;
    if (cap < 0) { cap = maxR + gap + 1.f; for (int k = 0; k < W * H; k++) dist[k] = cap; }
    if (fabsf(maxR + gap + 1.f - cap) > 0.01f) { start(); return; }  // new sizes: start again
    for (int i = 0; i < nc; i++) c[i].age += dt;
    phT += dt;
    if (phase == 0) {
      // area a second: the screen fills in about half a minute at 1x, the small ones coming thick and fast
      budget += dt * W * H / 22.f;
      for (int n = 0; budget > 0 && n < 60; n++) {
        if (nc >= MAXC || !addOne(maxR, gap)) { phase = 1; phT = 0; break; }
        budget -= fminf(3.1416f * c[nc - 1].r * c[nc - 1].r, W * H / 70.f) + 2.f;  // (the big ones count for less, so it starts briskly)
      }
    } else if (phase == 1 && phT > 5.f) { phase = 2; phT = 0; }
    else if (phase == 2 && phT > 1.5f) start();
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int y = 0; y < H; y++) { const RGB b = toRGB(mix(P.bg0, P.bg1, (float)y / H)); for (int x = 0; x < W; x++) out[y * W + x] = b; }
    if (!c) return;
    const float fade = phase == 2 ? 1.f - smoothstepf(0.f, 1.5f, phT) : 1.f;
    for (int i = 0; i < nc; i++) {
      const Circ& k = c[i];
      // pops in: a quick grow with a little overshoot
      const float g = k.age >= 0.35f ? 1.f : 1.f + 0.15f * sinf(3.1416f * k.age / 0.35f) - (1.f - k.age / 0.35f) * (1.f - k.age / 0.35f);
      const float rr = fmaxf(0.3f, k.r * g);
      Col col = P.rainbow ? mix(hueCol(k.tone), {255, 255, 255}, 0.12f) : (k.tone < 0.5f ? mix(P.a, P.b, k.tone * 2.f) : mix(P.b, P.c, k.tone * 2.f - 1.f));
      const int r = (int)rr + 1;
      for (int y = (int)k.y - r; y <= (int)k.y + r; y++) {
        if (y < 0 || y >= H) continue;
        for (int x = (int)k.x - r; x <= (int)k.x + r; x++) {
          if (x < 0 || x >= W) continue;
          const float dx = x + 0.5f - k.x, dy = y + 0.5f - k.y, d = sqrtf(dx * dx + dy * dy);
          float a;
          Col cc = col;
          if (p.flag) a = clampf(1.f - fabsf(d - (rr - 0.6f)), 0.f, 1.f);  // outline
          else {
            a = clampf(rr - d + 0.5f, 0.f, 1.f);
            // a gentle dome, lit from the upper left
            const float u = rr > 1.5f ? (-(dx * 0.55f + dy * 0.8f)) / rr : 0.f;
            cc = mul(col, 0.78f + 0.3f * u + 0.12f * (1.f - d / rr));
          }
          if (a > 0) blendPx(out, W, H, x, y, cc, a * fade);
        }
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(circlepack, fx::effect<fx::CirclePack>("circlepack", "Circle packing")
    .smoothSmall()
    .group("maths", 80)
    .card(R"card(tog2:'Outlines only',cl:['Background','Circles','Bright circles'],amt:'Largest circle',amt2:'Gap between circles',pals:[['Rainbow','#ff3c3c','#3cc8ff'],['Ocean','#0a3c8c','#aaebff'],['Ember','#961e00','#ffdc78'],['Pastel','#ffb4c8','#b4dcff'],['Forest','#1e5a28','#dcf08c'],['Violet','#5a1eaa','#ffbef0'],['Sunset','#c8285a','#ffdc82'],['Mono','#46485a','#f5f5fa']])card"));
