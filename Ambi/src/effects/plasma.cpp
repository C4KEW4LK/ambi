#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Plasma
class Plasma : public Effect {
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][5] = {
        {{255, 60, 80}, {255, 180, 40}, {60, 220, 160}, {60, 100, 255}, {200, 60, 255}},  // spectrum
        {{0, 30, 90}, {0, 140, 200}, {80, 230, 220}, {0, 80, 160}, {20, 20, 120}},        // ocean
        {{90, 0, 20}, {230, 60, 0}, {255, 190, 40}, {200, 40, 10}, {120, 0, 40}},         // ember
        {{255, 170, 200}, {200, 180, 255}, {160, 230, 255}, {190, 255, 210}, {255, 230, 170}}, // pastel
        {{10, 40, 10}, {60, 140, 40}, {180, 220, 80}, {40, 110, 70}, {20, 60, 40}},       // forest
        {{40, 0, 80}, {140, 40, 220}, {255, 120, 220}, {90, 30, 180}, {30, 10, 90}},      // violet
        {{60, 30, 0}, {200, 120, 10}, {255, 230, 130}, {180, 90, 0}, {90, 40, 0}},        // gold
        {{255, 0, 160}, {0, 230, 255}, {255, 240, 0}, {130, 0, 255}, {0, 255, 140}},      // neon
    };
    return P[i % NUM_PALETTES];
  }
 public:
  void reset(int w, int h) override { W = w; H = h; T = 0; }
  int customBase() const override { return 2; }  // custom colours recolour the Ember palette (dark to bright)
  void step(float dt, const Params&) override { T += dt; }
  void draw(RGB* out, const Params& p) override {
    const Col* P = pal(p.palette);
    float sc = (0.05f + 0.10f * (1.f - p.amount)) * 64.f / (W < H ? W : H);
    float t = T * 0.5f;
    float cx = W * (0.5f + 0.3f * fsin(t * 0.37f)), cy = H * (0.5f + 0.3f * fcos(t * 0.29f));
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        float dx = (x - cx) * sc, dy = (y - cy) * sc;
        float v = fsin(x * sc + t) + fsin(y * sc * 1.3f - t * 0.8f) + fsin((x + y) * sc * 0.7f + t * 0.6f) +
                  fsin(sqrtf(dx * dx + dy * dy) * 1.5f - t * 1.2f);
        float k = v * 0.125f + 0.5f + t * 0.03f;   // 0..1, slowly cycling
        k -= floorf(k);
        float q = k * 5.f;
        int i0 = (int)q;
        float f = q - i0;
        f = f * f * (3.f - 2.f * f);
        Col c = mix(P[i0 % 5], P[(i0 + 1) % 5], f);
        out[y * W + x] = toRGB(mul(c, 0.85f));
      }
  }
};

}  // namespace fx

FX_REGISTER(plasma, fx::effect<fx::Plasma>("plasma", "Plasma")
    .group("glow", 70)
    .card(R"card(cl:['Lows','Middle','Peaks'],amt:'Size',pals:[['Spectrum','#ff3c50','#3c64ff'],['Ocean','#001e5a','#50e6dc'],['Ember','#5a0014','#ffbe28'],['Pastel','#ffaac8','#a0e6ff'],['Forest','#0a280a','#b4dc50'],['Violet','#8c28dc','#ff78dc'],['Gold','#c8780a','#ffe682'],['Neon','#ff00a0','#00e6ff']])card"));
