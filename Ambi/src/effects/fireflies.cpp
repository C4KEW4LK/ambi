#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Fireflies
class Fireflies : public Effect {
  static const int MAXF = 40;
  struct Fly { float x, y, ph, rate, seed; };
  Fly f[MAXF];
  float syncT = 0, couple = 0;
  struct Pal { Col sky0, sky1, grass, glow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 3, 12}, {6, 22, 28}, {1, 6, 2}, {200, 255, 80}},     // summer night
        {{2, 0, 10}, {14, 6, 28}, {6, 4, 12}, {120, 220, 255}},   // blue fireflies
        {{6, 2, 2}, {24, 10, 6}, {10, 6, 2}, {255, 190, 70}},     // amber
        {{0, 4, 6}, {0, 20, 22}, {0, 12, 10}, {160, 255, 200}},   // mint
        {{4, 0, 6}, {20, 6, 22}, {8, 4, 8}, {255, 120, 200}},     // pink
        {{2, 2, 6}, {12, 12, 24}, {4, 8, 2}, {255, 230, 120}},    // gold
        {{4, 0, 0}, {20, 4, 4}, {8, 2, 2}, {255, 70, 40}},        // red
        {{0, 2, 8}, {10, 18, 36}, {2, 6, 4}, {230, 240, 255}},    // moonlit
    };
    return P[i % NUM_PALETTES];
  }
 public:
  void reset(int w, int h) override {
    W = w; H = h; T = 0; syncT = 0; couple = 0;
    for (auto& k : f) { k.x = rng.f() * W; k.y = H * (0.2f + 0.7f * rng.f()); k.ph = rng.f(); k.rate = 0.25f + 0.15f * rng.f(); k.seed = rng.f() * 100.f; }
  }
  void step(float dt, const Params& p) override {
    T += dt;
    // every so often the swarm drifts into sync, then slowly falls apart again
    syncT += dt;
    couple = 0.5f + 0.5f * fsin(syncT * 0.05f);
    couple = couple * couple * couple;
    int n = 8 + (int)(p.amount * (MAXF - 8));
    float mean = 0;
    for (int i = 0; i < n; i++) mean += fsin(f[i].ph * 6.2832f);
    mean /= n;
    for (int i = 0; i < n; i++) {
      Fly& k = f[i];
      k.x += (noise2(k.seed, T * 0.15f) - 0.5f) * W * 0.08f * dt;
      k.y += (noise2(k.seed + 50.f, T * 0.15f) - 0.5f) * H * 0.10f * dt;
      if (k.x < 0) k.x += W;
      if (k.x >= W) k.x -= W;
      k.y = clampf(k.y, H * 0.1f, H * 0.92f);
      float pull = couple * 0.25f * (mean - fsin(k.ph * 6.2832f));
      k.ph += dt * (k.rate + pull);
      k.ph -= floorf(k.ph);
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    const bool bg = !p.flag2;  // flag2: black background (no sky, no grass)
    for (int y = 0; y < H; y++) {
      Col c = bg ? mix(P.sky0, P.sky1, (float)y / H) : Col{0, 0, 0};
      for (int x = 0; x < W; x++) out[y * W + x] = toRGB(c);
    }
    if (p.flag)  // flag: stars, twinkling, in the upper sky
      for (int i = 0; i < W * H / 60; i++) {
        const int sx = (int)(hash1(i * 7 + 3) * W), sy = (int)(hash1(i * 7 + 5) * H * 0.75f);
        const float tw = 0.5f + 0.5f * fsin(T * (0.6f + hash1(i * 7 + 9) * 1.5f) + i);
        addPx(out, W, H, sx, sy, {200, 210, 240}, (0.12f + 0.5f * hash1(i)) * (0.4f + 0.6f * tw) * (1.f - (float)sy / H));
      }
    // grass silhouettes swaying at the bottom (flag3: ground)
    const bool grass = bg && p.flag3;
    for (int x = 0; x < W && grass; x++) {
      float hgt = H * (0.10f + 0.12f * noise1(x * 0.35f) + 0.05f * noise1(x * 1.3f));
      float sway = fsin(T * 0.8f + x * 0.2f) * 0.6f;
      for (int y = (int)(H - hgt); y < H; y++) {
        int xx = (int)floorf(x + sway * (H - y) / hgt);
        blendPx(out, W, H, xx, y, P.grass, 1.f);
        blendPx(out, W, H, xx + 1, y, P.grass, 1.f);  // two wide: neighbouring blades sway apart by up to a pixel, which left gaps
      }
    }
    int n = 8 + (int)(p.amount * (MAXF - 8));
    for (int i = 0; i < n; i++) {
      const Fly& k = f[i];
      // flash: quick rise, slower fade, dark most of the cycle
      float ph = k.ph, b = ph < 0.08f ? ph / 0.08f : (ph < 0.35f ? 1.f - (ph - 0.08f) / 0.27f : 0.f);
      b = b * b;
      if (b < 0.02f) { addPx(out, W, H, (int)k.x, (int)k.y, P.glow, 0.05f); continue; }
      dot(out, W, H, k.x, k.y, 2.2f, mul(P.glow, 0.35f), b, true);
      dot(out, W, H, k.x, k.y, 0.9f, P.glow, b, true);
    }
  }
};

}  // namespace fx

FX_REGISTER(fireflies, fx::effect<fx::Fireflies>("fireflies", "Fireflies")
    .group("glow", 50)
    .flag3(1)
    .card(R"card(tog2:'Stars',tog3:'Black background',tog4:'Ground',cl:['Night','Glow','Fireflies'],amt:'Fireflies',pals:[['Summer','#06161c','#c8ff50'],['Blue','#0e061c','#78dcff'],['Amber','#180a06','#ffbe46'],['Mint','#001416','#a0ffc8'],['Pink','#140616','#ff78c8'],['Gold','#0c0c18','#ffe678'],['Red','#140404','#ff4628'],['Moonlit','#0a1224','#e6f0ff']])card"));
