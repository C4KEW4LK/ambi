#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Spectrogram
// The spectrum over time, scrolling: pitch up the screen (across it when vertical), loudness as
// colour. Amount = scroll speed, amount2 = contrast.
class Spectrogram : public Effect {
  uint8_t* hist = nullptr;  // [long side][64]
  int L = 0, head = 0;
  float acc = 0;
  float cur[64];
  struct Pal { Col s[5]; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{{0, 0, 4}, {60, 10, 110}, {200, 40, 90}, {255, 150, 30}, {255, 250, 200}}},   // inferno
        {{{0, 2, 8}, {0, 40, 100}, {0, 140, 170}, {120, 230, 200}, {240, 255, 240}}},   // ocean
        {{{0, 3, 0}, {0, 50, 10}, {20, 140, 40}, {120, 240, 100}, {230, 255, 220}}},    // phosphor
        {{{0, 0, 6}, {40, 0, 160}, {0, 200, 120}, {255, 220, 0}, {255, 40, 40}}},       // rainbow
        {{{2, 0, 10}, {60, 20, 110}, {30, 140, 140}, {120, 210, 80}, {250, 230, 40}}},     // teal to yellow
        {{{0, 0, 6}, {20, 30, 120}, {80, 130, 255}, {190, 220, 255}, {255, 255, 255}}},    // ice
        {{{2, 0, 4}, {80, 0, 60}, {220, 40, 120}, {255, 160, 170}, {255, 240, 240}}},      // rose
        {{{0, 0, 0}, {40, 40, 46}, {110, 110, 120}, {190, 190, 200}, {255, 255, 255}}},    // mono
    };
    return P[i % NUM_PALETTES];
  }
 public:
  ~Spectrogram() { free(hist); }
  void release() override { free(hist); hist = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; L = w > h ? w : h; head = 0;
    free(hist);
    hist = (uint8_t*)calloc(L * 64, 1);
    for (int i = 0; i < 64; i++) cur[i] = 0;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!hist) return;
    const AudioFrame* A = heard(p);
    for (int i = 0; i < 64; i++) cur[i] = fmaxf(cur[i] * expf(-dt / 0.05f), A ? A->bands[i] : 0.f);
    acc += dt * 2.f * (8.f + 60.f * p.amount);  // columns per (real) second
    while (acc >= 1.f) {
      acc -= 1.f;
      head = (head + 1) % L;
      for (int i = 0; i < 64; i++) hist[head * 64 + i] = (uint8_t)(cur[i] * 255.f);
      for (int i = 0; i < 64; i++) cur[i] = A ? A->bands[i] : 0.f;
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.s[0]);
    if (!hist) return;
    if (!heard(p)) { noMic(out, W, H, p); return; }
    const float gam = 2.2f - 1.6f * p.amount2;
    const bool wide = W >= H;
    const int S = wide ? H : W;  // pitch axis
    for (int t = 0; t < L; t++) {
      const uint8_t* col = hist + ((head - t + L) % L) * 64;
      for (int k = 0; k < S; k++) {
        float f = (k + 0.5f) / S * 63.f;
        int i = (int)f; float fr = f - i;
        float v = lerpf(col[i], col[i < 63 ? i + 1 : 63], fr) / 255.f;
        Col c = gradient(P.s, 5, powf(v, gam));
        int x, y;
        if (wide) { x = W - 1 - t; y = H - 1 - k; } else { x = k; y = H - 1 - t; }
        out[y * W + x] = toRGB(c);
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(spectrogram, fx::effect<fx::Spectrogram>("spectrogram", "Spectrogram")
    .group("sound", 20)
    .amount(30)
    .amount2(50)
    .fixedSpeed()
    .card(R"card(sound:1,noSpeed:1,cl:['Silence','Medium','Loud'],amt:'Scroll speed',amt2:'Contrast',pals:[['Inferno','#c8285a','#fffac8'],['Ocean','#008caa','#f0fff0'],['Phosphor','#148c28','#e6ffdc'],['Rainbow','#2800a0','#ff2828'],['Teal to yellow','#1e8c8c','#fae628'],['Ice','#5082ff','#ffffff'],['Rose','#dc2878','#fff0f0'],['Mono','#6e6e78','#ffffff']])card"));
