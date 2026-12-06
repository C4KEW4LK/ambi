#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Embers
class Embers : public Effect {
  static const int MAXP = 140;
  struct Spark { float x, y, vx, vy, life, max; bool on; };
  Spark sp[MAXP];
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][5] = {
        {{0, 0, 0}, {70, 5, 0}, {190, 40, 0}, {255, 120, 10}, {255, 220, 120}},   // wood
        {{0, 0, 0}, {0, 10, 70}, {20, 60, 200}, {80, 160, 255}, {210, 240, 255}},  // gas
        {{0, 0, 0}, {0, 40, 5}, {20, 140, 20}, {120, 230, 50}, {230, 255, 170}},   // copper
        {{0, 0, 0}, {40, 0, 60}, {140, 0, 170}, {230, 60, 220}, {255, 200, 250}},  // mystic
        {{0, 0, 0}, {60, 30, 0}, {180, 110, 0}, {255, 200, 40}, {255, 250, 200}},   // gold
        {{0, 0, 0}, {60, 0, 20}, {180, 20, 70}, {255, 90, 140}, {255, 210, 230}},   // rose
        {{0, 0, 0}, {0, 40, 40}, {0, 140, 140}, {40, 230, 210}, {200, 255, 245}},   // teal
        {{0, 0, 0}, {50, 50, 60}, {140, 140, 160}, {210, 215, 235}, {255, 255, 255}}, // white hot
    };
    return P[i % NUM_PALETTES];
  }
 public:
  void reset(int w, int h) override { W = w; H = h; T = 0; for (auto& s : sp) s.on = false; }
  void step(float dt, const Params& p) override {
    T += dt;
    float rate = (6.f + 45.f * p.amount) * dt;
    for (auto& s : sp) {
      if (s.on) {
        s.vy -= H * 0.05f * dt;                    // gentle updraft
        s.vx += (noise2(s.x * 0.1f, T * 0.8f + s.max * 10.f) - 0.5f) * W * 0.4f * dt;
        s.vx *= expf(-1.5f * dt);
        s.x += s.vx * dt; s.y += s.vy * dt;
        s.life -= dt;
        if (s.life <= 0 || s.y < -2) s.on = false;
      } else if (rng.f() < rate) {
        rate -= 1.f;
        s.on = true;
        s.x = rng.f() * W; s.y = H + 1.f;
        s.vx = (rng.f() - 0.5f) * W * 0.1f; s.vy = -H * (0.15f + rng.f() * 0.35f);
        s.max = s.life = 1.f + rng.f() * 2.5f;
      }
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Col* P = pal(p.palette);
    // dark background with a faint, flickering warm glow rising from below the panel
    for (int y = 0; y < H; y++) {
      float d = (H - (y + 0.5f)) / (H * 0.45f);
      for (int x = 0; x < W; x++) {
        float flick = 0.7f + 0.3f * noise2(x * 0.04f, T * 0.8f);
        out[y * W + x] = toRGB(mul(P[2], 0.45f * expf(-d * 2.2f) * flick));
      }
    }
    for (auto& s : sp) {
      if (!s.on) continue;
      float k = s.life / s.max;
      Col c = gradient(P, 5, 0.45f + 0.55f * k);
      dot(out, W, H, s.x, s.y, 0.5f, c, k * 1.3f, true);
      // short glowing trail behind the spark
      for (int t = 1; t <= 3; t++)
        addPx(out, W, H, (int)(s.x - s.vx * 0.02f * t), (int)(s.y - s.vy * 0.02f * t), c, k * 0.35f / t);
    }
  }
};

}  // namespace fx

FX_REGISTER(embers, fx::effect<fx::Embers>("embers", "Embers")
    .group("glow", 40)
    .psram()
    .card(R"card(cl:['Smoke','Glow','Sparks'],amt:'Sparks',pals:[['Wood','#be2800','#ffdc78'],['Gas','#143cc8','#d2f0ff'],['Copper','#148c14','#e6ffaa'],['Mystic','#8c00aa','#ffc8fa'],['Gold','#b46e00','#fffac8'],['Rose','#b41446','#ffd2e6'],['Teal','#008c8c','#c8fff5'],['White hot','#8c8ca0','#ffffff']])card"));
