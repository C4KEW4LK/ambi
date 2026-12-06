#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Crystal growth
// Diffusion-limited aggregation: specks wander at random and stick where they touch the crystal,
// which grows into branching snowflakes, coral and frost. Amount = form,
// amount2 = stickiness (low = denser), flag = show the wandering specks.
class Crystal : public Effect {
  static const int NW = 48;
  uint16_t* g = nullptr;  // 0 = empty, else the tick it stuck at (+1)
  struct Wk { int16_t x, y; };
  Wk wk[NW];
  int form = 1, sel = -1, phase = 0, stuck = 0, topY = 0, cx = 0, cy = 0;
  float rMax = 1, phT = 0, tickF = 1, since = 0, stickAcc = 0;
  struct Pal { Col bg, old, young, glow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{1, 3, 10}, {30, 70, 170}, {200, 245, 255}, {150, 220, 255}},   // ice
        {{2, 4, 16}, {150, 30, 70}, {255, 170, 120}, {255, 120, 90}},    // coral
        {{6, 3, 0}, {120, 60, 0}, {255, 230, 140}, {255, 200, 80}},      // gold
        {{1, 6, 3}, {20, 90, 40}, {190, 255, 150}, {120, 255, 120}},     // moss
        {{3, 1, 8}, {90, 30, 150}, {240, 200, 255}, {200, 130, 255}},   // amethyst
        {{0, 4, 3}, {10, 100, 60}, {180, 255, 220}, {60, 255, 170}},    // emerald
        {{6, 0, 2}, {130, 10, 30}, {255, 170, 180}, {255, 60, 90}},     // ruby
        {{2, 2, 4}, {70, 75, 90}, {250, 250, 255}, {200, 210, 230}},    // silver
    };
    return P[i % NUM_PALETTES];
  }
  bool occ(int x, int y) const { return x >= 0 && y >= 0 && x < W && y < H && g[y * W + x]; }
  bool touching(int x, int y) const {
    for (int dy = -1; dy <= 1; dy++)
      for (int dx = -1; dx <= 1; dx++)
        if ((dx || dy) && occ(x + dx, y + dy)) return true;
    return false;
  }
  void stamp(int x, int y) {
    if (x < 0 || y < 0 || x >= W || y >= H || g[y * W + x]) return;
    g[y * W + x] = (uint16_t)tickF + 1;
    stuck++;
    if (y < topY) topY = y;
    float r = sqrtf((float)(x - cx) * (x - cx) + (float)(y - cy) * (y - cy));
    if (r > rMax) rMax = r;
  }
  void stick(int x, int y) {
    since = 0;
    if (form == 1) {  // snowflake: six-fold, mirrored
      float dx = x - cx, dy = y - cy;
      for (int k = 0; k < 6; k++) {
        float a = k * 1.0472f, c = cosf(a), s = sinf(a);
        stamp(cx + (int)lroundf(dx * c - dy * s), cy + (int)lroundf(dx * s + dy * c));
        stamp(cx + (int)lroundf(dx * c + dy * s), cy + (int)lroundf(dx * s - dy * c));
      }
    } else stamp(x, y);
  }
  void launch(Wk& w) {
    for (int tries = 0; tries < 20; tries++) {
      int x, y;
      if (form == 1) { float a = rng.f() * 6.2832f, r = rMax + 5.f; x = cx + (int)(cosf(a) * r); y = cy + (int)(sinf(a) * r); }
      else if (form == 2) { x = rng.next() % W; y = topY - 6 - (int)(rng.next() % 4); if (y < 0) y = 0; }
      else { x = rng.next() % W; y = rng.next() % H; }
      if (x < 0 || y < 0 || x >= W || y >= H) continue;
      if (occ(x, y) || touching(x, y)) continue;
      w.x = x; w.y = y; return;
    }
    w.x = W / 2; w.y = 0;
  }
  void start(int f) {
    form = f; phase = 0; phT = 0; stuck = 0; tickF = 1; since = 0; rMax = 1; topY = H;
    memset(g, 0, sizeof(uint16_t) * W * H);
    cx = W / 2; cy = H / 2;
    if (form == 1) stamp(cx, cy);
    else if (form == 2) for (int x = 0; x < W; x++) stamp(x, H - 1);
    else if (form == 3) {
      for (int x = 0; x < W; x++) { stamp(x, 0); stamp(x, H - 1); }
      for (int y = 0; y < H; y++) { stamp(0, y); stamp(W - 1, y); }
    } else for (int k = 0; k < 6; k++) stamp(W / 8 + rng.next() % (W * 3 / 4), H / 8 + rng.next() % (H * 3 / 4));
    topY = form == 2 ? H - 1 : 0;
    for (auto& w : wk) launch(w);
  }
  bool done() const {
    if (form == 1) return rMax > fminf(W, H) * 0.5f - 2.f;
    if (form == 2) return topY < 3;
    return stuck > W * H * 0.42f || since > 6.f;
  }
 public:
  ~Crystal() { free(g); }
  void release() override { free(g); g = nullptr; sel = -1; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; sel = -1;
    free(g);
    g = (uint16_t*)malloc(sizeof(uint16_t) * w * h);
  }
  bool atBreak() const override { return phase >= 1; }  // fully grown
  void step(float dt, const Params& p) override {
    T += dt;
    if (!g) return;
    int s = optIndex(p.amount, 4);
    if (s != sel) { sel = s; start(s + 1); }
    tickF = fminf(tickF + dt * 50.f, 65000.f);
    since += dt;
    phT += dt;
    if (phase == 1) { if (phT > 5.f) { phase = 2; phT = 0; } return; }
    if (phase == 2) { if (phT > 1.5f) start(sel + 1); return; }
    const float stickP = 0.12f + 0.88f * p.amount2;
    // growth rate: sticks per second, so each form takes about a minute at 1x
    const float perSec = form == 1 ? 9.f : (form == 2 ? 45.f : 70.f);
    stickAcc += dt * perSec;
    int budget = (int)stickAcc;
    stickAcc -= budget;
    if (budget > 8) budget = 8;
    int steps = 25000;
    while (budget > 0 && steps > 0) {
      for (int k = 0; k < NW && budget > 0 && steps > 0; k++) {
        Wk& w = wk[k];
        steps--;
        // far from a round crystal: jump closer in one go
        if (form == 1) {
          float dx = w.x - cx, dy = w.y - cy, d = sqrtf(dx * dx + dy * dy);
          if (d > rMax + 12.f) { launch(w); continue; }
          if (d > rMax + 4.f) {
            float a = rng.f() * 6.2832f, j = d - rMax - 3.f;
            w.x = (int16_t)(w.x + cosf(a) * j); w.y = (int16_t)(w.y + sinf(a) * j);
          }
        }
        uint32_t r = rng.next();
        int nx = w.x + ((r & 3) == 0) - ((r & 3) == 1), ny = w.y + ((r & 3) == 2) - ((r & 3) == 3);
        if (form == 2) { if (nx < 0) nx += W; if (nx >= W) nx -= W; if (ny < topY - 14) { launch(w); continue; } }
        if (nx < 0 || ny < 0 || nx >= W || ny >= H) { launch(w); continue; }
        if (occ(nx, ny)) continue;
        w.x = nx; w.y = ny;
        float sp = stickP;
        if (form == 1) {  // snowflake: sticks best along six arms, so it branches instead of filling in
          float c3 = cosf(3.f * atan2f((float)(ny - cy), (float)(nx - cx)));
          sp *= 0.08f + 0.92f * powf(c3 * c3, 3.f);
        }
        if (touching(nx, ny) && rng.f() < sp) { stick(nx, ny); budget--; launch(w); }
      }
    }
    if (done()) { phase = 1; phT = 0; }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg);
    if (!g) return;
    const float fade = phase == 2 ? 1.f - smoothstepf(0.f, 1.5f, phT) : 1.f;
    const float now = tickF;
    for (int i = 0; i < W * H; i++) {
      if (!g[i]) continue;
      float t = (g[i] - 1) / fmaxf(now, 1.f), age = (now - (g[i] - 1)) / 50.f;
      Col c = mix(P.old, P.young, powf(t, 2.f));
      c = add(c, mul(P.glow, 0.6f * expf(-age * 2.5f)));
      float a = clampf(age * 6.f, 0.f, 1.f) * fade;
      out[i] = toRGB(mix(P.bg, c, a));
    }
    if (p.flag && phase == 0)
      for (const auto& w : wk) blendPx(out, W, H, w.x, w.y, P.young, 0.35f);
  }
};

}  // namespace fx

FX_REGISTER(crystal, fx::effect<fx::Crystal>("crystal", "Crystal growth")
    .group("science", 60)
    .amount(0)
    .amount2(70)
    .cycleChoices(30)
    .card(R"card(tog2:'Show wandering specks',cl:['Background','Old growth','New growth'],amt:'Form',amtOpts:['Snowflake','Coral','Frost','Seeds'],amt2:'Stickiness',pals:[['Ice','#1e46aa','#c8f5ff'],['Coral','#961e46','#ffaa78'],['Gold','#783c00','#ffe68c'],['Moss','#145a28','#beff96'],['Amethyst','#5a1e96','#f0c8ff'],['Emerald','#0a643c','#b4ffdc'],['Ruby','#820a1e','#ffaab4'],['Silver','#464b5a','#fafaff']])card"));
