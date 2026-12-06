#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Pendulum wave (top view)
class Pendulum : public Effect {
  RGB* trail = nullptr;
  float lastDt = 0.02f;
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {
        {{255, 60, 60}, {60, 220, 120}, {80, 120, 255}},    // rainbow
        {{255, 200, 80}, {255, 120, 40}, {200, 40, 60}},    // warm
        {{60, 200, 255}, {120, 80, 255}, {60, 255, 200}},   // cool
        {{240, 240, 255}, {180, 200, 255}, {255, 220, 200}},// silver
        {{40, 140, 255}, {30, 220, 210}, {150, 220, 255}},  // ocean
        {{80, 210, 60}, {200, 230, 80}, {40, 150, 100}},    // forest
        {{255, 0, 160}, {0, 230, 255}, {255, 240, 0}},      // neon
        {{255, 90, 60}, {255, 170, 50}, {220, 50, 140}},    // sunset
    };
    return P[i % NUM_PALETTES];
  }
 public:
  // custom colours: the first, middle and last pendulum (the ones between shade through them)
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  ~Pendulum() { free(trail); }
  void release() override { free(trail); trail = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    free(trail); trail = (RGB*)calloc(w * h, sizeof(RGB));
  }
  void step(float dt, const Params&) override { T += dt; lastDt = dt; }
  void draw(RGB* out, const Params& p) override {
    const Col D[3] = {p.direct ? directCol(p, 0) : Col{}, p.direct ? directCol(p, 1) : Col{}, p.direct ? directCol(p, 2) : Col{}};
    const Col* P = p.direct ? D : pal(p.palette);
    // number of pendulums (amount2): 5..40, one per row, limited to what the height can show
    int N = 5 + (int)(clampf(p.amount2, 0.f, 1.f) * 35.f + 0.5f);
    const int maxN = (int)(H / 2.2f);
    if (N > maxN) N = maxN < 3 ? 3 : maxN;
    const float cycle = 60.f, K = 20.f;  // pendulum i swings K+i times per cycle
    float amp = W * (0.20f + 0.25f * p.amount);
    // tails fade with a time constant from amount3 (tail length): none .. about 1.5 s
    const float tau = 0.015f + 1.5f * p.amount3 * p.amount3;
    const int keep = (int)(256.f * expf(-lastDt / tau));
    if (!p.secondary) for (int i = 0; i < W * H; i++) { RGB& t = trail[i]; t.r = t.r * keep >> 8; t.g = t.g * keep >> 8; t.b = t.b * keep >> 8; }
    float rowH = (float)H / N;
    for (int i = 0; i < N; i++) {
      float ph = 6.2832f * T * (K + i) / cycle;
      float x = W * 0.5f + amp * fsin(ph), y = rowH * (i + 0.5f);
      float k = (float)i / (N - 1);
      Col c = k < 0.5f ? mix(P[0], P[1], k * 2.f) : mix(P[1], P[2], k * 2.f - 1.f);
      if (!p.secondary) dot(trail, W, H, x, y, 0.4f, mul(c, 0.5f), 1.f, true);
    }
    for (int i = 0; i < W * H; i++) out[i] = trail[i];
    // faint centre line and the bobs themselves
    if (p.flag) for (int y = 0; y < H; y++) addPx(out, W, H, W / 2, y, {40, 40, 60}, 0.5f);  // centre line (switch)
    for (int i = 0; i < N; i++) {
      float ph = 6.2832f * T * (K + i) / cycle;
      float x = W * 0.5f + amp * fsin(ph), y = rowH * (i + 0.5f);
      float k = (float)i / (N - 1);
      Col c = k < 0.5f ? mix(P[0], P[1], k * 2.f) : mix(P[1], P[2], k * 2.f - 1.f);
      dot(out, W, H, x, y, clampf(rowH * 0.38f, 0.7f, 2.2f), c, 1.f, false);  // bob size follows the spacing
      addPx(out, W, H, (int)(x - 0.5f), (int)(y - 0.8f), {255, 255, 255}, 0.4f);
    }
  }
};

}  // namespace fx

FX_REGISTER(pendulum, fx::effect<fx::Pendulum>("pendulum", "Pendulum wave")
    .group("physics", 50)
    .amount3(32)
    .flag(1)
    .card(R"card(tog2:'Centre line',cc:['First pendulum','Middle pendulum','Last pendulum'],cl:['Background','Trails','Balls'],amt:'Swing',amt2:'Pendulums',amt2Count:[5,40],amt3:'Tail length',pals:[['Rainbow','#ff3c3c','#5078ff'],['Warm','#ffc850','#c8283c'],['Cool','#3cc8ff','#7850ff'],['Silver','#f0f0ff','#b4c8ff'],['Ocean','#288cff','#1edcd2'],['Forest','#50d23c','#c8e650'],['Neon','#ff00a0','#00e6ff'],['Sunset','#ff5a3c','#dc328c']])card"));
