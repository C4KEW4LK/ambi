#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Kaleidoscope
// A slowly flowing pattern seen through mirrors: folded into N mirrored wedges around the centre.
// Amount = number of mirrors (4..12), amount2 = zoom.
class Kaleidoscope : public Effect {
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][5] = {
        {{255, 40, 80}, {255, 200, 40}, {40, 220, 120}, {40, 120, 255}, {200, 50, 255}},  // spectrum
        {{20, 10, 60}, {120, 20, 160}, {230, 40, 120}, {255, 190, 60}, {255, 250, 220}},  // jewel
        {{10, 0, 0}, {150, 20, 0}, {255, 110, 0}, {255, 210, 80}, {255, 255, 220}},       // ember
        {{0, 10, 30}, {0, 80, 140}, {60, 200, 230}, {200, 250, 255}, {255, 255, 255}},    // ice
        {{5, 20, 5}, {30, 100, 30}, {120, 200, 60}, {230, 220, 90}, {255, 255, 200}},     // forest
        {{0, 10, 40}, {0, 90, 170}, {0, 200, 200}, {140, 255, 220}, {240, 255, 255}},     // ocean
        {{30, 0, 40}, {180, 20, 90}, {255, 90, 60}, {255, 190, 60}, {255, 245, 200}},     // sunset
        {{255, 0, 160}, {120, 0, 255}, {0, 220, 255}, {0, 255, 140}, {255, 240, 0}},      // neon
    };
    return P[i % NUM_PALETTES];
  }
 float *rad = nullptr, *ang = nullptr;  // per-pixel distance and angle from the centre (computed once)
 public:
  ~Kaleidoscope() { free(rad); free(ang); }
  void release() override { free(rad); free(ang); rad = ang = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    free(rad); free(ang);
    rad = (float*)malloc(sizeof(float) * w * h); ang = (float*)malloc(sizeof(float) * w * h);
    for (int y = 0; y < h; y++)
      for (int x = 0; x < w; x++) {
        float dx = x + 0.5f - w * 0.5f, dy = y + 0.5f - h * 0.5f;
        rad[y * w + x] = sqrtf(dx * dx + dy * dy); ang[y * w + x] = atan2f(dy, dx);
      }
  }
  int customBase() const override { return 2; }  // custom colours recolour the Ember palette (dark to bright)
  void step(float dt, const Params&) override { T += dt; }
  void draw(RGB* out, const Params& p) override {
    const Col* P = pal(p.palette);
    int n = 4 + 2 * (int)(p.amount * 4.f + 0.5f);   // 4, 6, 8, 10, 12 mirrors
    float wedge = 3.14159f / n;
    float zoom = (0.05f + 0.10f * (1.f - p.amount2)) * 64.f / (W < H ? W : H);
    float rot = T * 0.05f;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        float r = rad[y * W + x];
        float a = ang[y * W + x] + rot;
        // fold the angle into one mirrored wedge
        a = fmodf(a, 2.f * wedge); if (a < 0) a += 2.f * wedge;
        if (a > wedge) a = 2.f * wedge - a;
        float u = r * fcos(a) * zoom, v = r * fsin(a) * zoom;
        float f = fbm2(u + T * 0.13f, v - T * 0.09f, 2) * 0.6f + 0.4f * (0.5f + 0.5f * fsin(u * 2.f + v * 1.3f + T * 0.4f));
        // stretch the values (they bunch round the middle) so the whole palette shows, light to dark
        f = clampf(0.5f + (f - 0.5f) * 2.6f, 0.f, 1.f);
        // dark seams between the pieces of glass, like the lead in a window
        const float seam = fabsf(fsin(u * 3.1f - v * 2.3f + T * 0.21f) * fsin(v * 2.7f + u * 0.9f - T * 0.17f));
        const float lum = 0.12f + 0.88f * smoothstepf(0.04f, 0.3f, seam);
        out[y * W + x] = toRGB(mul(gradient(P, 5, f), lum));
      }
  }
};

}  // namespace fx

FX_REGISTER(kaleido, fx::effect<fx::Kaleidoscope>("kaleido", "Kaleidoscope")
    .group("maths", 20)
    .card(R"card(cl:['Shadows','Middle','Highlights'],amt:'Mirrors',amtOpts:['4','6','8','10','12'],amt2:'Zoom',pals:[['Spectrum','#ff2850','#2878ff'],['Jewel','#781ea0','#ffbe3c'],['Ember','#961400','#ffd250'],['Ice','#00508c','#c8faff'],['Forest','#1e641e','#e6dc5a'],['Ocean','#005aaa','#8cffdc'],['Sunset','#b4145a','#ffbe3c'],['Neon','#ff00a0','#00dcff']])card"));
