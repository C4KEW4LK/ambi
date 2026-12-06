#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Arctic night (id northsky)
// A night timelapse: stars wheeling round the pole, aurora curtains rising and fading, the odd
// meteor, over a dark treeline. Amount = aurora strength, amount2 = how fast the sky turns.
class NorthSky : public Effect {
  static const int NS = 180;
  float ang = 0;
  struct Met { float x, y, vx, vy, life; bool on; } met = {0, 0, 0, 0, 0, false};
  struct Pal { Col sky0, sky1, a0, a1, land; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 2, 10}, {4, 14, 30}, {40, 255, 120}, {120, 80, 255}, {1, 2, 3}},    // arctic green
        {{4, 0, 8}, {20, 4, 20}, {255, 40, 90}, {255, 150, 60}, {2, 1, 2}},      // crimson
        {{3, 0, 12}, {14, 6, 36}, {160, 80, 255}, {60, 160, 255}, {1, 1, 4}},    // violet
        {{0, 4, 8}, {0, 18, 28}, {40, 230, 220}, {60, 255, 140}, {1, 3, 3}},     // teal
        {{3, 2, 0}, {16, 10, 4}, {255, 200, 60}, {255, 100, 40}, {2, 1, 1}},     // gold
        {{4, 0, 6}, {18, 4, 20}, {255, 90, 200}, {140, 100, 255}, {2, 1, 2}},    // pink
        {{0, 3, 2}, {0, 14, 10}, {30, 255, 90}, {20, 200, 200}, {1, 2, 2}},      // emerald
        {{0, 1, 4}, {6, 10, 24}, {200, 230, 255}, {120, 140, 220}, {1, 1, 3}},   // moonlight
    };
    return P[i % NUM_PALETTES];
  }
  float land(float x) const { return H * (0.86f - 0.05f * noise1(x * 0.07f)) - 4.f * hash1((int)x / 3) * (hash1((int)x * 7) > 0.6f ? 1.f : 0.f); }
 public:
  void reset(int w, int h) override { W = w; H = h; T = 0; ang = 0; met.on = false; }
  void step(float dt, const Params& p) override {
    T += dt;
    ang += dt * (0.01f + 0.12f * p.amount2);
    if (!met.on && rng.f() < dt * 0.12f) {
      met.on = true; met.x = rng.f() * W; met.y = rng.f() * H * 0.4f;
      float a = 0.4f + rng.f() * 0.8f; met.vx = (rng.f() < 0.5f ? -1 : 1) * cosf(a) * W * 0.9f; met.vy = sinf(a) * W * 0.5f; met.life = 0;
    }
    if (met.on) { met.life += dt; met.x += met.vx * dt; met.y += met.vy * dt; if (met.life > 0.7f) met.on = false; }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int y = 0; y < H; y++) {
      Col c = mix(P.sky0, P.sky1, (float)y / H);
      for (int x = 0; x < W; x++) out[y * W + x] = toRGB(c);
    }
    // stars around a pole above the top left
    float px = W * 0.3f, py = -H * 0.15f, R = (float)(W > H ? W : H) * 1.2f;
    float ca = fcos(ang), sa = fsin(ang);
    for (int i = 0; i < NS; i++) {
      float r = sqrtf(hash1(i * 5 + 1)) * R, a = hash1(i * 5 + 2) * 6.2832f;
      float x0 = cosf(a) * r, y0 = sinf(a) * r;
      float x = px + x0 * ca - y0 * sa, y = py + x0 * sa + y0 * ca;
      if (x < 0 || y < 0 || x >= W || y >= H) continue;
      float b = (0.25f + 0.75f * hash1(i * 5 + 3)) * (0.75f + 0.25f * fsin(T * 3.f + i));
      splat4(out, W, H, x, y, {200, 210, 240}, b);
    }
    // aurora curtains
    const float str = 0.3f + 0.9f * p.amount;
    for (int x = 0; x < W; x++) {
      float xf = (float)x / W * 5.f;
      float base = H * (0.55f + 0.12f * noise1(xf * 0.6f + T * 0.04f));
      float fold = noise2(xf * 1.1f, T * 0.08f);
      float inten = smoothstepf(0.25f, 0.8f, fold) * (0.65f + 0.35f * noise2(x * 0.3f, T * 0.25f)) * str;
      if (inten < 0.01f) continue;
      float len = H * 0.45f;
      for (int y = 0; y < (int)base + 4 && y < H; y++) {
        float d = base - (y + 0.5f);
        float v = d >= 0 ? expf(-d / len * 2.f) * (1.f - expf(-d * 0.35f) * 0.6f) : 0.4f * expf(d * 0.4f);
        addPx(out, W, H, x, y, mix(P.a0, P.a1, clampf(d / len, 0.f, 1.f)), v * inten);
      }
    }
    if (met.on) {
      float k = 1.f - met.life / 0.7f;
      softLine(out, W, H, met.x, met.y, met.x - met.vx * 0.06f, met.y - met.vy * 0.06f, {255, 255, 255}, 1.2f * k);
    }
    // treeline / hills silhouette
    for (int x = 0; x < W; x++) {
      float top = land(x + 0.5f);
      for (int y = (int)top; y < H; y++) blendPx(out, W, H, x, y, P.land, clampf(y + 1.f - top, 0.f, 1.f));
    }
  }
};

}  // namespace fx

FX_REGISTER(northsky, fx::effect<fx::NorthSky>("northsky", "Arctic night")
    .group("sky", 20)
    .card(R"card(cl:['Night','Aurora','Stars'],amt:'Aurora',amt2:'Sky rotation',pals:[['Arctic','#28ff78','#7850ff'],['Crimson','#ff285a','#ff963c'],['Violet','#a050ff','#3ca0ff'],['Teal','#28e6dc','#3cff8c'],['Gold','#ffc83c','#ff6428'],['Pink','#ff5ac8','#8c64ff'],['Emerald','#1eff5a','#14c8c8'],['Moonlight','#c8e6ff','#788cdc']])card"));
