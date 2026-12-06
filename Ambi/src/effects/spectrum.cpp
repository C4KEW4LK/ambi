#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Spectrum bars
// Amount = style (bars, LED segments, mirrored, low notes in the middle), amount2 = number of
// bars, flag = falling peak markers.
class Spectrum : public Effect {
  float val[64], pk[64], pkv[64];
  int n = 32;
  struct Pal { Col bg, a, b, c; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{2, 2, 6}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, true},                        // rainbow (by pitch)
        {{1, 3, 1}, {30, 220, 60}, {255, 220, 30}, {255, 40, 20}, false},          // VU (green, yellow, red)
        {{4, 0, 0}, {150, 10, 0}, {255, 120, 10}, {255, 240, 160}, false},         // fire
        {{0, 2, 8}, {20, 60, 200}, {60, 200, 255}, {230, 250, 255}, false},        // ice
        {{3, 0, 6}, {255, 0, 160}, {160, 60, 255}, {0, 230, 255}, false},        // neon
        {{4, 0, 4}, {150, 20, 100}, {255, 100, 60}, {255, 220, 110}, false},      // sunset
        {{0, 2, 4}, {0, 80, 100}, {0, 200, 190}, {200, 255, 240}, false},         // ocean
        {{2, 2, 2}, {90, 90, 100}, {180, 180, 190}, {255, 255, 255}, false},      // mono
    };
    return P[i % NUM_PALETTES];
  }
  Col colour(const Pal& P, float band, float height) const {
    if (P.rainbow) return mul(hueCol(band * 0.8f), 0.9f);
    return height < 0.6f ? mix(P.a, P.b, height / 0.6f) : mix(P.b, P.c, (height - 0.6f) / 0.4f);
  }
 public:
  void reset(int w, int h) override { W = w; H = h; T = 0; for (int i = 0; i < 64; i++) val[i] = pk[i] = pkv[i] = 0; }
  int customBase() const override { return 2; }  // custom colours recolour the Fire palette (dark to bright)
  void step(float dt, const Params& p) override {
    T += dt;
    static const int NB[3] = {16, 32, 64};
    n = NB[optIndex(p.amount2, 3)];
    if (n > W) n = W;
    const AudioFrame* A = heard(p);
    float src[64];
    for (int i = 0; i < n; i++) {
      float s = 0;
      if (A) { int a = i * 64 / n, b = (i + 1) * 64 / n; for (int k = a; k < b; k++) s = fmaxf(s, A->bands[k]); }
      src[i] = s;
    }
    follow(val, src, n, dt, 0.09f);
    for (int i = 0; i < n; i++) {  // peaks hang, then fall faster and faster
      if (val[i] >= pk[i]) { pk[i] = val[i]; pkv[i] = -0.6f; }
      else { pkv[i] += dt * 3.f; if (pkv[i] > 0) pk[i] -= pkv[i] * dt; }
      if (pk[i] < 0) pk[i] = 0;
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg);
    if (!heard(p)) { noMic(out, W, H, p); return; }
    const int style = optIndex(p.amount, 4);
    const float bw = (float)W / n;
    const int gap = bw >= 3.f ? 1 : 0;
    for (int i = 0; i < n; i++) {
      // "low notes in the middle": the bars mirror out from the centre
      int bi = i;
      if (style == 3) { int half = n / 2; bi = i < half ? (half - 1 - i) * 2 : (i - half) * 2; if (bi >= n) bi = n - 1; }
      const float v = val[bi], band = (float)bi / n;
      const int x0 = (int)(i * bw), x1 = (int)((i + 1) * bw) - gap;
      for (int x = x0; x < x1 && x < W; x++) {
        if (style == 2) {  // mirrored about the middle
          float hh = v * H * 0.5f;
          for (int y = 0; y < H; y++) {
            float d = fabsf(y + 0.5f - H * 0.5f);
            float a = clampf(hh - d + 0.5f, 0.f, 1.f);
            if (a > 0) blendPx(out, W, H, x, y, colour(P, band, d / (H * 0.5f)), a);
          }
        } else {
          float hh = v * H;
          for (int y = H - 1; y >= 0; y--) {
            float fromBottom = H - 1 - y;
            float a = clampf(hh - fromBottom, 0.f, 1.f);
            if (a <= 0) break;
            if (style == 1 && (y % 3) == 0) continue;  // LED segments
            blendPx(out, W, H, x, y, colour(P, band, fromBottom / H), a);
          }
        }
      }
      if (p.flag && style != 2) {
        int y = H - 1 - (int)(pk[bi] * (H - 1));
        for (int x = x0; x < x1 && x < W; x++) blendPx(out, W, H, x, y, {255, 255, 255}, 0.8f);
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(spectrum, fx::effect<fx::Spectrum>("spectrum", "Spectrum")
    .group("sound", 10)
    .amount(0)
    .amount2(50)
    .flag(1)
    .fixedSpeed()
    .card(R"card(sound:1,noSpeed:1,tog2:'Falling peak markers',cl:['Background','Quiet','Loud'],amt:'Style',amtOpts:['Bars','LED segments','Mirrored','Low notes in the middle'],amt2:'Bars',amt2Opts:['16','32','64'],pals:[['Rainbow','#ff3c3c','#3cc8ff'],['VU','#1edc3c','#ff2814'],['Fire','#960a00','#fff0a0'],['Ice','#143cc8','#e6faff'],['Neon','#ff00a0','#00e6ff'],['Sunset','#961e64','#ffdc6e'],['Ocean','#005064','#c8fff0'],['Mono','#5a5a64','#ffffff']])card"));
