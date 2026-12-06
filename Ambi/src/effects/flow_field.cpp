#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Flow field
// Thousands of specks drift along slowly changing, swirling currents, leaving silky trails.
// Amount = number of specks, amount2 = trail length.
class FlowField : public Effect {
  static const int MAXP = 2000;
  struct Pt { float x, y, age, life; uint8_t hue; };
  Pt* pt = nullptr;
  float* cv = nullptr;  // trail canvas: r, g, b planes
  float *gvx = nullptr, *gvy = nullptr;
  int n = 0, gxn = 0, gyn = 0;
  float gs = 8.f;
  struct Pal { Col bg, a, b; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{1, 1, 4}, {0, 0, 0}, {0, 0, 0}, true},                 // rainbow
        {{0, 2, 8}, {20, 80, 220}, {140, 240, 255}, false},      // ocean
        {{4, 1, 0}, {200, 40, 0}, {255, 200, 80}, false},        // ember
        {{3, 3, 5}, {180, 170, 160}, {255, 250, 240}, false},    // silk
        {{0, 3, 1}, {30, 130, 40}, {200, 255, 140}, false},   // forest
        {{3, 0, 6}, {110, 30, 220}, {255, 160, 240}, false},  // violet
        {{3, 2, 0}, {170, 100, 0}, {255, 240, 170}, false},   // gold
        {{3, 0, 5}, {255, 0, 160}, {0, 230, 255}, false},     // neon
    };
    return P[i % NUM_PALETTES];
  }
  void respawn(Pt& q) { q.x = rng.f() * W; q.y = rng.f() * H; q.age = 0; q.life = 3.f + 6.f * rng.f(); q.hue = rng.next() & 255; }
  void vel(float x, float y, float& u, float& v) const {
    float fx = clampf(x / gs, 0.f, gxn - 1.001f), fy = clampf(y / gs, 0.f, gyn - 1.001f);
    int ix = (int)fx, iy = (int)fy; fx -= ix; fy -= iy;
    int k = iy * gxn + ix;
    u = lerpf(lerpf(gvx[k], gvx[k + 1], fx), lerpf(gvx[k + gxn], gvx[k + gxn + 1], fx), fy);
    v = lerpf(lerpf(gvy[k], gvy[k + 1], fx), lerpf(gvy[k + gxn], gvy[k + gxn + 1], fx), fy);
  }
  float psi(float x, float y) const {  // stream function: its curl is the (swirling, incompressible) flow
    float s = 1.f / fminf(W, H);
    return noise2(x * s * 2.2f + T * 0.05f, y * s * 2.2f - T * 0.03f) + 0.5f * noise2(x * s * 5.f - T * 0.08f, y * s * 5.f + 11.f);
  }
 public:
  ~FlowField() { free(pt); free(cv); }
  void release() override { free(pt); free(cv); pt = nullptr; cv = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = rng.f() * 100.f;
    gxn = (int)(w / gs) + 2; gyn = (int)(h / gs) + 2;
    free(pt); free(cv);
    pt = (Pt*)malloc(sizeof(Pt) * MAXP);
    cv = (float*)calloc(3 * w * h + 2 * gxn * gyn, sizeof(float));
    if (!pt || !cv) return;
    gvx = cv + 3 * w * h; gvy = gvx + gxn * gyn;
    for (int i = 0; i < MAXP; i++) { respawn(pt[i]); pt[i].age = rng.f() * pt[i].life; }
  }
  int customBase() const override { return 1; }  // custom colours recolour the Ocean palette (dark to bright)
  void step(float dt, const Params& p) override {
    T += dt;
    if (!pt || !cv) return;
    n = 100 + (int)(p.amount * (MAXP - 100));
    const float amp = 0.17f * fminf(W, H) * fminf(W, H), e = 0.5f;  // currents of about a third of the screen a second
    for (int j = 0; j < gyn; j++)
      for (int i = 0; i < gxn; i++) {
        float x = i * gs, y = j * gs;
        gvx[j * gxn + i] = (psi(x, y + e) - psi(x, y - e)) / (2.f * e) * amp;
        gvy[j * gxn + i] = -(psi(x + e, y) - psi(x - e, y)) / (2.f * e) * amp;
      }
    const float tau = 0.25f + 4.f * p.amount2 * p.amount2, keep = expf(-dt / tau);
    const int WH = W * H;
    for (int i = 0; i < 3 * WH; i++) cv[i] *= keep;
    const Pal& P = pal(p.palette);
    const float dep = 2.5f * dt / (0.3f + 0.7f * sqrtf(n / (float)MAXP)) / (0.4f + tau);  // about as bright whatever the trail length
    for (int i = 0; i < n; i++) {
      Pt& q = pt[i];
      float u, v; vel(q.x, q.y, u, v);
      q.x += u * dt; q.y += v * dt; q.age += dt;
      if (q.age > q.life || q.x < -1 || q.y < -1 || q.x > W + 1 || q.y > H + 1) { respawn(q); continue; }
      float a = dep * smoothstepf(0.f, 0.6f, q.age) * (1.f - smoothstepf(q.life - 0.8f, q.life, q.age));
      Col c = P.rainbow ? hueCol(atan2f(v, u) / 6.2832f + T * 0.01f) : mix(P.a, P.b, q.hue / 255.f);
      int x0 = (int)floorf(q.x - 0.5f), y0 = (int)floorf(q.y - 0.5f);
      float fx = q.x - 0.5f - x0, fy = q.y - 0.5f - y0;
      for (int k = 0; k < 4; k++) {
        int x = x0 + (k & 1), y = y0 + (k >> 1);
        if (x < 0 || y < 0 || x >= W || y >= H) continue;
        float w = a * ((k & 1) ? fx : 1.f - fx) * ((k >> 1) ? fy : 1.f - fy);
        int o = y * W + x;
        cv[o] += c.r * w; cv[WH + o] += c.g * w; cv[2 * WH + o] += c.b * w;
      }
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    const int WH = W * H;
    for (int i = 0; i < WH; i++) {
      Col c = P.bg;
      if (cv) {  // soft roll-off so bright crossings don't clip
        c.r += 255.f * (1.f - expf(-cv[i] / 200.f));
        c.g += 255.f * (1.f - expf(-cv[WH + i] / 200.f));
        c.b += 255.f * (1.f - expf(-cv[2 * WH + i] / 200.f));
      }
      out[i] = toRGB(c);
    }
  }
};

}  // namespace fx

FX_REGISTER(flowfield, fx::effect<fx::FlowField>("flowfield", "Flow field")
    .group("science", 70)
    .amount(60)
    .card(R"card(cl:['Background','Slow','Fast'],amt:'Specks',amt2:'Trail length',pals:[['Rainbow','#ff3c3c','#3cc8ff'],['Ocean','#1450dc','#8cf0ff'],['Ember','#c82800','#ffc850'],['Silk','#b4aaa0','#fffaf0'],['Forest','#1e8228','#c8ff8c'],['Violet','#6e1edc','#ffa0f0'],['Gold','#aa6400','#fff0aa'],['Neon','#ff00a0','#00e6ff']])card"));
