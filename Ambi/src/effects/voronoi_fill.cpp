#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Voronoi growth (id voronoifill)
// Cell centres drop in one at a time; each new cell spreads out from its centre, taking the pixels now
// nearer to it than to their old centre, until the set number of cells is reached. Then it holds,
// fades, and starts again. Amount = how many cells, flag = show the centres, flag2 = borders only.
class VoronoiFill : public Effect {
  static const int MAXS = 300;
  struct Sd { float x, y, hue, t, rad, gotR; bool growing; };  // gotR: radius when it last claimed a pixel
  Sd* s = nullptr;
  uint16_t* own = nullptr;
  float* d2 = nullptr;
  int ns = 0, target = 0, phase = 0;  // 0 seeding, 1 full (holding), 2 fading out
  float acc = 0, phT = 0;
  struct Pal { Col a, b, c, edge; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {4, 4, 8}, true},                     // stained glass
        {{20, 60, 160}, {40, 170, 220}, {170, 240, 255}, {2, 6, 20}, false},    // ice
        {{120, 20, 0}, {230, 110, 10}, {255, 220, 120}, {20, 4, 0}, false},     // lava crust
        {{20, 70, 30}, {90, 170, 60}, {200, 240, 140}, {6, 16, 6}, false},      // leaf
        {{60, 20, 140}, {170, 70, 230}, {255, 190, 255}, {4, 0, 10}, false},    // violet
        {{150, 80, 30}, {220, 150, 70}, {250, 220, 160}, {20, 10, 4}, false},   // desert
        {{0, 60, 90}, {20, 170, 180}, {170, 255, 230}, {0, 8, 14}, false},      // ocean
        {{60, 60, 70}, {140, 140, 150}, {240, 240, 245}, {0, 0, 0}, false},     // mono
    };
    return P[i % NUM_PALETTES];
  }
  void start() {
    ns = 0; phase = 0; phT = 0; acc = 0.6f;
    if (own) for (int k = 0; k < W * H; k++) { own[k] = 0xffff; d2[k] = 1e9f; }
  }
  void grow(Sd& q, int idx, float dt) {  // spread a new cell outward: claim pixels in the next ring
    const float r0 = q.rad;
    q.rad += dt * 28.f;  // slow enough to watch each cell spread
    const float a2 = r0 * r0, b2 = q.rad * q.rad;
    const int r = (int)q.rad + 1;
    int got = 0;
    for (int y = (int)q.y - r; y <= (int)q.y + r; y++) {
      if (y < 0 || y >= H) continue;
      for (int x = (int)q.x - r; x <= (int)q.x + r; x++) {
        if (x < 0 || x >= W) continue;
        const float dx = x + 0.5f - q.x, dy = y + 0.5f - q.y, d = dx * dx + dy * dy;
        if (d < a2 || d > b2) continue;
        const int k = y * W + x;
        if (d < d2[k]) { d2[k] = d; own[k] = (uint16_t)idx; got++; }
      }
    }
    // a cell is convex round its centre: 2 px further out with nothing new and it has all it will get
    // (measured in pixels, not rings: a ring is only a frame's growth wide, a fraction of a pixel at
    // low speeds or high frame rates, and can fall between pixel centres)
    if (got) q.gotR = q.rad; else if (q.rad > 3.f && q.rad - q.gotR > 2.f) q.growing = false;
    if (q.rad > W + H) q.growing = false;
  }
 public:
  ~VoronoiFill() { release(); }
  void release() override { free(s); free(own); free(d2); s = nullptr; own = nullptr; d2 = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    release();
    s = (Sd*)malloc(sizeof(Sd) * MAXS);
    own = (uint16_t*)malloc(sizeof(uint16_t) * w * h);
    d2 = (float*)malloc(sizeof(float) * w * h);
    start();
  }
  bool atBreak() const override { return phase >= 1; }
  int customBase() const override { return 1; }  // custom colours recolour the Ice palette (dark to bright)
  void step(float dt, const Params& p) override {
    T += dt;
    if (!s || !own || !d2) return;
    target = 10 + (int)(clampf(p.amount, 0.f, 1.f) * (MAXS - 10) + 0.5f);
    for (int i = 0; i < ns; i++) { s[i].t += dt; if (s[i].growing) grow(s[i], i, dt); }
    phT += dt;
    if (phase == 0) {
      acc += dt * fmaxf(0.25f, target / 60.f);  // all of them in about a minute at 1x
      while (acc >= 1.f && ns < target) {
        acc -= 1.f;
        Sd& q = s[ns];
        q = {1.f + rng.f() * (W - 2), 1.f + rng.f() * (H - 2), rng.f(), 0.f, 0.f, 0.f, true};
        grow(q, ns, 0.f);
        ns++;
      }
      if (ns >= target) {
        bool busy = false;
        for (int i = 0; i < ns; i++) busy |= s[i].growing;
        if (!busy) { phase = 1; phT = 0; }
      }
      if (ns > target) { phase = 1; phT = 0; }  // fewer asked for: call this one done
    } else if (phase == 1 && phT > 5.f) { phase = 2; phT = 0; }
    else if (phase == 2 && phT > 1.2f) start();
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    const Col bg = P.rainbow ? Col{6, 6, 12} : mul(P.a, 0.12f);
    if (!own) { for (int i = 0; i < W * H; i++) out[i] = toRGB(bg); return; }
    const float fade = phase == 2 ? 1.f - smoothstepf(0.f, 1.2f, phT) : 1.f;
    const float meanR = sqrtf(W * H / (3.1416f * (ns > 0 ? ns : 1)));
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        const int k = y * W + x, o = own[k];
        Col c = bg;
        if (o != 0xffff) {
          const Sd& q = s[o];
          const bool edge = (x + 1 < W && own[k + 1] != o) || (y + 1 < H && own[k + W] != o);
          Col cell = P.rainbow ? mul(hueCol(q.hue), 0.85f) : (q.hue < 0.5f ? mix(P.a, P.b, q.hue * 2.f) : mix(P.b, P.c, q.hue * 2.f - 1.f));
          cell = mul(cell, 1.f - 0.35f * clampf(sqrtf(d2[k]) / (meanR * 1.4f), 0.f, 1.f));  // darker away from the centre
          if (q.t < 1.2f) cell = mix(cell, {255, 255, 255}, 0.35f * (1.f - q.t / 1.2f));  // a new cell flashes as it spreads
          if (p.flag2) c = edge ? mix(cell, {255, 255, 255}, 0.3f) : bg;
          else c = edge ? P.edge : cell;
        }
        out[k] = toRGB(mix(bg, c, fade));
      }
    if (p.flag)
      for (int i = 0; i < ns; i++) blendPx(out, W, H, (int)s[i].x, (int)s[i].y, {255, 255, 255}, 0.85f * fade);
  }
};

}  // namespace fx

FX_REGISTER(voronoifill, fx::effect<fx::VoronoiFill>("voronoifill", "Voronoi growth")
    .group("maths", 70)
    .card(R"card(tog2:'Show centres',tog3:'Borders only',cl:['Edges','Cells','Bright cells'],amt:'Cells',amtCount:[10,300],pals:[['Stained glass','#ff3c3c','#3c8cff'],['Ice','#1440a0','#aaf0ff'],['Lava crust','#e66e0a','#ffdc78'],['Leaf','#5aaa3c','#c8f08c'],['Violet','#aa46e6','#ffbeff'],['Desert','#dc9646','#fadca0'],['Ocean','#14aab4','#aaffe6'],['Mono','#8c8c96','#f0f0f5']])card"));
