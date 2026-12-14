#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Hypnotic spiral
// A spinning spiral of stripes. Amount = arms, amount2 = tightness, amount3 = shape (spiral, zooming
// spiral, pinwheel, rings), flag = hard stripes of two colours (off: the colours blended round),
// flag2 = reverse, flag3 = dark centre.
// Each pixel's angle (in turns) and distance from the centre are worked out once, at reset; a frame is
// then a multiply-add and a colour lookup per pixel. The stripe value v steps by a whole number when the
// angle wraps round, so the stripes join up seamlessly.
class HypnoticSpiral : public Effect {
  float* ang = nullptr;  // turns, 0..1
  float* rad = nullptr;  // pixels from the centre
  float* lrad = nullptr; // log of that
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {
        {{255, 255, 255}, {0, 0, 0}, {128, 128, 128}},     // hypnotic: black and white
        {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}},           // rainbow (drawn as hues)
        {{255, 30, 40}, {255, 255, 255}, {255, 140, 150}}, // candy cane
        {{255, 0, 200}, {0, 230, 255}, {170, 255, 0}},     // neon
        {{0, 60, 200}, {0, 220, 230}, {10, 20, 60}},       // ocean
        {{255, 50, 0}, {255, 200, 40}, {90, 0, 0}},        // fire
        {{160, 60, 255}, {20, 0, 50}, {255, 120, 230}},    // violet
        {{255, 190, 60}, {40, 20, 0}, {255, 240, 190}},    // gold
    };
    return P[i % NUM_PALETTES];
  }

 public:
  ~HypnoticSpiral() { release(); }
  void release() override { free(ang); free(rad); free(lrad); ang = rad = lrad = nullptr; }
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override {
    release();
    W = w; H = h; T = 0;
    ang = (float*)malloc(sizeof(float) * W * H);
    rad = (float*)malloc(sizeof(float) * W * H);
    lrad = (float*)malloc(sizeof(float) * W * H);
    if (!ang || !rad || !lrad) { release(); return; }
    const float s = 64.f / (W < H ? W : H);  // distances as on a 64 px high panel
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        const float dx = x + 0.5f - W * 0.5f, dy = y + 0.5f - H * 0.5f;
        float a = fastAtan2(dy, dx) * 0.15915494f;
        if (a < 0) a += 1.f;
        const float r = sqrtf(dx * dx + dy * dy) * s;
        ang[y * W + x] = a; rad[y * W + x] = r; lrad[y * W + x] = logf(r > 0.5f ? r : 0.5f);
      }
  }
  void step(float dt, const Params&) override { T += dt; }
  void draw(RGB* out, const Params& p) override {
    if (!ang) return;
    static const int ARMS[7] = {1, 2, 3, 4, 5, 6, 8};
    const int arms = ARMS[optIndex(p.amount, 7)];
    const int shape = optIndex(p.amount3, 4);
    const float tight = 0.3f + 1.7f * p.amount2;  // more stripes towards 100
    const float dir = p.flag2 ? -1.f : 1.f;
    const float ph = T * 0.5f * dir;  // stripes a second passing a point, at 1x
    const bool rainbow = !p.direct && p.palette % NUM_PALETTES == 1, hard = p.flag;
    Col C[3];
    for (int k = 0; k < 3; k++) C[k] = p.direct ? directCol(p, k) : pal(p.palette)[k];
    // one stripe period, 0..1, as colours: two hard stripes with soft edges, or the three blended round
    Col lut[65];
    for (int i = 0; i <= 64; i++) {
      const float u = i / 64.f;
      if (rainbow) lut[i] = hueCol(u);  // (rainbow with hard stripes is coloured per pixel below)
      else if (hard) {
        const float e = smoothstepf(0.44f, 0.5f, u) - smoothstepf(0.94f, 1.f, u);  // 0: first colour, 1: second
        lut[i] = mix(C[0], C[1], e);
      } else {
        const float q = u * 3.f;
        const int k = (int)q;
        lut[i] = mix(C[k % 3], C[(k + 1) % 3], q - k);
      }
    }
    // how stripes run: v = turns x arms + distance term - time
    float ka = 0, kr = 0, kl = 0;
    switch (shape) {
      case 0: ka = (float)arms; kr = tight * 0.06f; break;  // spiral: evenly spaced coils
      case 1: ka = (float)arms; kl = tight * 1.2f; break;   // zooming spiral: coils closer towards the middle
      case 2: ka = (float)arms * 2.f; kr = tight * 0.012f; break;  // pinwheel: curved spokes
      default: kr = tight * 0.08f; break;                   // rings
    }
    const bool darkMid = p.flag3;
    for (int i = 0; i < W * H; i++) {
      float v = ang[i] * ka + rad[i] * kr + lrad[i] * kl - ph;
      v -= floorf(v);
      Col c;
      if (rainbow && hard) {
        const float e = smoothstepf(0.44f, 0.5f, v) - smoothstepf(0.94f, 1.f, v);
        c = mul(hueCol(ang[i] + T * 0.05f), 1.f - e);
      } else {
        const float li = v * 64.f;
        const int i0 = (int)li;
        c = i0 >= 64 ? lut[64] : mix(lut[i0], lut[i0 + 1], li - i0);
      }
      if (darkMid && rad[i] < 8.f) c = mul(c, rad[i] * 0.125f);
      out[i] = toRGB(c);
    }
  }
};

}  // namespace fx

FX_REGISTER(hypnotic_spiral, fx::effect<fx::HypnoticSpiral>("hypnoticspiral", "Hypnotic spiral")
    .group("maths", 105)
    .amount(17)
    .amount2(40)
    .amount3(0)
    .flag(1)
    .flag3(1)
    .card(R"card(tog2:'Hard stripes',tog3:'Reverse',tog4:'Dark centre',cc:['Colour 1','Colour 2','Colour 3'],cl:['Colour 1','Colour 2','Colour 3'],amt:'Arms',amtOpts:['1','2','3','4','5','6','8'],amt2:'Tightness',amt3:'Shape',amt3Opts:['Spiral','Zooming spiral','Pinwheel','Rings'],pals:[['Hypnotic','#000000','#ffffff'],['Rainbow','#ff0000','#0000ff'],['Candy cane','#ff1e28','#ffffff'],['Neon','#ff00c8','#00e6ff'],['Ocean','#003cc8','#00dce6'],['Fire','#ff3200','#ffc828'],['Violet','#140032','#a03cff'],['Gold','#281400','#ffbe3c']])card"));
