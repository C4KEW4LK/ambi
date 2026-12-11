#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Lissajous figures
// A dot tracing x = sin(a t + d), y = sin(b t) with a fading tail; the phase d drifts so the figure
// seems to turn in 3D, and every so often it moves on to another ratio. Amount = tail length,
// amount2 = phase drift, flag = rail (the whole figure drawn faintly, the dot running along it).
class Lissajous : public Effect {
  static const int NR = 8;
  float th = 0, dl = 0, figT = 0;
  int fig = 0;
  struct Pal { Col bg, tail0, tail1, head; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 0, 4}, {255, 60, 160}, {60, 200, 255}, {255, 255, 255}, true},   // spectrum
        {{0, 4, 0}, {0, 90, 30}, {60, 255, 120}, {220, 255, 220}, false},     // oscilloscope
        {{6, 2, 0}, {150, 30, 0}, {255, 170, 40}, {255, 245, 200}, false},    // amber
        {{2, 0, 8}, {90, 40, 255}, {255, 90, 200}, {255, 230, 255}, false},   // violet
        {{0, 1, 6}, {20, 50, 140}, {100, 200, 255}, {240, 250, 255}, false},   // ice
        {{4, 0, 2}, {120, 10, 50}, {255, 90, 150}, {255, 230, 240}, false},    // rose
        {{3, 2, 0}, {110, 70, 0}, {255, 210, 60}, {255, 250, 220}, false},     // gold
        {{0, 3, 3}, {0, 80, 80}, {40, 240, 200}, {220, 255, 250}, false},      // teal
    };
    return P[i % NUM_PALETTES];
  }
  static void ratio(int f, float& a, float& b) {
    static const uint8_t R[NR][2] = {{1, 2}, {3, 2}, {3, 4}, {5, 4}, {1, 3}, {5, 6}, {2, 3}, {4, 5}};
    a = R[f % NR][0]; b = R[f % NR][1];
  }
  void pos(float t, float a, float b, float& x, float& y) const {
    x = W * 0.5f + (W * 0.5f - 3.f) * fsin(a * t + dl);
    y = H * 0.5f + (H * 0.5f - 3.f) * fsin(b * t);
  }
 public:
  void reset(int w, int h) override { W = w; H = h; T = 0; th = 0; dl = 0.3f; figT = 0; fig = 0; }
  void step(float dt, const Params& p) override {
    T += dt; th += dt * 1.1f; figT += dt;
    dl += dt * 0.25f * p.amount2;
    if (figT > 45.f) { figT = 0; fig = (fig + 1) % NR; }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg);
    float a, b;
    ratio(fig, a, b);
    const float fade = fminf(clampf(figT / 1.5f, 0.f, 1.f), clampf((45.f - figT) / 1.5f, 0.f, 1.f));
    if (p.flag) {  // rail: the whole closed figure
      const int n = 700;
      float px, py; pos(0, a, b, px, py);
      for (int i = 1; i <= n; i++) {
        float x, y; pos(6.2832f * i / n, a, b, x, y);
        Col c = P.rainbow ? hueCol((float)i / n + T * 0.02f) : P.tail0;
        blendLine(out, W, H, px, py, x, y, mul(c, 0.5f), 0.45f * fade);
        px = x; py = y;
      }
    }
    // tail: the path over the last stretch of time, fading out
    const float len = (p.flag ? 0.4f : 0.8f) + p.amount * (p.flag ? 2.f : 5.5f);
    const int n = (int)(len * 60.f) + 4;
    float px, py; pos(th, a, b, px, py);
    for (int i = 1; i <= n; i++) {
      float k = (float)i / n, x, y;
      pos(th - len * k, a, b, x, y);
      Col c = P.rainbow ? hueCol(th * 0.05f - k * 0.3f) : mix(P.tail1, P.tail0, k);
      float al = powf(1.f - k, 1.6f) * fade;
      softLine(out, W, H, px, py, x, y, c, al * 0.9f);
      px = x; py = y;
    }
    float hx, hy; pos(th, a, b, hx, hy);
    dot(out, W, H, hx, hy, 2.5f, P.rainbow ? hueCol(th * 0.05f) : P.tail1, 0.25f * fade, true);
    dot(out, W, H, hx, hy, 1.0f, P.head, fade, false);
  }
};

}  // namespace fx

FX_REGISTER(lissajous, fx::effect<fx::Lissajous>("lissajous", "Lissajous figures")
    .smoothSmall()
    .group("maths", 30)
    .card(R"card(tog2:'Rail (whole figure)',cl:['Background','Tail','Dot'],amt:'Tail length',amt2:'Phase drift',pals:[['Spectrum','#ff3ca0','#3cc8ff'],['Scope','#005a1e','#3cff78'],['Amber','#961e00','#ffaa28'],['Violet','#5a28ff','#ff5ac8'],['Ice','#14328c','#64c8ff'],['Rose','#780a32','#ff5a96'],['Gold','#6e4600','#ffd23c'],['Teal','#005050','#28f0c8']])card"));
