#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Ridge lines
// The spectrum drawn as a line, again and again, each newer one in front of and below the last,
// like a stack of hills that rolls back. Amount = number of lines, amount2 = height, flag = low
// notes in the middle (a symmetrical ridge).
class Ridges : public Effect {
  static const int MAXL = 40;
  float (*hist)[64] = nullptr;  // MAXL spectra, on the heap (PSRAM)
  int head = 0, n = 20;
  float acc = 0, cur[64];
  struct Pal { Col bg, line, back; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 0, 0}, {240, 240, 240}, {70, 70, 80}, false},     // white on black
        {{2, 0, 8}, {0, 240, 255}, {120, 0, 180}, false},      // neon
        {{6, 2, 10}, {255, 170, 60}, {120, 30, 90}, false},    // sunset
        {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, true},               // rainbow
        {{2, 1, 0}, {255, 170, 40}, {100, 50, 10}, false},     // amber
        {{0, 2, 0}, {80, 255, 120}, {20, 80, 30}, false},      // green
        {{0, 1, 4}, {170, 220, 255}, {30, 60, 110}, false},    // ice
        {{4, 0, 2}, {255, 120, 170}, {100, 20, 60}, false},    // rose
    };
    return P[i % NUM_PALETTES];
  }
 public:
  ~Ridges() { free(hist); }
  void release() override { free(hist); hist = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    if (!hist) hist = (float (*)[64])malloc(sizeof(float) * 64 * MAXL);
    if (hist) memset(hist, 0, sizeof(float) * 64 * MAXL);
    for (int i = 0; i < 64; i++) cur[i] = 0;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!hist) return;
    n = 8 + (int)(p.amount * (MAXL - 8));
    const AudioFrame* A = heard(p);
    for (int i = 0; i < 64; i++) cur[i] = fmaxf(cur[i] * expf(-dt / 0.06f), A ? A->bands[i] : 0.f);
    acc += dt * 2.f * 9.f;  // new lines per (real) second
    while (acc >= 1.f) {
      acc -= 1.f;
      head = (head + 1) % MAXL;
      for (int i = 0; i < 64; i++) hist[head][i] = cur[i];
      for (int i = 0; i < 64; i++) cur[i] = A ? A->bands[i] : 0.f;
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg);
    if (!hist) return;
    if (!heard(p)) { noMic(out, W, H, p); return; }
    const float top = H * 0.22f, bottom = H - 2.f, sp = (bottom - top) / (n - 1);
    const float amp = H * (0.12f + 0.35f * p.amount2), scroll = acc;  // lines glide between steps
    const float margin = W * 0.12f;
    for (int k = n - 1; k >= 0; k--) {  // back (oldest, top) to front (newest, bottom)
      const float* b = hist[(head - k + MAXL) % MAXL];
      const float base = bottom - (k + scroll) * sp;
      if (base < top - sp) continue;
      float depth = (k + scroll) / n;
      Col c = P.rainbow ? hueCol(depth * 0.8f + T * 0.02f) : mix(P.line, P.back, depth);
      float prevY = 0;
      for (int x = 0; x < W; x++) {
        float t = (x + 0.5f - margin) / (W - 2.f * margin);
        float taper = smoothstepf(0.f, 0.2f, t) * smoothstepf(1.f, 0.8f, t);
        float v = 0;
        if (t > 0 && t < 1) v = p.flag ? bandAt(b, fabsf(t - 0.5f) * 1.7f) : bandAt(b, t * 0.85f);
        float y = base - v * amp * taper - 0.6f * taper;
        // hide what's behind: fill under this line down to its base
        for (int yy = (int)ceilf(y + 0.5f); yy <= (int)base + 1 && yy < H; yy++) if (yy >= 0) out[yy * W + x] = toRGB(P.bg);
        // the line, joined up steeply where it climbs
        float y0 = x ? fminf(prevY, y) : y, y1 = x ? fmaxf(prevY, y) : y;
        for (int yy = (int)floorf(y0); yy <= (int)floorf(y1); yy++) blendPx(out, W, H, x, yy, c, 1.f);
        prevY = y;
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(ridges, fx::effect<fx::Ridges>("ridges", "Ridge lines")
    .group("sound", 50)
    .amount(40)
    .amount2(50)
    .flag(1)
    .fixedSpeed()
    .card(R"card(sound:1,noSpeed:1,tog2:'Low notes in the middle',cl:['Background','Far lines','Near lines'],amt:'Lines',amt2:'Height',pals:[['White on black','#464650','#f0f0f0'],['Neon','#7800b4','#00f0ff'],['Sunset','#781e5a','#ffaa3c'],['Rainbow','#ff3c3c','#3cc8ff'],['Amber','#64320a','#ffaa28'],['Green','#14501e','#50ff78'],['Ice','#1e3c6e','#aadcff'],['Rose','#64143c','#ff78aa']])card"));
