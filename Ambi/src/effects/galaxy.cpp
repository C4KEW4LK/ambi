#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Galaxy swirl
class Galaxy : public Effect {
  struct Pal { Col core, arm, dust, hii; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{255, 230, 170}, {110, 150, 255}, {40, 20, 30}, {255, 90, 160}},   // classic
        {{255, 200, 120}, {255, 120, 60}, {40, 10, 0}, {255, 230, 120}},    // golden
        {{220, 255, 255}, {60, 220, 200}, {0, 20, 30}, {150, 120, 255}},    // teal
        {{255, 210, 255}, {190, 90, 255}, {30, 0, 40}, {255, 120, 200}},    // violet
        {{255, 220, 200}, {255, 80, 90}, {40, 0, 10}, {255, 150, 90}},     // ruby
        {{230, 255, 220}, {60, 230, 120}, {0, 30, 10}, {200, 255, 120}},   // emerald
        {{240, 250, 255}, {120, 190, 255}, {0, 10, 30}, {200, 230, 255}},  // ice
        {{255, 230, 180}, {255, 110, 160}, {30, 5, 20}, {255, 180, 60}},   // sunset
    };
    return P[i % NUM_PALETTES];
  }
 public:
  void reset(int w, int h) override { W = w; H = h; T = 0; }
  void step(float dt, const Params&) override { T += dt; }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    float cx = W * 0.5f, cy = H * 0.5f;
    float scale = (0.55f + 0.45f * p.amount) * fminf(W * 0.5f, H * 1.0f);
    float tilt = 0.5f;           // disc seen at an angle
    float rot = T * 0.06f;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        float dx = (x + 0.5f - cx) / scale, dy = (y + 0.5f - cy) / (scale * tilt);
        float r = sqrtf(dx * dx + dy * dy) + 1e-4f;
        float th = atan2f(dy, dx);
        // two logarithmic spiral arms
        float arm = 0.5f + 0.5f * fcos(2.f * (th - rot) - logf(r) * 4.2f);
        arm = arm * arm * arm;
        float fall = expf(-r * 2.4f);
        float dust = noise2(dx * 6.f + 3.f, dy * 6.f) * arm;
        Col c = mul(P.arm, arm * fall * 1.6f);
        c = add(c, mul(P.core, expf(-r * r * 40.f) * 1.2f + expf(-r * 7.f) * 0.35f));
        c = mix(c, P.dust, clampf((dust - 0.55f) * 2.f, 0.f, 0.6f) * fall * 3.f);
        if (hash2f(x, y, 7) > 0.992f) c = add(c, mul({255, 255, 255}, 0.4f + 0.3f * fsin(T + x * y)));  // field stars
        if (arm > 0.6f && hash2f((int)(th * 40.f), (int)(r * 40.f), 9) > 0.97f) c = add(c, mul(P.hii, 0.6f * fall * 2.f));
        out[y * W + x] = toRGB(c);
      }
  }
};

}  // namespace fx

FX_REGISTER(galaxy, fx::effect<fx::Galaxy>("galaxy", "Galaxy")
    .group("sky", 50)
    .card(R"card(cl:['Space','Spiral arms','Core and stars'],amt:'Size',pals:[['Classic','#6e96ff','#ffe6aa'],['Golden','#ff783c','#ffc878'],['Teal','#3cdcc8','#dcffff'],['Violet','#be5aff','#ffd2ff'],['Ruby','#ff505a','#ffdcc8'],['Emerald','#3ce678','#e6ffdc'],['Ice','#78beff','#f0faff'],['Sunset','#ff6ea0','#ffb43c']])card"));
