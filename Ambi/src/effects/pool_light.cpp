#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Pool-floor caustics
class Caustics : public Effect {
  struct Pal { Col deep, shallow, light; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 40, 90}, {0, 110, 160}, {200, 250, 255}},   // pool
        {{0, 60, 50}, {10, 140, 110}, {210, 255, 200}},  // tropical lagoon
        {{60, 15, 0}, {150, 60, 10}, {255, 220, 140}},   // golden
        {{20, 0, 60}, {70, 30, 140}, {230, 200, 255}},   // violet
        {{0, 30, 15}, {0, 100, 60}, {180, 255, 210}},    // emerald
        {{50, 0, 25}, {140, 30, 80}, {255, 210, 230}},   // rose
        {{0, 4, 20}, {10, 30, 80}, {140, 180, 255}},     // midnight
        {{0, 70, 90}, {40, 160, 170}, {255, 250, 210}},  // sunlit
    };
    return P[i % NUM_PALETTES];
  }
 public:
  void reset(int w, int h) override { W = w; H = h; T = 0; }
  void step(float dt, const Params&) override { T += dt; }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    float sc = 0.10f + 0.14f * (1.f - p.amount);   // amount = bigger pattern
    float inten = 0.05f + 1.0f * p.amount2;          // amount2 = light intensity (default 0.3: subtle)
    float t = T * 0.6f;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        float u = x * sc, v = y * sc;
        // two warped wave layers; light concentrates where each layer's phase crosses zero
        float wu = u + 0.9f * fsin(v * 0.8f + t * 0.7f) + 0.5f * fsin(v * 1.9f - t * 1.1f);
        float wv = v + 0.9f * fsin(u * 0.7f - t * 0.6f) + 0.5f * fsin(u * 1.7f + t * 0.9f);
        float a = fsin(wu * 1.3f + t) + fsin(wv * 1.1f - t * 0.8f);
        float b = fsin((wu + wv) * 0.9f + t * 0.5f) + fsin((wu - wv) * 1.2f - t * 0.6f);
        float la = 1.f - clampf(fabsf(a) * 1.4f, 0.f, 1.f);
        float lb = 1.f - clampf(fabsf(b) * 1.4f, 0.f, 1.f);
        la *= la; la *= la; lb *= lb; lb *= lb;
        float light = clampf(la + lb * 0.8f, 0.f, 1.3f);
        float g = 0.5f + 0.5f * fsin(u * 0.25f + v * 0.2f + t * 0.2f);  // gentle depth variation
        Col c = mix(P.deep, P.shallow, g);
        c = add(c, mul(P.light, light * inten));
        out[y * W + x] = toRGB(c);
      }
  }
};

}  // namespace fx

FX_REGISTER(caustics, fx::effect<fx::Caustics>("caustics", "Pool light")
    .group("glow", 80)
    .card(R"card(cl:['Deep water','Water','Light ripples'],amt:'Ripple size',amt2:'Intensity',pals:[['Pool','#00285a','#c8faff'],['Lagoon','#003c32','#d2ffc8'],['Golden','#3c0f00','#ffdc8c'],['Violet','#14003c','#e6c8ff'],['Emerald','#001e0f','#b4ffd2'],['Rose','#320019','#ffd2e6'],['Midnight','#000414','#8cb4ff'],['Sunlit','#00465a','#fffad2']])card"));
