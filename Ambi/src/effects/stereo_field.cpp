#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Stereo field (sound)
// Left against right, as on a studio's phase scope: mono sound stands up straight, wide stereo
// spreads out. Amount = view (mid / side, left / right), amount2 = afterglow, flag = correlation meter.
class StereoField : public Effect {
  float* cv = nullptr;
  uint32_t lastSeq = 0;
  float corr = 0;
  struct Pal { Col lo, hi; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {{{0, 90, 30}, {170, 255, 170}, false}, {{120, 40, 0}, {255, 220, 140}, false}, {{120, 0, 160}, {120, 240, 255}, false}, {{0, 0, 0}, {0, 0, 0}, true}, {{0, 40, 140}, {150, 220, 255}, false}, {{120, 0, 10}, {255, 170, 150}, false}, {{60, 60, 70}, {255, 255, 255}, false}, {{120, 0, 70}, {255, 170, 230}, false}};
    return P[i % NUM_PALETTES];
  }
 public:
  ~StereoField() { free(cv); }
  void release() override { free(cv); cv = nullptr; }
  void reset(int w, int h) override { W = w; H = h; T = 0; free(cv); cv = (float*)calloc(W * H, sizeof(float)); }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!cv) return;
    const float keep = expf(-dt / (0.01f + 0.4f * p.amount2 * p.amount2));
    for (int i = 0; i < W * H; i++) cv[i] *= keep;
    const AudioFrame* A = heard(p);
    if (!A || A->seq == lastSeq) return;
    lastSeq = A->seq;
    const bool ms = optIndex(p.amount, 2) == 0;
    const float S = fminf(W, H) * 0.46f, cx = W * 0.5f, cy = H * 0.5f;
    float sl = 0, sr = 0, slr = 0;
    for (int i = 0; i < AudioFrame::NW; i++) {
      float l = A->xl[i], r = A->xr[i], x, y;
      sl += l * l; sr += r * r; slr += l * r;
      if (ms) { x = (l - r) * 0.7071f; y = (l + r) * 0.7071f; }
      else { x = l; y = r; }
      x = cx + x * S; y = cy - y * S;
      int xi = (int)x, yi = (int)y;
      if (xi >= 0 && yi >= 0 && xi < W && yi < H) cv[yi * W + xi] += 0.35f;
    }
    float c = (sl > 0 && sr > 0) ? slr / sqrtf(sl * sr) : 0.f;
    corr += (c - corr) * 0.2f;
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        int o = y * W + x;
        Col c = {1, 2, 2};
        // guide lines: the axes (and the diagonals of L and R)
        float dx = x + 0.5f - W * 0.5f, dy = y + 0.5f - H * 0.5f;
        if (fabsf(dx) < 0.5f || fabsf(dy) < 0.5f) c = {8, 10, 12};
        if (fabsf(fabsf(dx) - fabsf(dy)) < 0.5f && optIndex(p.amount, 2) == 0) c = {5, 6, 8};
        if (cv) {
          float v = 1.f - expf(-cv[o] * 1.2f);
          float r = sqrtf(dx * dx + dy * dy) / (fminf(W, H) * 0.5f);
          Col k = P.rainbow ? hueCol(0.6f - 0.6f * r) : mix(P.lo, P.hi, v);
          c = add(c, mul(k, v));
        }
        out[o] = toRGB(c);
      }
    if (p.flag) {  // correlation: -1 (out of phase) .. +1 (mono)
      const int y = H - 2;
      for (int x = 4; x < W - 4; x++) blendPx(out, W, H, x, y, {20, 20, 24}, 1.f);
      float pos = W * 0.5f + corr * (W * 0.5f - 4.f);
      int a = (int)fminf(W * 0.5f, pos), b = (int)fmaxf(W * 0.5f, pos);
      Col c = corr < 0 ? Col{255, 60, 40} : Col{60, 220, 90};
      for (int x = a; x <= b; x++) blendPx(out, W, H, x, y, c, 1.f);
      blendPx(out, W, H, W / 2, y - 1, {120, 120, 130}, 1.f);
    }
    if (!heard(p)) noMic(out, W, H, p);
  }
};

}  // namespace fx

FX_REGISTER(stereofield, fx::effect<fx::StereoField>("stereofield", "Stereo field")
    .group("sound", 110)
    .amount(0)
    .flag(1)
    .fixedSpeed()
    .card(R"card(sound:1,noSpeed:1,tog2:'Correlation meter',cl:['Screen','Trace','Bright trace'],amt:'View',amtOpts:['Mid / side','Left / right'],amt2:'Afterglow',pals:[['Green phosphor','#005a1e','#aaffaa'],['Amber','#782800','#ffdc8c'],['Neon','#7800a0','#78f0ff'],['Rainbow','#ff3c3c','#3cc8ff'],['Blue','#00288c','#96dcff'],['Red','#78000a','#ffaa96'],['White','#3c3c46','#ffffff'],['Pink','#780046','#ffaae6']])card"));
