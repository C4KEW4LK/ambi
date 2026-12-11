#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Quasicrystal
// Plane waves at evenly turned angles, added up: a pattern with 5, 7, 9 or 11-fold symmetry that never
// repeats, shifting as the waves move. The sum is folded back and forth into 0..1 and coloured.
// Amount = symmetry, amount2 = scale, flag = turn slowly.
// Each wave is cos(a x + b y + t) = cos(a x) cos(b y + t) - sin(a x) sin(b y + t): the x and y halves are
// worked out once per column and once per row, so a pixel costs two multiplies a wave.
class Quasicrystal : public Effect {
  static const int MAXN = 11;
  float* cx = nullptr;  // per wave and column: cos(a x), sin(a x)
  float* ry = nullptr;  // per wave, this row: cos(b y + t), sin(b y + t)
  float rot = 0;
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][4] = {
        {{2, 6, 25}, {0, 70, 130}, {50, 190, 225}, {235, 250, 255}},      // ocean
        {{18, 0, 35}, {140, 20, 90}, {255, 115, 60}, {255, 235, 160}},    // sunset
        {{0, 0, 0}, {120, 0, 10}, {255, 120, 0}, {255, 240, 170}},        // ember
        {{10, 0, 30}, {90, 30, 200}, {230, 90, 255}, {255, 220, 255}},    // violet
        {{0, 12, 6}, {10, 90, 50}, {120, 220, 90}, {235, 255, 200}},      // jade
        {{20, 10, 0}, {130, 80, 10}, {240, 190, 60}, {255, 250, 220}},    // gold
        {{40, 0, 60}, {0, 160, 255}, {255, 60, 200}, {255, 255, 255}},    // neon
        {{4, 4, 6}, {70, 70, 80}, {170, 170, 185}, {250, 250, 255}},      // mono
    };
    return P[i % NUM_PALETTES];
  }

 public:
  ~Quasicrystal() { release(); }
  void release() override { free(cx); free(ry); cx = ry = nullptr; }
  int customBase() const override { return 7; }  // custom colours recolour Mono (dark to bright)
  void reset(int w, int h) override {
    release();
    W = w; H = h; T = 0;
    cx = (float*)malloc(sizeof(float) * 2 * MAXN * W);
    ry = (float*)malloc(sizeof(float) * 2 * MAXN);
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (p.flag) rot += dt * 0.02f;
  }
  void draw(RGB* out, const Params& p) override {
    if (!cx || !ry) return;
    static const int NS[4] = {5, 7, 9, 11};
    const int n = NS[optIndex(p.amount, 4)];
    // spacing of the waves: about 15 px at the middle of the slider on a 64 px high panel
    const float f = (0.25f + 0.5f * (1.f - p.amount2)) * 64.f / (W < H ? W : H);
    float a[MAXN], b[MAXN];
    for (int k = 0; k < n; k++) {
      const float th = k * 3.14159265f / n + rot;
      a[k] = fcos(th) * f; b[k] = fsin(th) * f;
      for (int x = 0; x < W; x++) {
        const float u = (x + 0.5f - W * 0.5f) * a[k];
        cx[(k * W + x) * 2] = fcos(u); cx[(k * W + x) * 2 + 1] = fsin(u);
      }
    }
    const Col* P = pal(p.palette);
    Col lut[65];
    for (int i = 0; i <= 64; i++) lut[i] = gradient(P, 4, i / 64.f);
    const float t = T * 1.2f;
    for (int y = 0; y < H; y++) {
      const float v = y + 0.5f - H * 0.5f;
      for (int k = 0; k < n; k++) { ry[2 * k] = fcos(v * b[k] + t); ry[2 * k + 1] = fsin(v * b[k] + t); }
      for (int x = 0; x < W; x++) {
        float s = 0;
        for (int k = 0; k < n; k++) {
          const float* c = cx + (k * W + x) * 2;
          s += c[0] * ry[2 * k] - c[1] * ry[2 * k + 1];
        }
        const float q = (s + n) * 0.5f;  // 0..n
        const int fl = (int)q;
        float fr = q - fl;
        if (fl & 1) fr = 1.f - fr;
        const float li = fr * 64.f;
        const int i0 = (int)li;
        out[y * W + x] = toRGB(i0 >= 64 ? lut[64] : mix(lut[i0], lut[i0 + 1], li - i0));
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(quasicrystal, fx::effect<fx::Quasicrystal>("quasicrystal", "Quasicrystal")
    .group("maths", 100)
    .amount(33)
    .amount2(50)
    .flag(1)
    .card(R"card(tog2:'Turn slowly',cl:['Dark','Middle','Bright'],amt:'Symmetry',amtOpts:['5-fold','7-fold','9-fold','11-fold'],amt2:'Scale',pals:[['Ocean','#004682','#32bee1'],['Sunset','#8c145a','#ff733c'],['Ember','#780000','#ff7800'],['Violet','#5a1ec8','#e65aff'],['Jade','#0a5a32','#78dc5a'],['Gold','#82500a','#f0be3c'],['Neon','#00a0ff','#ff3cc8'],['Mono','#464650','#aaaab9']])card"));
