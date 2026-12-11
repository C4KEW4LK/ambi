#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Oscilloscope
// The sound wave itself, with a phosphor glow that lingers. Amount = style (line, mirrored,
// circle), amount2 = afterglow.
class Scope : public Effect {
  float* cv = nullptr;
  uint32_t lastSeq = 0;
  struct Pal { Col lo, hi; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 90, 30}, {170, 255, 170}, false},    // green phosphor
        {{120, 40, 0}, {255, 220, 140}, false},   // amber
        {{120, 0, 160}, {120, 240, 255}, false},  // neon
        {{0, 0, 0}, {0, 0, 0}, true},             // rainbow
{{0, 40, 140}, {150, 220, 255}, false}, {{120, 0, 10}, {255, 170, 150}, false}, {{60, 60, 70}, {255, 255, 255}, false}, {{120, 0, 70}, {255, 170, 230}, false}
    };
    return P[i % NUM_PALETTES];
  }
  void line(float x0, float y0, float x1, float y1, float a) {
    float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
    int n = (int)(len * 1.5f) + 1;
    for (int i = 0; i <= n; i++) {
      float t = (float)i / n, x = x0 + dx * t - 0.5f, y = y0 + dy * t - 0.5f;
      int xi = (int)floorf(x), yi = (int)floorf(y);
      float fx = x - xi, fy = y - yi;
      for (int k = 0; k < 4; k++) {
        int X = xi + (k & 1), Y = yi + (k >> 1);
        if (X < 0 || Y < 0 || X >= W || Y >= H) continue;
        cv[Y * W + X] += a / 1.5f * ((k & 1) ? fx : 1.f - fx) * ((k >> 1) ? fy : 1.f - fy);
      }
    }
  }
 public:
  ~Scope() { free(cv); }
  void release() override { free(cv); cv = nullptr; }
  void reset(int w, int h) override { W = w; H = h; T = 0; free(cv); cv = (float*)calloc(w * h, sizeof(float)); }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!cv) return;
    const float keep = expf(-dt / (0.01f + 0.4f * p.amount2 * p.amount2));
    for (int i = 0; i < W * H; i++) cv[i] *= keep;
    const AudioFrame* A = heard(p);
    if (A && A->seq == lastSeq) return;
    if (A) lastSeq = A->seq;
    const int style = optIndex(p.amount, 3);
    const float* w = A ? A->wave : nullptr;
    const int NW = AudioFrame::NW;
    const float a = 0.9f;
    if (style == 2) {  // around a circle
      const float r0 = fminf(W, H) * 0.3f, k = fminf(W, H) * 0.17f;
      float px = 0, py = 0;
      for (int i = 0; i <= NW; i++) {
        float ang = (float)i / NW * 6.2832f - 1.5708f, v = w ? w[i % NW] : 0.f, r = r0 + v * k;
        float x = W * 0.5f + cosf(ang) * r, y = H * 0.5f + sinf(ang) * r;
        if (i) line(px, py, x, y, a);
        px = x; py = y;
      }
    } else {
      const float amp = (style == 1 ? 0.45f : 0.45f) * H, mid = H * 0.5f;
      float px = 0, py = 0;
      for (int x = 0; x < W; x++) {
        float t = (float)x / (W - 1) * (NW - 1);
        int i = (int)t; float f = t - i;
        float v = w ? lerpf(w[i], w[i + 1 < NW ? i + 1 : i], f) : 0.f;
        float y = mid - v * amp;
        if (x) {
          line(px, py, x + 0.5f, y, a);
          if (style == 1) line(px, 2.f * mid - py, x + 0.5f, 2.f * mid - y, a);
        }
        px = x + 0.5f; py = y;
      }
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        int o = y * W + x;
        Col c = {1, 2, 2};
        // a faint graticule
        if ((x % 16 == 0 || y % 16 == 0) && !(x == 0 && y == 0)) c = {6, 10, 8};
        if (cv) {
          float v = 1.f - expf(-cv[o] * 1.2f);
          Col k = P.rainbow ? hueCol((float)x / W * 0.8f + T * 0.02f) : mix(P.lo, P.hi, v);
          c = add(c, mul(k, v));
        }
        out[o] = toRGB(c);
      }
    if (!heard(p)) noMic(out, W, H, p);
  }
};

}  // namespace fx

FX_REGISTER(scope, fx::effect<fx::Scope>("scope", "Oscilloscope")
    .smoothSmall()
    .group("sound", 30)
    .amount(0)
    .amount2(25)
    .fixedSpeed()
    .card(R"card(sound:1,noSpeed:1,cl:['Screen','Trace','Bright trace'],amt:'Style',amtOpts:['Line','Mirrored','Circle'],amt2:'Afterglow',pals:[['Green phosphor','#005a1e','#aaffaa'],['Amber','#782800','#ffdc8c'],['Neon','#7800a0','#78f0ff'],['Rainbow','#ff3c3c','#3cc8ff'],['Blue','#00288c','#96dcff'],['Red','#78000a','#ffaa96'],['White','#3c3c46','#ffffff'],['Pink','#780046','#ffaae6']])card"));
