#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Clouds at sunset
class Clouds : public Effect {
  // cloud layers are smooth, so they are evaluated on a half-resolution grid and interpolated
  float* grid = nullptr;  // (gw x gh) x 2 layers x {density, lit}
  int gw = 0, gh = 0;
  struct Pal { Col top, mid, horizon, sun, lit, shade; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        // the horizon kept well below the sun's brightness, so the sun stands out against it
        {{30, 20, 70}, {170, 60, 80}, {210, 105, 50}, {255, 248, 215}, {255, 150, 90}, {70, 30, 70}},     // sunset
        {{10, 30, 90}, {100, 125, 200}, {215, 150, 115}, {255, 255, 240}, {255, 220, 200}, {90, 100, 150}},// morning
        {{40, 10, 60}, {140, 35, 115}, {205, 60, 100}, {255, 235, 225}, {255, 120, 170}, {50, 15, 60}},   // pink dusk
        {{20, 40, 100}, {70, 125, 210}, {125, 175, 235}, {255, 255, 245}, {250, 250, 255}, {130, 150, 190}},// day
        {{40, 60, 120}, {180, 130, 110}, {230, 150, 70}, {255, 250, 220}, {255, 200, 120}, {110, 80, 90}},  // golden hour
        {{20, 24, 34}, {60, 70, 85}, {120, 120, 120}, {240, 240, 230}, {200, 200, 195}, {40, 44, 55}},     // stormy
        {{4, 4, 20}, {30, 30, 70}, {60, 60, 110}, {230, 235, 255}, {170, 180, 220}, {20, 22, 50}},         // moonlit
        {{0, 90, 180}, {40, 170, 230}, {150, 220, 240}, {255, 255, 240}, {255, 255, 255}, {120, 160, 200}},// tropical
    };
    return P[i % NUM_PALETTES];
  }
  static float fbm(float x, float y) {
    return 0.55f * noise2(x, y) + 0.3f * noise2(x * 2.1f + 7.f, y * 2.1f) + 0.15f * noise2(x * 4.3f + 3.f, y * 4.3f);
  }
 public:
  ~Clouds() { free(grid); }
  void release() override { free(grid); grid = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    gw = w / 2 + 2; gh = h / 2 + 2;
    free(grid); grid = (float*)calloc(gw * gh * 4, sizeof(float));
  }
  void step(float dt, const Params&) override { T += dt; }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    float cover = 0.62f - 0.25f * p.amount;  // lower threshold = more cloud
    for (int gy = 0; gy < gh; gy++)
      for (int gx = 0; gx < gw; gx++) {
        float x = gx * 2.f, y = gy * 2.f;
        for (int L = 0; L < 2; L++) {
          float sc = L ? 0.022f : 0.035f, spd = L ? 0.6f : 0.25f;
          float u = (x + T * W * 0.01f * spd * (L ? 1.f : 0.5f)) * sc, v = y * sc * 2.2f + L * 10.f;
          float n = fbm(u, v);
          float dens = smoothstepf(cover, cover + 0.18f, n) * (L ? 1.f : 0.7f);
          float lit = 0.f;
          if (dens > 0.f) {
            float below = fbm(u, v + sc * 2.2f * 2.f);  // thinner just below = edge lit by the low sun
            lit = clampf((n - below) * 6.f + 0.4f + (y / H) * 0.5f, 0.f, 1.f);
          }
          float* g = grid + ((gy * gw + gx) * 2 + L) * 2;
          g[0] = dens; g[1] = lit;
        }
      }
    float sunX = W * 0.68f, sunY = H * 0.80f, sunR = H * 0.11f;
    for (int y = 0; y < H; y++) {
      float vy = (float)y / H;
      Col sky = vy < 0.6f ? mix(P.top, P.mid, vy / 0.6f) : mix(P.mid, P.horizon, (vy - 0.6f) / 0.4f);
      int gy = y >> 1;
      float fy = (y & 1) * 0.5f;
      for (int x = 0; x < W; x++) {
        float dx = x + 0.5f - sunX, dy = y + 0.5f - sunY, d = sqrtf(dx * dx + dy * dy);
        Col c = add(sky, mul(P.sun, 0.18f * expf(-d / (H * 0.22f))));  // a soft glow, kept dim
        if (d < sunR + 1.f) c = mix(c, P.sun, clampf(sunR + 0.5f - d, 0.f, 1.f));  // the disc, at full brightness
        int gx = x >> 1;
        float fx = (x & 1) * 0.5f;
        for (int L = 0; L < 2; L++) {
          const float* g00 = grid + ((gy * gw + gx) * 2 + L) * 2;
          const float* g10 = g00 + 4;
          const float* g01 = g00 + gw * 4;
          const float* g11 = g01 + 4;
          float dens = lerpf(lerpf(g00[0], g10[0], fx), lerpf(g01[0], g11[0], fx), fy);
          if (dens <= 0.f) continue;
          float lit = lerpf(lerpf(g00[1], g10[1], fx), lerpf(g01[1], g11[1], fx), fy);
          c = mix(c, mix(P.shade, P.lit, lit), dens);
        }
        out[y * W + x] = toRGB(c);
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(clouds, fx::effect<fx::Clouds>("clouds", "Sunset clouds")
    .group("sky", 80)
    .card(R"card(cl:['Shadows','Clouds','Sunlit edges'],amt:'Cloud cover',pals:[['Sunset','#aa3c50','#d26932'],['Morning','#647dc8','#d79673'],['Pink dusk','#8c2373','#cd3c64'],['Day','#467dd2','#7dafeb'],['Golden hour','#b4826e','#e69646'],['Stormy','#3c4655','#787878'],['Moonlit','#1e1e46','#3c3c6e'],['Tropical','#28aae6','#96dcf0']])card"));
