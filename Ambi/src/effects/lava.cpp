#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Lava lamp
class Lava : public Effect {
  static const int MAXB = 14;
  struct Blob { float x, y, r, vy, temp, ph, ws, heat; };
  Blob b[MAXB];
  int n = 0;
  float* field = nullptr;

  struct Pal { Col blobLo, blobHi, liqTop, liqBot, glow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{230, 40, 0}, {255, 170, 20}, {25, 0, 30}, {110, 10, 60}, {255, 60, 20}},     // classic orange / purple
        {{20, 200, 40}, {200, 255, 60}, {0, 8, 35}, {0, 50, 110}, {40, 255, 80}},     // green / blue
        {{255, 20, 130}, {255, 150, 210}, {8, 0, 35}, {50, 10, 110}, {255, 40, 160}},  // pink / violet
        {{255, 170, 0}, {255, 240, 120}, {0, 25, 35}, {0, 90, 100}, {255, 200, 40}},   // yellow / teal
        {{20, 80, 255}, {120, 220, 255}, {0, 10, 25}, {0, 40, 70}, {40, 140, 255}},       // blue
        {{200, 10, 10}, {255, 120, 40}, {20, 10, 0}, {70, 40, 0}, {255, 40, 20}},         // ruby
        {{150, 40, 255}, {230, 160, 255}, {0, 20, 15}, {0, 60, 50}, {170, 70, 255}},      // violet
        {{220, 220, 230}, {255, 255, 255}, {8, 8, 14}, {40, 40, 60}, {230, 230, 255}},    // white
    };
    return P[i % NUM_PALETTES];
  }

  void spawn(int count) {
    n = count;
    float m = (float)(W < H ? W : H);
    for (int i = 0; i < n; i++) {
      Blob& k = b[i];
      k.r = m * (0.09f + 0.08f * rng.f());
      k.x = k.r + rng.f() * (W - 2 * k.r);
      k.y = rng.f() * H;
      k.temp = rng.f();
      k.vy = 0;
      k.ph = rng.f() * 6.283f;
      k.ws = 0.15f + 0.3f * rng.f();
      k.heat = 0.7f + 0.6f * rng.f();
    }
  }

 public:
  ~Lava() { free(field); }
  void release() override { free(field); field = nullptr; n = 0; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; n = 0;
    free(field);
    field = (float*)malloc(sizeof(float) * w * h);
  }
  void step(float dt, const Params& p) override {
    int want = 3 + (int)(p.amount * 9.f + 0.5f);
    if (want != n) spawn(want);
    T += dt;
    for (int i = 0; i < n; i++) {
      Blob& k = b[i];
      float yn = k.y / H;  // 0 = top, 1 = bottom
      // heated at the bottom, cooled at the top, slowly relaxing in between
      if (yn > 0.82f) k.temp += dt * 0.22f * k.heat;
      else if (yn < 0.18f) k.temp -= dt * 0.22f * k.heat;
      else k.temp += (0.5f - k.temp) * dt * 0.02f;
      k.temp = clampf(k.temp, 0.f, 1.f);
      float buoy = (k.temp - 0.5f) * H * 0.30f;
      k.vy -= buoy * dt;
      k.vy *= expf(-1.0f * dt);
      float vmax = H * 0.10f;
      k.vy = clampf(k.vy, -vmax, vmax);
      k.y += k.vy * dt;
      if (k.y > H - k.r * 0.3f) { k.y = H - k.r * 0.3f; if (k.vy > 0) k.vy = 0; }
      if (k.y < k.r * 0.3f) { k.y = k.r * 0.3f; if (k.vy < 0) k.vy = 0; }
      k.x += sinf(T * k.ws + k.ph) * W * 0.04f * dt;
      k.x = clampf(k.x, k.r * 0.5f, W - k.r * 0.5f);
    }
  }
  void draw(RGB* out, const Params& p) override {
    const float TH = 0.5f;
    memset(field, 0, sizeof(float) * W * H);
    for (int i = 0; i < n; i++) {
      Blob& k = b[i];
      float rr = k.r * (1.f + 0.08f * sinf(T * 0.7f + k.ph));
      // compact kernel (1 - d^2/R^2)^2, surface at f == TH lands on radius rr
      float R2 = rr * rr / (1.f - sqrtf(TH));
      float R = sqrtf(R2), inv = 1.f / R2;
      int x0 = (int)(k.x - R), x1 = (int)(k.x + R) + 1;
      int y0 = (int)(k.y - R), y1 = (int)(k.y + R) + 1;
      if (x0 < 0) x0 = 0;
      if (y0 < 0) y0 = 0;
      if (x1 > W) x1 = W;
      if (y1 > H) y1 = H;
      for (int y = y0; y < y1; y++) {
        float dy = y + 0.5f - k.y, dy2 = dy * dy;
        float* row = field + y * W;
        for (int x = x0; x < x1; x++) {
          float dx = x + 0.5f - k.x, d2 = dx * dx + dy2;
          if (d2 < R2) { float q = 1.f - d2 * inv; row[x] += q * q; }
        }
      }
    }
    const Pal& P = pal(p.palette);
    float poolScale = H * 0.035f;
    for (int y = 0; y < H; y++) {
      float vy = (float)y / (H - 1);
      float pool = 1.3f * expf(-(H - (y + 0.5f)) / poolScale);  // wax resting on the bottom
      float light = 0.45f + 0.55f * vy;                          // bulb is at the bottom
      Col liquid = mix(P.liqTop, P.liqBot, powf(vy, 1.6f));
      RGB* o = out + y * W;
      float* row = field + y * W;
      for (int x = 0; x < W; x++) {
        float f = row[x] + pool;
        float s = smoothstepf(TH - 0.07f, TH + 0.07f, f);
        float vig = 0.7f + 0.3f * sinf(3.14159f * (x + 0.5f) / W);  // cylindrical glass
        Col blob = mul(mix(P.blobLo, P.blobHi, clampf((f - TH) * 1.3f, 0.f, 1.f)), light * vig);
        float g = clampf(f / TH, 0.f, 1.f);
        Col bg = add(mul(liquid, vig), mul(P.glow, g * g * 0.22f * light));
        o[x] = toRGB(mix(bg, blob, s));
      }
    }
    if (p.flag && H > W) lampShape(out);
  }
  // Lamp shape (flag, vertical only): black out everything but a classic lava lamp's glass, which
  // runs the panel's full height (no cap or base): narrow at the top, widest near the bottom
  void lampShape(RGB* out) {
    for (int y = 0; y < H; y++) {
      const float t = (y + 0.5f) / H;
      const float hw = t < 0.82f ? W * (0.20f + 0.28f * powf(t / 0.82f, 1.25f)) : W * (0.48f - 0.08f * (t - 0.82f) / 0.18f);
      for (int x = 0; x < W; x++) {
        const float d = fabsf(x + 0.5f - W * 0.5f);
        const float inside = clampf(hw - d + 0.5f, 0.f, 1.f);  // soft edge
        RGB& o = out[y * W + x];
        o.r = (uint8_t)(o.r * inside); o.g = (uint8_t)(o.g * inside); o.b = (uint8_t)(o.b * inside);
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(lava, fx::effect<fx::Lava>("lava", "Lava lamp")
    .group("glow", 10)
    .card(R"card(tog2:'Lamp shape (when vertical)',cl:['Liquid','Blob edges','Blobs'],amt:'Blobs',amtOpts:['3','4','5','6','7','8','9','10','11','12'],pals:[['Classic','#3a0a3a','#ff7a10'],['Lime','#002a5a','#7cff3a'],['Rose','#1a0644','#ff3aa0'],['Honey','#00444c','#ffd23a'],['Blue','#002846','#78dcff'],['Ruby','#462800','#ff7828'],['Violet','#003c32','#e6a0ff'],['White','#28283c','#ffffff']])card"));
