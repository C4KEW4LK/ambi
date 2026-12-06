#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Aurora
class Aurora : public Effect {
  struct Pal { Col low, high, sky0, sky1; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{40, 255, 120}, {150, 60, 255}, {0, 2, 10}, {2, 14, 30}},    // classic green / violet
        {{255, 40, 90}, {255, 150, 60}, {6, 0, 8}, {24, 4, 18}},      // red aurora
        {{40, 200, 255}, {60, 255, 180}, {0, 2, 12}, {0, 12, 34}},    // ice blue
        {{255, 120, 220}, {120, 160, 255}, {4, 0, 14}, {16, 8, 34}},  // pastel
        {{255, 200, 60}, {255, 90, 40}, {4, 2, 0}, {20, 10, 6}},      // gold
        {{20, 255, 80}, {20, 180, 200}, {0, 4, 6}, {0, 16, 20}},      // emerald
        {{255, 80, 40}, {60, 160, 255}, {2, 1, 8}, {12, 6, 24}},      // fire and ice
        {{200, 230, 255}, {120, 130, 200}, {0, 1, 6}, {6, 10, 24}},   // moonlight
    };
    return P[i % NUM_PALETTES];
  }
 public:
  void react(Params& p, float level, float bass, float beat) const override {  // curtains rise
    (void)bass; (void)beat; p.amount = fminf(1.f, p.amount * (0.6f + 0.6f * level));
  }
  void reset(int w, int h) override { W = w; H = h; T = 0; }
  void step(float dt, const Params&) override { T += dt; }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    float len = H * (0.45f + 0.55f * p.amount);   // curtain height
    for (int y = 0; y < H; y++) {
      Col sky = mix(P.sky0, P.sky1, (float)y / H);
      for (int x = 0; x < W; x++) out[y * W + x] = toRGB(sky);
    }
    // stars
    for (int i = 0; i < W * H / 90; i++) {
      int sx = (int)(hash1(i * 3 + 1) * W), sy = (int)(hash1(i * 3 + 2) * H * 0.8f);
      float tw = 0.5f + 0.5f * fsin(T * (1.f + hash1(i) * 2.f) + i);
      addPx(out, W, H, sx, sy, {180, 190, 220}, (0.15f + 0.35f * hash1(i * 7)) * tw);
    }
    for (int layer = 0; layer < 2; layer++) {
      float lo = layer * 37.f, sp = layer ? 0.7f : 1.f, str = layer ? 0.55f : 1.f;
      for (int x = 0; x < W; x++) {
        float xf = (float)x / W * 6.f;
        float base = H * (0.58f + 0.14f * noise1(xf * 0.6f + T * 0.05f * sp + lo) + layer * 0.06f);
        float fold = noise2(xf * 1.1f + lo, T * 0.12f * sp);        // broad brightness folds
        float rays = 0.65f + 0.35f * noise2(x * 0.35f + lo, T * 0.22f * sp);  // fine vertical rays, slow
        float inten = smoothstepf(0.22f, 0.75f, fold) * rays * str;              // curtains fade in and out gently
        if (inten <= 0.01f) continue;
        for (int y = 0; y < H; y++) {
          float d = base - (y + 0.5f);           // > 0 above the lower edge
          float v;
          // soft lower edge: a gentle ramp up into the curtain and a long fade below it
          if (d >= 0) v = expf(-d / len * 2.2f) * (1.f - expf(-d * 0.35f) * 0.6f);
          else v = 0.4f * expf(d * 0.3f);
          if (v < 0.01f) continue;
          float k = clampf(d / len, 0.f, 1.f);
          Col c = mix(P.low, P.high, k);
          addPx(out, W, H, x, y, c, v * inten * 1.5f);
        }
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(aurora, fx::effect<fx::Aurora>("aurora", "Aurora")
    .group("sky", 10)
    .card(R"card(cl:['Night sky','Curtains','Bright edges'],amt:'Height',pals:[['Classic','#28ff78','#963cff'],['Crimson','#ff285a','#ff963c'],['Ice','#28c8ff','#3cffb4'],['Pastel','#ff78dc','#78a0ff'],['Gold','#ff5a28','#ffc83c'],['Emerald','#14ff50','#14b4c8'],['Fire and ice','#ff5028','#3ca0ff'],['Moonlight','#7882c8','#c8e6ff']])card"));
