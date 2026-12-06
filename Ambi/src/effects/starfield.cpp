#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Starfield / warp
// Stars stream out from the centre. Amount = speed (gentle drift to warp streaks), amount2 = stars.
class Starfield : public Effect {
  static const int MAXS = 300;
  struct Star { float x, y, z, pz; uint8_t tint; };
  Star st[MAXS];
  float speedNow = 0;
  struct Pal { Col c[3]; Col bg; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{{255, 255, 255}, {200, 220, 255}, {255, 240, 220}}, {0, 0, 4}},  // white
        {{{255, 210, 150}, {255, 170, 90}, {255, 240, 200}}, {4, 1, 0}},   // warm
        {{{255, 60, 200}, {60, 220, 255}, {180, 90, 255}}, {2, 0, 6}},     // neon
        {{{120, 170, 255}, {170, 220, 255}, {80, 120, 255}}, {0, 1, 6}},   // blue
        {{{255, 220, 120}, {255, 190, 60}, {255, 245, 200}}, {3, 2, 0}},   // gold
        {{{120, 255, 160}, {60, 220, 120}, {200, 255, 220}}, {0, 3, 1}},   // green
        {{{255, 90, 70}, {255, 150, 120}, {255, 60, 60}}, {4, 0, 0}},      // red
        {{{255, 120, 120}, {120, 255, 160}, {140, 170, 255}}, {1, 1, 3}},  // mixed
    };
    return P[i % NUM_PALETTES];
  }
  void spawn(Star& s, bool anywhere) {
    s.x = (rng.f() - 0.5f) * 2.f; s.y = (rng.f() - 0.5f) * 2.f;
    s.z = anywhere ? 0.05f + rng.f() * 0.95f : 1.f;
    s.pz = s.z; s.tint = rng.next() % 3;
  }
 public:
  void react(Params& p, float level, float bass, float beat) const override {  // warp on the beat
    (void)bass; p.amount = fminf(1.f, p.amount * (0.4f + 0.8f * level) + 0.4f * beat);
  }
  void reset(int w, int h) override { W = w; H = h; T = 0; for (auto& s : st) spawn(s, true); }
  void step(float dt, const Params& p) override {
    T += dt;
    float target = 0.05f + 1.6f * p.amount * p.amount;  // depth units per second
    speedNow += (target - speedNow) * fminf(1.f, dt * 1.5f);
    int n = 60 + (int)(p.amount2 * (MAXS - 60));
    for (int i = 0; i < n; i++) {
      Star& s = st[i];
      s.pz = s.z;
      s.z -= speedNow * dt;
      if (s.z <= 0.04f) spawn(s, false);
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg);
    // the vanishing point wanders a little
    float cx = W * (0.5f + 0.06f * (noise1(T * 0.05f) - 0.5f)), cy = H * (0.5f + 0.08f * (noise1(T * 0.04f + 9.f) - 0.5f));
    float f = 0.5f * (W > H ? W : H);
    int n = 60 + (int)(p.amount2 * (MAXS - 60));
    for (int i = 0; i < n; i++) {
      const Star& s = st[i];
      float x = cx + s.x / s.z * f, y = cy + s.y / s.z * f;
      if (x < -2 || y < -2 || x > W + 2 || y > H + 2) continue;
      float b = clampf(0.3f + (1.f - s.z) * 1.2f, 0.f, 1.f);  // distant stars stay visible
      Col c = P.c[s.tint];
      float px = cx + s.x / s.pz * f, py = cy + s.y / s.pz * f;
      float dl = sqrtf((x - px) * (x - px) + (y - py) * (y - py));
      if (dl > 1.2f) softLine(out, W, H, px, py, x, y, c, b * 0.8f);  // streak at speed
      splat4(out, W, H, x, y, c, b * (1.f + (1.f - s.z)));
    }
  }
};

}  // namespace fx

FX_REGISTER(starfield, fx::effect<fx::Starfield>("starfield", "Starfield")
    .group("sky", 40)
    .psram()
    .card(R"card(cl:['Space','Faint stars','Bright stars'],amt:'Speed',amt2:'Stars',pals:[['White','#c8dcff','#ffffff'],['Warm','#ffaa5a','#fff0c8'],['Neon','#ff3cc8','#3cdcff'],['Blue','#5078ff','#aadcff'],['Gold','#ffbe3c','#fff5c8'],['Green','#3cdc78','#c8ffdc'],['Red','#ff5a46','#ff9678'],['Mixed','#ff7878','#8caaff']])card"));
