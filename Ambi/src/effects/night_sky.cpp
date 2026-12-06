#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Night sky
class NightSky : public Effect {
  // Stars are fixed and only twinkle. Optionally the whole sky turns slowly about a celestial
  // pole (amount2), like a time-lapse; the star field covers the full circle so no gaps appear.
  struct Star { float r, a, b, tw, warm; };
  Star* st = nullptr;
  int ns = 0;
  float px = 0, py = 0, ang = 0;  // pole and current rotation
  struct Meteor { float x, y, vx, vy, life; bool on; } met;
  struct Pal { Col top, bottom, band, horizon; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 1, 6}, {4, 12, 32}, {40, 50, 80}, {10, 20, 50}},     // deep blue
        {{2, 0, 8}, {16, 6, 34}, {60, 40, 90}, {40, 10, 50}},     // purple
        {{0, 3, 6}, {0, 18, 26}, {30, 60, 70}, {0, 30, 40}},      // teal
        {{1, 1, 8}, {20, 10, 40}, {60, 45, 70}, {90, 30, 20}},    // dusk glow
        {{0, 2, 2}, {2, 16, 10}, {30, 60, 45}, {10, 40, 20}},     // forest
        {{2, 0, 2}, {24, 4, 8}, {70, 30, 50}, {120, 30, 10}},     // red dusk
        {{0, 0, 0}, {2, 2, 6}, {30, 30, 40}, {6, 6, 12}},         // pitch black
        {{1, 1, 6}, {20, 16, 30}, {50, 45, 70}, {110, 70, 30}},   // town glow
    };
    return P[i % NUM_PALETTES];
  }
  static const int DENSITY_MAX = 420;  // stars per 128x64 panel at full density
  // brightness splatted over the 4 nearest pixels so slow rotation glides instead of jumping
  void splat(RGB* out, float x, float y, Col c, float a) {
    float fx = x - 0.5f, fy = y - 0.5f;
    int x0 = (int)floorf(fx), y0 = (int)floorf(fy);
    float tx = fx - x0, ty = fy - y0;
    float w[4] = {(1 - tx) * (1 - ty), tx * (1 - ty), (1 - tx) * ty, tx * ty};
    float m = fmaxf(fmaxf(w[0], w[1]), fmaxf(w[2], w[3]));
    float k = a / m;  // keep the brightest pixel at full strength so moving stars don't dim
    addPx(out, W, H, x0, y0, c, k * w[0] * w[0] / m);
    addPx(out, W, H, x0 + 1, y0, c, k * w[1] * w[1] / m);
    addPx(out, W, H, x0, y0 + 1, c, k * w[2] * w[2] / m);
    addPx(out, W, H, x0 + 1, y0 + 1, c, k * w[3] * w[3] / m);
  }
 public:
  ~NightSky() { free(st); }
  void release() override { free(st); st = nullptr; ns = 0; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; ang = 0; met.on = false;
    px = W * 0.5f; py = H * 0.2f;
    float rmax = sqrtf(fmaxf(px, W - px) * fmaxf(px, W - px) + fmaxf(py, H - py) * fmaxf(py, H - py)) + 1.f;
    float perPx = DENSITY_MAX / (128.f * 64.f);
    int maxStars = (int)(3.1416f * rmax * rmax * perPx) + 8;
    free(st);
    st = (Star*)malloc(sizeof(Star) * maxStars);
    ns = 0;
    // sample the disc around the pole on pixel centres, so a still sky is perfectly crisp
    while (ns < maxStars) {
      float x = floorf(px + (rng.f() * 2.f - 1.f) * rmax) + 0.5f, y = floorf(py + (rng.f() * 2.f - 1.f) * rmax) + 0.5f;
      float dx = x - px, dy = y - py, r = sqrtf(dx * dx + dy * dy);
      if (r > rmax) continue;
      Star& s = st[ns++];
      s.r = r; s.a = atan2f(dy, dx);
      float k = rng.f();
      s.b = 0.15f + 0.85f * k * k * k; s.tw = rng.f() * 6.28f; s.warm = rng.f();
    }
  }
  void step(float dt, const Params& p) override {
    T += dt;
    ang += dt * p.amount2 * 0.035f;  // up to ~2 degrees per second at full rotation
    if (!met.on && rng.f() < dt * 0.12f) {
      met.on = true; met.life = 1.f;
      met.x = rng.f() * W; met.y = rng.f() * H * 0.4f;
      float a = 0.35f + rng.f() * 0.4f, sp = W * (0.6f + rng.f() * 0.5f);
      met.vx = (rng.f() < 0.5f ? -1 : 1) * cosf(a) * sp; met.vy = sinf(a) * sp;
    }
    if (met.on) { met.x += met.vx * dt; met.y += met.vy * dt; met.life -= dt * 1.4f; if (met.life <= 0) met.on = false; }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    float ca = cosf(ang), sa = sinf(ang);
    for (int y = 0; y < H; y++) {
      float vy = (float)y / H;
      Col sky = mix(P.top, P.bottom, vy * vy);
      sky = add(sky, mul(P.horizon, powf(vy, 6.f) * 0.8f));
      for (int x = 0; x < W; x++) {
        // faint milky-way band, turning with the stars
        float dx = x + 0.5f - px, dy = y + 0.5f - py;
        float bx = px + dx * ca + dy * sa, by = py - dx * sa + dy * ca;
        float d = (by - (H * 0.9f - bx * 0.45f * H / W)) / (H * 0.22f);
        float band = expf(-d * d) * (0.35f + 0.65f * noise2(bx * 0.08f + 20.f, by * 0.08f + 20.f));
        out[y * W + x] = toRGB(add(sky, mul(P.band, band * 0.6f)));
      }
    }
    float frac = (80.f + p.amount * (DENSITY_MAX - 80)) / DENSITY_MAX;
    int n = (int)(ns * frac);
    for (int i = 0; i < n; i++) {
      const Star& s = st[i];
      float x = px + s.r * cosf(s.a + ang), y = py + s.r * sinf(s.a + ang);
      if (x < -2 || y < -2 || x > W + 2 || y > H + 2) continue;
      float tw = 0.65f + 0.35f * fsin(T * (1.5f + s.warm * 2.f) + s.tw);
      Col c = mix({170, 190, 255}, {255, 220, 170}, s.warm);
      splat(out, x, y, c, s.b * tw);
      if (s.b > 0.8f) {  // the brightest get a little glow
        splat(out, x + 1, y, c, 0.15f * tw); splat(out, x - 1, y, c, 0.15f * tw);
        splat(out, x, y + 1, c, 0.15f * tw); splat(out, x, y - 1, c, 0.15f * tw);
      }
    }
    if (met.on) {
      float sp = sqrtf(met.vx * met.vx + met.vy * met.vy);
      for (int k = 0; k < 20; k++) {
        float f = k / 20.f;
        float x = met.x - met.vx / sp * f * 18.f, y = met.y - met.vy / sp * f * 18.f;
        addPx(out, W, H, (int)x, (int)y, {230, 240, 255}, (1.f - f) * met.life);
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(nightsky, fx::effect<fx::NightSky>("nightsky", "Night sky")
    .group("sky", 30)
    .amount2(0)
    .card(R"card(cl:['Sky','Milky Way','Stars'],amt:'Stars',amt2:'Rotation',pals:[['Deep blue','#000106','#28324f'],['Purple','#020008','#3c285a'],['Teal','#000306','#1e3c46'],['Dusk','#010108','#5a1e14'],['Forest','#000202','#1e3c2d'],['Red dusk','#180408','#781e0a'],['Pitch black','#000000','#1e1e28'],['Town glow','#14101e','#6e461e']])card"));
