#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Bokeh
// Out-of-focus lights: soft discs drifting slowly at different depths, the far ones small and slow,
// the near ones big, faint and quicker (parallax). Each disc has a slightly brighter rim, like a
// lens blur. Amount = how many, amount2 = how big.
class Bokeh : public Effect {
  static const int MAXB = 36;
  struct Ball { float x, y, z, seed, ph, rate, hue; };  // z: 0 far .. 1 near
  Ball b[MAXB];
  struct Pal { Col bg0, bg1, c[3]; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{2, 1, 6}, {10, 4, 16}, {{255, 170, 60}, {255, 90, 40}, {255, 230, 150}}},     // warm city lights
        {{0, 2, 8}, {2, 10, 22}, {{60, 150, 255}, {40, 230, 220}, {170, 110, 255}}},    // cool blue
        {{6, 0, 6}, {16, 2, 14}, {{255, 60, 150}, {200, 80, 255}, {255, 160, 200}}},    // pink / violet
        {{0, 0, 0}, {6, 6, 8}, {{255, 60, 60}, {60, 255, 120}, {255, 210, 60}}},        // festive
        {{3, 2, 0}, {12, 8, 2}, {{255, 200, 90}, {255, 160, 50}, {255, 240, 190}}},    // gold
        {{0, 4, 2}, {2, 14, 8}, {{40, 220, 120}, {140, 255, 170}, {20, 160, 140}}},    // emerald
        {{6, 1, 4}, {18, 4, 10}, {{255, 110, 60}, {255, 60, 110}, {255, 190, 90}}},    // sunset
        {{0, 2, 6}, {4, 10, 20}, {{200, 230, 255}, {140, 190, 255}, {240, 250, 255}}}, // ice
    };
    return P[i % NUM_PALETTES];
  }
  void spawn(Ball& k) {
    k.x = rng.f() * W; k.y = rng.f() * H;
    k.z = rng.f(); k.seed = rng.f() * 100.f; k.ph = rng.f() * 6.2832f;
    k.rate = 0.15f + 0.35f * rng.f(); k.hue = rng.f();
  }
  float radius(const Ball& k, float size) const { return (1.5f + k.z * k.z * 11.f) * (0.5f + size) * (H / 64.f); }

 public:
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    for (auto& k : b) spawn(k);
    // far discs first, so the near ones draw over them
    for (int i = 1; i < MAXB; i++)
      for (int j = i; j > 0 && b[j].z < b[j - 1].z; j--) { Ball t = b[j]; b[j] = b[j - 1]; b[j - 1] = t; }
  }
  void step(float dt, const Params& p) override {
    T += dt;
    for (auto& k : b) {
      const float v = (0.35f + k.z) * H * 0.06f;  // near ones move faster
      k.x += ((noise2(k.seed, T * 0.07f) - 0.5f) * 2.f + 0.25f) * v * dt;  // a slight drift to the right
      k.y += ((noise2(k.seed + 37.f, T * 0.07f) - 0.5f) * 2.f - 0.15f) * v * dt;  // and upwards
      k.ph += dt * k.rate;
      const float m = radius(k, p.amount2) + 2.f;  // wrap once fully off screen
      if (k.x < -m) k.x += W + 2 * m;
      if (k.x > W + m) k.x -= W + 2 * m;
      if (k.y < -m) k.y += H + 2 * m;
      if (k.y > H + m) k.y -= H + 2 * m;
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int y = 0; y < H; y++) {
      const Col c = mix(P.bg1, P.bg0, (float)y / H);
      for (int x = 0; x < W; x++) out[y * W + x] = toRGB(c);
    }
    const int n = 6 + (int)(p.amount * (MAXB - 6));
    for (int i = 0; i < MAXB; i++) {
      // balls are sorted by depth; skip every other one past n so fewer stay spread over all depths
      if ((i * n) / MAXB == ((i + 1) * n) / MAXB) continue;
      const Ball& k = b[i];
      const float r = radius(k, p.amount2);
      const float soft = 0.6f + r * 0.18f;  // bigger = more out of focus = softer edge
      const float pulse = 0.75f + 0.25f * fsin(k.ph);
      const float a = pulse * (1.1f - 0.65f * k.z) * 0.55f;  // near ones are bigger but fainter
      const float hsel = k.hue * 3.f;
      const int ci = (int)hsel % 3;
      const Col c = mix(P.c[ci], P.c[(ci + 1) % 3], (hsel - (int)hsel) * 0.5f);
      const int x0 = (int)floorf(k.x - r - soft), x1 = (int)ceilf(k.x + r + soft);
      const int y0 = (int)floorf(k.y - r - soft), y1 = (int)ceilf(k.y + r + soft);
      for (int yy = y0; yy <= y1; yy++) {
        if (yy < 0 || yy >= H) continue;
        for (int xx = x0; xx <= x1; xx++) {
          if (xx < 0 || xx >= W) continue;
          const float dx = xx + 0.5f - k.x, dy = yy + 0.5f - k.y, d = sqrtf(dx * dx + dy * dy);
          const float e = (r - d) / soft;
          if (e <= -1.f) continue;
          const float body = smoothstepf(-1.f, 1.f, e);
          const float rim = 1.f - fminf(1.f, fabsf(e - 0.6f));  // a brighter ring just inside the edge
          const float w = body * (0.7f + 0.3f * (1.f - d / (r + soft))) + 0.35f * rim * body;
          addPx(out, W, H, xx, yy, c, w * a);
        }
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(bokeh, fx::effect<fx::Bokeh>("bokeh", "Bokeh")
    .group("glow", 60)
    .psram()
    .card(R"card(cl:['Background','Soft lights','Bright rims'],amt:'Lights',amt2:'Size',pals:[['Warm','#ff5a28','#ffe696'],['Cool','#3c96ff','#28e6dc'],['Pink','#ff3c96','#c850ff'],['Festive','#ff3c3c','#3cff78'],['Gold','#ffa032','#fff0be'],['Emerald','#28dc78','#8cffaa'],['Sunset','#ff3c6e','#ffbe5a'],['Ice','#8cbeff','#f0faff']])card"));
