#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Synthwave road
// A glowing grid rushing towards a striped sun setting behind two ranges of mountains, under a sky
// fading from night to sunset. Amount = sun size, flag = a road down the middle, flag2 = stars,
// flag3 = stripes across the sun.
class Synthwave : public Effect {
  struct Pal { Col top, mid, hor, sunTop, sunBot, grid; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{12, 4, 35}, {80, 15, 90}, {245, 85, 110}, {255, 225, 90}, {255, 45, 150}, {255, 40, 200}},    // sunset
        {{10, 10, 40}, {60, 30, 120}, {255, 120, 200}, {255, 240, 150}, {255, 90, 200}, {0, 230, 255}},  // vaporwave
        {{0, 0, 10}, {10, 20, 60}, {50, 70, 150}, {210, 235, 255}, {80, 120, 255}, {60, 150, 255}},     // midnight
        {{0, 0, 0}, {0, 15, 5}, {0, 60, 20}, {190, 255, 150}, {0, 200, 60}, {40, 255, 90}},             // terminal green
        {{5, 0, 0}, {50, 0, 10}, {200, 30, 30}, {255, 200, 80}, {255, 30, 30}, {255, 40, 40}},          // red
        {{10, 5, 0}, {60, 25, 0}, {230, 120, 30}, {255, 245, 170}, {255, 140, 0}, {255, 180, 40}},      // gold
        {{0, 5, 15}, {20, 50, 80}, {150, 210, 255}, {255, 255, 255}, {120, 200, 255}, {150, 230, 255}}, // ice
        {{8, 0, 20}, {50, 0, 90}, {180, 60, 255}, {255, 200, 255}, {170, 60, 255}, {200, 90, 255}},     // violet
    };
    return P[i % NUM_PALETTES];
  }
  float* far = nullptr;   // per column: height of the far and near ridges above the horizon
  float* near = nullptr;
  struct Star { float x, y, b, ph; };
  static const int NSTAR = 40;
  Star stars[NSTAR];
  float off = 0;          // how far the grid has moved (in grid squares)

  void ridge(float* h, float amp, float base) {
    // midpoint displacement over the width, smoothed
    const int n = 64;
    float pts[n + 1];
    pts[0] = rng.f() * amp; pts[n] = pts[0];  // the same at both ends
    for (int step = n; step > 1; step /= 2)
      for (int i = 0; i < n; i += step) pts[i + step / 2] = (pts[i] + pts[i + step]) * 0.5f + (rng.f() * 2 - 1) * amp * step / n;
    for (int x = 0; x < W; x++) {
      const float u = (float)x / W * n;
      const int i = (int)u;
      h[x] = base + fmaxf(0.f, lerpf(pts[i], pts[i < n ? i + 1 : n], u - i));
    }
  }

 public:
  ~Synthwave() { release(); }
  void release() override { free(far); free(near); far = near = nullptr; }
  void reset(int w, int h) override {
    release();
    W = w; H = h; T = 0; off = 0;
    far = (float*)malloc(sizeof(float) * W); near = (float*)malloc(sizeof(float) * W);
    if (!far || !near) return;
    const float k = H / 64.f;
    ridge(far, 10.f * k, 2.f * k);
    ridge(near, 7.f * k, 0.f);
    for (Star& s : stars) s = {rng.f() * W, rng.f() * H * 0.38f, 0.3f + 0.7f * rng.f(), rng.f() * 6.28f};
  }
  void step(float dt, const Params&) override {
    T += dt;
    off += dt * 0.9f;
    if (off > 1000.f) off -= 1000.f;
  }
  void draw(RGB* out, const Params& p) override {
    if (!far || !near) return;
    const Pal& P = pal(p.palette);
    const float HZ = H * 0.625f;  // the horizon
    const int hz = (int)HZ;
    // sky, with a glow round the sun
    const float R = H * (0.18f + 0.18f * p.amount), scx = W * 0.5f, scy = HZ - R * 0.8f;
    for (int y = 0; y < H; y++) {
      Col c;
      if (y < hz) {
        const float t = (y + 0.5f) / HZ;
        c = t < 0.55f ? mix(P.top, P.mid, t / 0.55f) : mix(P.mid, P.hor, (t - 0.55f) / 0.45f);
      } else {
        c = mix(mul(P.mid, 0.35f), mul(P.top, 0.4f), (y - HZ) / (H - HZ));
      }
      for (int x = 0; x < W; x++) {
        Col o = c;
        if (y < hz) {
          const float dx = x + 0.5f - scx, dy = y + 0.5f - scy, d = sqrtf(dx * dx + dy * dy);
          const float g = clampf(1.f - (d - R) / (R * 1.3f), 0.f, 1.f);
          o = add(o, mul(P.sunBot, g * g * 0.3f));
        }
        out[y * W + x] = toRGB(o);
      }
    }
    if (p.flag2)
      for (const Star& s : stars) {
        const float k = s.b * (0.6f + 0.4f * fsin(T * 1.5f + s.ph));
        addPx(out, W, H, (int)s.x, (int)s.y, {210, 210, 230}, k * 0.8f);
      }
    // the sun: rows of light, with stripes in its lower half drifting up
    const float period = fmaxf(3.f, H / 16.f);
    for (int y = (int)(scy - R); y < hz; y++) {
      const float yc = y + 0.5f, dy = yc - scy;
      if (fabsf(dy) >= R) continue;
      const float fr = (yc - (scy - R)) / (2 * R);
      float cov = 1.f;
      if (p.flag3 && fr > 0.45f) {
        const float gap = (fr - 0.45f) / 0.55f * period * 0.6f;
        float ph = fmodf(yc + T * period * 0.5f, period);
        cov = fminf(clampf(ph - gap + 0.5f, 0.f, 1.f), clampf(period - ph + 0.5f, 0.f, 1.f));
        if (cov <= 0.f) continue;
      }
      const float hw = sqrtf(R * R - dy * dy);
      const Col c = mix(P.sunTop, P.sunBot, fr);
      for (int x = (int)(scx - hw - 1); x <= (int)(scx + hw + 1); x++) {
        const float e = clampf(hw - fabsf(x + 0.5f - scx) + 0.5f, 0.f, 1.f);
        blendPx(out, W, H, x, y, c, e * cov);
      }
    }
    // the mountains: far (lighter) then near, each with a bright rim along its top
    auto range = [&](const float* h, Col fill, Col rim) {
      for (int x = 0; x < W; x++) {
        const float top = HZ - h[x];
        const int t = (int)floorf(top);
        for (int y = t < 0 ? 0 : t; y < hz; y++) {
          const float cov = y == t ? 1.f - (top - t) : 1.f;
          blendPx(out, W, H, x, y, y <= t + 1 ? mix(fill, rim, y == t ? 1.f : 0.35f) : fill, cov);
        }
      }
    };
    range(far, mix(P.mid, P.top, 0.3f), mix(P.mid, P.grid, 0.5f));
    range(near, mul(P.top, 1.6f), P.grid);
    // the grid: lines across, closer together towards the horizon, moving towards us...
    const float gh = H - HZ;
    auto across = [&](float y, Col c, float a) {
      const int y0 = (int)floorf(y - 0.5f);
      const float f = y - 0.5f - y0;
      for (int x = 0; x < W; x++) {
        addPx(out, W, H, x, y0, c, a * (1 - f)); addPx(out, W, H, x, y0 + 1, c, a * f);
        addPx(out, W, H, x, y0 - 1, c, a * 0.18f); addPx(out, W, H, x, y0 + 2, c, a * 0.18f);
      }
    };
    const float o = off - floorf(off);
    for (int k = 0; k < 60; k++) {
      const float z = k + 1 - o;
      if (z < 0.2f) continue;
      const float y = HZ + gh / z;
      if (y > H + 2) continue;
      if (y < HZ + 0.6f) break;
      // fading as the lines crowd together towards the horizon
      across(y, P.grid, fminf(1.f, 1.6f / sqrtf(z)) * clampf((gh / (z * z) - 1.5f) / 4.f, 0.f, 1.f));
    }
    // ...and lines running to the vanishing point
    const float sp = W * 0.11f;
    const int nl = (int)(W * 0.5f / (sp * 0.15f)) + 2;
    for (int y = hz; y < H; y++) {
      const float s = (y + 0.5f - HZ) / gh, a = clampf((sp * s - 2.f) / 6.f, 0.f, 1.f);
      if (p.flag) {  // the road: darker between its edges, a dashed line down the middle
        const float hw = sp * 1.5f * s;
        for (int x = (int)(scx - hw); x <= (int)(scx + hw); x++) blendPx(out, W, H, x, y, {0, 0, 0}, 0.55f);
        const float z = 1.f / fmaxf(s, 0.02f);
        if (fmodf(z * 0.5f + off * 2.f, 1.f) < 0.5f) {
          const float x = scx, w = fmaxf(0.4f, 0.8f * s * H / 64.f);
          for (int xx = (int)(x - w - 1); xx <= (int)(x + w + 1); xx++)
            addPx(out, W, H, xx, y, {255, 240, 200}, a * clampf(w - fabsf(xx + 0.5f - x) + 0.5f, 0.f, 1.f));
        }
      }
      for (int i = -nl; i <= nl; i++) {
        if (p.flag && (i == 0 || i == -1 || i == 1)) continue;
        const float x = scx + i * sp * s * (p.flag ? 1.f : 1.f);
        if (x < -3 || x > W + 3) continue;
        const int x0 = (int)floorf(x - 0.5f);
        const float f = x - 0.5f - x0;
        Col c = P.grid;
        addPx(out, W, H, x0, y, c, a * (1 - f)); addPx(out, W, H, x0 + 1, y, c, a * f);
        addPx(out, W, H, x0 - 1, y, c, a * 0.18f); addPx(out, W, H, x0 + 2, y, c, a * 0.18f);
      }
      if (p.flag)
        for (int e = -1; e <= 1; e += 2) {  // the road's edges, brighter
          const float x = scx + e * sp * 1.5f * s;
          const int x0 = (int)floorf(x - 0.5f);
          const float f = x - 0.5f - x0;
          const Col c = mix(P.grid, {255, 255, 255}, 0.4f);
          addPx(out, W, H, x0, y, c, a * (1 - f)); addPx(out, W, H, x0 + 1, y, c, a * f);
          addPx(out, W, H, x0 - 1, y, c, a * 0.25f); addPx(out, W, H, x0 + 2, y, c, a * 0.25f);
        }
    }
  }
};

}  // namespace fx

FX_REGISTER(synthwave, fx::effect<fx::Synthwave>("synthwave", "Synthwave road")
    .group("glow", 90)
    .amount(50)
    .flag(0)
    .flag2(1)
    .flag3(1)
    .card(R"card(tog2:'Road',tog3:'Stars',tog4:'Stripes across the sun',cl:['Dark','Middle','Bright'],amt:'Sun size',pals:[['Sunset','#500f5a','#ff28c8'],['Vaporwave','#3c1e78','#00e6ff'],['Midnight','#0a143c','#3c96ff'],['Terminal green','#000f05','#28ff5a'],['Red','#32000a','#ff2828'],['Gold','#3c1900','#ffb428'],['Ice','#143250','#96e6ff'],['Violet','#32005a','#c85aff']])card"));
