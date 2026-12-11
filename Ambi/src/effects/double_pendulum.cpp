#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Double pendulum
// A pendulum hanging from a pendulum: chaotic. Several start almost exactly together and drift
// apart. Amount = how many, amount2 = trail length, flag = show the arms.
class DoublePendulum : public Effect {
  static const int MAXN = 8, TR = 240;
  struct Pd { float s[4]; float tx[TR], ty[TR]; };
  Pd* pd = nullptr;
  int n = 0, sel = -1, head = 0, len = 0;
  float runT = 0, sampAcc = 0;
  static constexpr float G = 24.f;
  static void deriv(const float* s, float* d) {
    float t1 = s[0], t2 = s[1], w1 = s[2], w2 = s[3], dl = t1 - t2, sd = sinf(dl), cd = cosf(dl), den = 3.f - cosf(2.f * dl);
    d[0] = w1; d[1] = w2;
    d[2] = (-3.f * G * sinf(t1) - G * sinf(t1 - 2.f * t2) - 2.f * sd * (w2 * w2 + w1 * w1 * cd)) / den;
    d[3] = (2.f * sd * (2.f * w1 * w1 + 2.f * G * cosf(t1) + w2 * w2 * cd)) / den;
  }
  static void rk4(float* s, float h) {
    float k1[4], k2[4], k3[4], k4[4], t[4];
    deriv(s, k1);
    for (int i = 0; i < 4; i++) t[i] = s[i] + 0.5f * h * k1[i];
    deriv(t, k2);
    for (int i = 0; i < 4; i++) t[i] = s[i] + 0.5f * h * k2[i];
    deriv(t, k3);
    for (int i = 0; i < 4; i++) t[i] = s[i] + h * k3[i];
    deriv(t, k4);
    for (int i = 0; i < 4; i++) s[i] += h / 6.f * (k1[i] + 2.f * k2[i] + 2.f * k3[i] + k4[i]);
  }
  void start() {
    float a1 = 3.1416f * (0.55f + 0.4f * rng.f()) * ((rng.next() & 1) ? 1.f : -1.f);
    float a2 = 3.1416f * (0.3f + 0.7f * rng.f()) * ((rng.next() & 1) ? 1.f : -1.f);
    for (int i = 0; i < n; i++) { pd[i].s[0] = a1; pd[i].s[1] = a2 + i * 0.002f; pd[i].s[2] = pd[i].s[3] = 0; }
    head = 0; len = 0; runT = 0; sampAcc = 0;
  }
  float limit() const { return n > 1 ? 45.f : 90.f; }
  struct Pal { Col bg, arm, a, b; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{2, 2, 8}, {150, 160, 190}, {0, 0, 0}, {0, 0, 0}, true},             // rainbow
        {{0, 0, 0}, {120, 120, 130}, {255, 180, 60}, {255, 80, 30}, false},   // ember
        {{0, 2, 10}, {110, 140, 170}, {80, 200, 255}, {170, 120, 255}, false}, // ice
        {{0, 6, 2}, {80, 130, 90}, {60, 255, 120}, {200, 255, 140}, false},   // phosphor
        {{2, 1, 0}, {140, 120, 90}, {255, 230, 150}, {255, 170, 40}, false},   // gold
        {{4, 0, 4}, {150, 110, 140}, {255, 80, 160}, {255, 190, 220}, false},  // rose
        {{0, 3, 8}, {90, 130, 150}, {30, 220, 210}, {40, 120, 255}, false},    // ocean
        {{0, 0, 0}, {110, 110, 115}, {250, 250, 255}, {120, 130, 150}, false}, // mono
    };
    return P[i % NUM_PALETTES];
  }
  // custom colours: background, arms, first and last pendulum (the ones between shade from one to the other)
  int customColours() const override { return 4; }
  static Pal use(const Params& p) { return p.direct ? Pal{directCol(p, 0), directCol(p, 1), directCol(p, 2), directCol(p, 3), false} : pal(p.palette); }
  void paletteColours(int i, uint8_t* rgb) const override {
    const Pal& P = pal(i);
    putCol(rgb, 0, P.bg); putCol(rgb, 1, P.arm);
    putCol(rgb, 2, P.rainbow ? hueCol(0.02f) : P.a); putCol(rgb, 3, P.rainbow ? hueCol(0.7f) : P.b);
  }
 public:
  ~DoublePendulum() { free(pd); }
  void release() override { free(pd); pd = nullptr; sel = -1; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; sel = -1;
    if (!pd) pd = (Pd*)malloc(sizeof(Pd) * MAXN);
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!pd) return;
    static const int CNT[5] = {1, 2, 3, 5, 8};
    int want = CNT[optIndex(p.amount, 5)];
    if (want != sel) { sel = n = want; start(); }
    runT += dt;
    if (runT > limit()) start();
    int ns = (int)ceilf(dt * 500.f);
    if (ns < 1) ns = 1;
    if (ns > 60) ns = 60;
    float h = dt / ns;
    for (int i = 0; i < n; i++)
      for (int k = 0; k < ns; k++) rk4(pd[i].s, h);
    sampAcc += dt;
    while (sampAcc >= 1.f / 60.f) {
      sampAcc -= 1.f / 60.f;
      head = (head + 1) % TR;
      if (len < TR) len++;
      for (int i = 0; i < n; i++) {
        pd[i].tx[head] = sinf(pd[i].s[0]) + sinf(pd[i].s[1]);
        pd[i].ty[head] = cosf(pd[i].s[0]) + cosf(pd[i].s[1]);
      }
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal P = use(p);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg);
    if (!pd || !n) return;
    const float L = fminf(W, H) * 0.235f, ox = W * 0.5f, oy = H * 0.5f;
    const float fade = smoothstepf(0.f, 0.8f, runT) * (1.f - smoothstepf(limit() - 1.5f, limit(), runT));
    const int tl = 8 + (int)(p.amount2 * (TR - 8));
    const int m = len < tl ? len : tl;
    for (int i = 0; i < n; i++) {
      Col c = P.rainbow ? hueCol((float)i / n + 0.02f) : mix(P.a, P.b, n > 1 ? (float)i / (n - 1) : 0.f);
      // trail, fading toward its tail
      for (int k = 1; k < m; k++) {
        int i0 = (head - k + 1 + TR) % TR, i1 = (head - k + TR) % TR;
        float a = powf(1.f - (float)k / m, 1.5f) * 0.55f * fade;
        softLine(out, W, H, ox + pd[i].tx[i0] * L, oy + pd[i].ty[i0] * L, ox + pd[i].tx[i1] * L, oy + pd[i].ty[i1] * L, c, a);
      }
      float x1 = ox + sinf(pd[i].s[0]) * L, y1 = oy + cosf(pd[i].s[0]) * L;
      float x2 = x1 + sinf(pd[i].s[1]) * L, y2 = y1 + cosf(pd[i].s[1]) * L;
      if (p.flag) {
        float aa = (n > 1 ? 0.35f : 0.7f) * fade;
        blendLine(out, W, H, ox, oy, x1, y1, P.arm, aa);
        blendLine(out, W, H, x1, y1, x2, y2, P.arm, aa);
        dot(out, W, H, x1, y1, 1.1f, P.arm, aa, false);
      }
      dot(out, W, H, x2, y2, 1.3f, c, fade, false);
    }
    if (p.flag) dot(out, W, H, ox, oy, 1.f, P.arm, 0.8f * fade, false);
  }
};

}  // namespace fx

FX_REGISTER(dpendulum, fx::effect<fx::DoublePendulum>("dpendulum", "Double pendulum")
    .smoothSmall()
    .group("physics", 60)
    .amount2(50)
    .flag(1)
    .card(R"card(tog2:'Show arms',cc:['Background','Arms','First pendulum','Last pendulum'],cl:['Background','Arms','Trails'],amt:'Pendulums',amtOpts:['1','2','3','5','8'],amt2:'Trail length',pals:[['Rainbow','#ff3c3c','#3c8cff'],['Ember','#ff5020','#ffb43c'],['Ice','#50c8ff','#aa78ff'],['Phosphor','#3cff78','#c8ff8c'],['Gold','#ffaa28','#ffe696'],['Rose','#ff50a0','#ffbedc'],['Ocean','#2878ff','#1edcd2'],['Mono','#788296','#fafaff']])card"));
