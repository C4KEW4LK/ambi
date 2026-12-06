#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Rain on glass
// amount = how much rain, amount2 = background brightness (100% = as bright as it was made)
class Rain : public Effect {
  struct Drop { float x, y, r, vy, stick, alive; };
  static const int MAXS = 260, MAXB = 12;
  Drop sd[MAXS];   // small static droplets
  Drop bd[MAXB];   // big sliding drops
  RGB* bg = nullptr;
  struct Pal { Col a, b, c, base; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{255, 150, 40}, {255, 60, 30}, {255, 220, 120}, {8, 6, 10}},   // city at night
        {{255, 40, 160}, {40, 220, 255}, {150, 60, 255}, {6, 4, 14}},   // neon
        {{40, 120, 255}, {40, 220, 200}, {200, 230, 255}, {2, 6, 14}},  // cool
        {{120, 220, 60}, {255, 200, 40}, {40, 160, 80}, {4, 8, 4}},     // forest
        {{255, 110, 60}, {230, 50, 120}, {255, 200, 90}, {8, 3, 8}},     // sunset
        {{200, 230, 255}, {120, 170, 255}, {240, 250, 255}, {2, 4, 10}}, // ice
        {{160, 80, 255}, {255, 100, 200}, {90, 60, 220}, {6, 2, 12}},    // violet
        {{255, 200, 80}, {255, 160, 40}, {255, 240, 180}, {6, 4, 2}},    // gold
    };
    return P[i % NUM_PALETTES];
  }
  int lastPal = -1;
  void makeBg(int pi) {
    const Pal& P = pal(pi);
    for (int i = 0; i < W * H; i++) bg[i] = toRGB(P.base);
    Rng r; r.s = 1234;
    for (int k = 0; k < 22; k++) {   // soft out-of-focus lights
      float cx = r.f() * W, cy = r.f() * H, rad = 4.f + r.f() * (H * 0.18f);
      Col c = k % 3 == 0 ? P.a : (k % 3 == 1 ? P.b : P.c);
      float a = 0.15f + r.f() * 0.3f;
      for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
          float dx = x - cx, dy = y - cy, d = sqrtf(dx * dx + dy * dy) / rad;
          if (d < 1.4f) {
            float k2 = clampf(1.f - d, 0.f, 1.f);
            RGB& o = bg[y * W + x];
            o = toRGB({o.r + c.r * a * k2, o.g + c.g * a * k2, o.b + c.b * a * k2});
          }
        }
    }
    lastPal = pi;
  }
  void newSmall(Drop& d) { d.x = rng.f() * W; d.y = rng.f() * H; d.r = 0.5f + rng.f() * 1.0f; d.alive = 1; }
  void newBig(Drop& d) {
    d.x = 3 + rng.f() * (W - 6); d.y = -4.f - rng.f() * H * 0.5f; d.r = 1.8f + rng.f() * 1.8f;
    d.vy = 0; d.stick = rng.f(); d.alive = 1;
  }
 public:
  ~Rain() { free(bg); }
  void release() override { free(bg); bg = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    free(bg); bg = (RGB*)malloc(sizeof(RGB) * w * h);
    lastPal = -1;
    for (auto& d : sd) { newSmall(d); d.alive = rng.f() < 0.5f; }
    for (auto& d : bd) newBig(d);
  }
  void step(float dt, const Params& p) override {
    T += dt;
    int nb = 3 + (int)(p.amount * (MAXB - 3));
    // condensation: new small droplets appear
    float rate = (20.f + 60.f * p.amount) * dt;
    while (rate > 0) {
      if (rng.f() < rate) {
        Drop& d = sd[rng.next() % MAXS];
        if (!d.alive) {
          newSmall(d);
          // landing on an existing droplet: the two join into one (area adds up, centre in between)
          for (auto& o : sd) {
            if (&o == &d || !o.alive) continue;
            float dx = o.x - d.x, dy = o.y - d.y, rr = o.r + d.r;
            if (dx * dx + dy * dy < rr * rr) {
              float a1 = o.r * o.r, a2 = d.r * d.r;
              o.x = (o.x * a1 + d.x * a2) / (a1 + a2); o.y = (o.y * a1 + d.y * a2) / (a1 + a2);
              o.r = fminf(1.8f, sqrtf(a1 + a2));
              d.alive = 0;
              break;
            }
          }
        }
      }
      rate -= 1.f;
    }
    for (int i = 0; i < nb; i++) {
      Drop& d = bd[i];
      // stick-slip: drops hesitate then run
      d.stick -= dt * (0.4f + d.r * 0.3f);
      if (d.stick < 0) { d.vy = H * (0.25f + rng.f() * 0.5f) * (d.r / 2.f); d.stick = 0.3f + rng.f() * 1.5f; }
      d.vy *= expf(-2.5f * dt);
      d.y += d.vy * dt;
      // gentle sideways wander while sliding (smooth, no jitter)
      d.x += (noise1(T * 0.7f + i * 13.7f) - 0.5f) * d.vy * dt * 0.35f;
      d.x = clampf(d.x, 1.f, W - 2.f);
      // absorb small droplets in the path (pulled slightly toward them), leave a trail behind
      for (auto& s : sd) {
        if (!s.alive) continue;
        float dx = s.x - d.x, dy = s.y - d.y;
        if (dx * dx + dy * dy < (d.r + s.r) * (d.r + s.r)) {
          float a1 = d.r * d.r, a2 = s.r * s.r * 0.5f;
          d.x += dx * a2 / (a1 + a2);
          s.alive = 0; d.r = fminf(4.2f, sqrtf(a1 + a2));
        }
      }
      // two big drops that touch merge into one: the lower one carries on, bigger and at least as fast
      for (int j = 0; j < nb; j++) {
        if (j == i) continue;
        Drop& o = bd[j];
        float dx = o.x - d.x, dy = o.y - d.y, rr = (o.r + d.r) * 0.85f;
        if (o.y < -o.r || d.y < -d.r || dx * dx + dy * dy > rr * rr) continue;
        Drop& keep = d.y >= o.y ? d : o;
        Drop& gone = d.y >= o.y ? o : d;
        float a1 = keep.r * keep.r, a2 = gone.r * gone.r;
        keep.x = (keep.x * a1 + gone.x * a2) / (a1 + a2);
        keep.r = fminf(4.6f, sqrtf(a1 + a2));
        keep.vy = fmaxf(keep.vy, gone.vy) + H * 0.15f;  // the extra weight gets it moving
        keep.stick = fminf(keep.stick, 0.2f);
        newBig(gone);
      }
      if (d.vy > 3.f && rng.f() < dt * 6.f) {
        Drop& s = sd[rng.next() % MAXS];
        s.x = d.x + (rng.f() - 0.5f); s.y = d.y - d.r - 1.f; s.r = 0.4f + rng.f() * 0.4f; s.alive = 1;
        d.r = fmaxf(1.5f, d.r - 0.03f);
      }
      if (d.y - d.r > H) newBig(d);
    }
  }
  void draw(RGB* out, const Params& p) override {
    if (lastPal != p.palette) makeBg(p.palette);
    // amount2 = background brightness; the drops still refract the full-brightness scene, so they
    // stay visible (and glow a little) even with the background turned right down
    const int bgk = (int)(clampf(p.amount2, 0.f, 1.f) * 256.f);
    if (bgk >= 256) memcpy(out, bg, sizeof(RGB) * W * H);
    else
      for (int i = 0; i < W * H; i++)
        out[i] = {(uint8_t)(bg[i].r * bgk >> 8), (uint8_t)(bg[i].g * bgk >> 8), (uint8_t)(bg[i].b * bgk >> 8)};
    int nb = 3 + (int)(p.amount * (MAXB - 3));
    auto drawDrop = [&](const Drop& d) {
      int x0 = (int)(d.x - d.r - 1), x1 = (int)(d.x + d.r + 1), y0 = (int)(d.y - d.r - 1), y1 = (int)(d.y + d.r + 1.5f);
      for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
          if (x < 0 || y < 0 || x >= W || y >= H) continue;
          float dx = x + 0.5f - d.x, dy = (y + 0.5f - d.y) * 0.85f, dd = sqrtf(dx * dx + dy * dy) / d.r;
          float cov = clampf((1.f - dd) * d.r + 0.5f, 0.f, 1.f);
          if (cov <= 0.f) continue;
          // refraction: a drop shows a flipped, brighter view of what's behind it
          int sx = (int)clampf(d.x - dx * 3.f, 0.f, W - 1.f), sy = (int)clampf(d.y - dy * 3.f - d.r * 2.f, 0.f, H - 1.f);
          RGB b = bg[sy * W + sx];
          Col c = {b.r * 1.9f + 14, b.g * 1.9f + 14, b.b * 1.9f + 18};
          if (dd > 0.6f && dy > 0) c = mul(c, 0.55f);  // dark lower rim
          blendPx(out, W, H, x, y, c, cov);
        }
      addPx(out, W, H, (int)(d.x - d.r * 0.4f), (int)(d.y - d.r * 0.4f), {255, 255, 255}, 0.35f * clampf(d.r - 0.5f, 0.f, 1.f));
    };
    for (auto& s : sd) if (s.alive) drawDrop(s);
    for (int i = 0; i < nb; i++) drawDrop(bd[i]);
  }
};

}  // namespace fx

FX_REGISTER(rain, fx::effect<fx::Rain>("rain", "Rain on a window")
    .group("water", 60)
    .amount2(100)
    .psram()
    .card(R"card(cl:['Shadows','City lights','Raindrops'],amt:'Rain',amt2:'Background brightness',pals:[['City','#ff9628','#ff3c1e'],['Neon','#ff28a0','#28dcff'],['Cool','#2878ff','#28dcc8'],['Forest','#78dc3c','#ffc828'],['Sunset','#ff6e3c','#e63278'],['Ice','#78aaff','#f0faff'],['Violet','#a050ff','#ff64c8'],['Gold','#ffa028','#fff0b4']])card"));
