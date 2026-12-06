#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Ocean from above
// Open ocean seen straight down (as from a plane) or in isometric view, as a block of sea. The
// surface is a sum of travelling waves of different lengths and directions, each with sharpened
// crests, moving at the speed deep water waves really do (long ones faster). Shading: water colour
// lighter where light passes through crests, the sky reflected more on slopes, the sun glittering,
// whitecaps where crests get steep in the wind. Amount = view, amount2 = wind.
class OceanAbove : public Effect {
  static const int NW = 16, GN = 66;  // waves; surface grid side (computed each frame, interpolated)
  struct Wv { float kx, ky, k, w, a, ph; };
  Wv wv[NW];
  float lastWind = -1;
  float* gh = nullptr;  // grid: height, slope x, slope y
  float gs = 1.f;       // grid spacing in world units
  int gnx = 0, gny = 0;
  struct Pal { Col deep, crest, sky, sun, foam; float sunX, sunY; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 50, 90}, {20, 170, 170}, {150, 200, 235}, {255, 250, 230}, {235, 245, 250}, -0.35f, -0.45f},  // tropical
        {{2, 18, 40}, {20, 80, 100}, {110, 130, 150}, {230, 235, 240}, {210, 220, 225}, 0.3f, -0.5f},      // atlantic
        {{20, 14, 40}, {90, 50, 80}, {230, 140, 100}, {255, 200, 120}, {250, 215, 200}, 0.6f, -0.2f},     // sunset
        {{1, 4, 14}, {6, 22, 40}, {25, 35, 70}, {210, 220, 255}, {120, 140, 170}, -0.2f, -0.6f},          // moonlight
        {{4, 30, 50}, {60, 140, 160}, {200, 220, 240}, {255, 255, 250}, {245, 250, 255}, -0.3f, -0.5f},   // arctic
        {{0, 40, 30}, {20, 160, 110}, {170, 220, 210}, {255, 250, 220}, {230, 250, 240}, 0.2f, -0.4f},    // emerald
        {{8, 14, 20}, {50, 70, 80}, {90, 100, 110}, {200, 205, 210}, {180, 190, 195}, 0.f, -0.6f},        // stormy
        {{20, 30, 50}, {120, 110, 80}, {240, 190, 110}, {255, 230, 160}, {255, 235, 200}, 0.5f, -0.3f},   // golden
    };
    return P[i % NUM_PALETTES];
  }
  void setup(float wind) {
    lastWind = wind;
    // wavelengths from long swell down to short chop, directions spread round the wind (wider for
    // the short ones), so no two line up into a pattern
    for (int i = 0; i < NW; i++) {
      const float L = 70.f * powf(5.f / 70.f, (float)i / (NW - 1));
      const float spread = (0.25f + 0.9f * i / (NW - 1)) * (hash1(i * 31 + 7) * 2.f - 1.f);
      const float k = 6.2832f / L, a = 0.45f + spread;
      wv[i].kx = cosf(a) * k; wv[i].ky = sinf(a) * k; wv[i].k = k;
      wv[i].w = sqrtf(18.f * k);  // deep water: speed grows with wavelength
      wv[i].a = L * 0.03f * (i < 3 ? 1.f : (0.3f + 1.f * wind)) * (0.7f + 0.6f * hash1(i * 17 + 3));
      wv[i].ph = hash1(i * 13 + 5) * 6.2832f;
    }
  }
  // height and slope at a point; sharp crests from exp(s (sin - 1))
  void sample(float x, float y, float& h, float& hx, float& hy) const {
    h = hx = hy = 0;
    for (int i = 0; i < NW; i++) {
      const Wv& w = wv[i];
      const float t = w.kx * x + w.ky * y - w.w * T + w.ph, sn = sinf(t), cs = cosf(t);
      const float sharp = 1.4f - 0.06f * i, e = expf(sharp * (sn - 1.f));
      h += w.a * e;
      const float d = w.a * sharp * cs * e;
      hx += d * w.kx; hy += d * w.ky;
    }
  }
  void fillGrid(float spacing, int nx, int ny) {
    gs = spacing; gnx = nx; gny = ny;
    for (int j = 0; j < ny; j++)
      for (int i = 0; i < nx; i++) { float* g = gh + 3 * (j * GN + i); sample(i * gs, j * gs, g[0], g[1], g[2]); }
  }
  void look(float x, float y, float& h, float& hx, float& hy) const {  // bilinear from the grid
    float fx = x / gs, fy = y / gs;
    int i = (int)fx, j = (int)fy;
    i = i < 0 ? 0 : (i > gnx - 2 ? gnx - 2 : i); j = j < 0 ? 0 : (j > gny - 2 ? gny - 2 : j);
    fx = clampf(fx - i, 0.f, 1.f); fy = clampf(fy - j, 0.f, 1.f);
    const float *a = gh + 3 * (j * GN + i), *b = a + 3, *c = a + 3 * GN, *d = c + 3;
    float o[3];
    for (int k = 0; k < 3; k++) o[k] = (a[k] * (1 - fx) + b[k] * fx) * (1 - fy) + (c[k] * (1 - fx) + d[k] * fx) * fy;
    h = o[0]; hx = o[1]; hy = o[2];
  }
  Col shade(const Pal& P, float h, float hx, float hy, float wind, float x, float y, float hMax, float viewTilt) const {
    // normal from the slopes; light comes through the crests (lighter, greener)
    const float up = clampf(h / hMax, 0.f, 1.f);
    Col c = mix(P.deep, P.crest, up * up * 0.55f);
    // sky reflection: grows on the slopes facing away from the viewer (and towards the horizon)
    const float fres = clampf(0.08f + 0.5f * (hx * 0.3f - hy * 0.9f) + viewTilt, 0.f, 0.8f);
    c = mix(c, P.sky, fres);
    // sun glitter: slopes that point the sun at the eye
    const float gx = hx - P.sunX, gy = hy - P.sunY, g = gx * gx + gy * gy;
    c = add(c, mul(P.sun, 0.9f * expf(-g * 40.f)));
    // whitecaps: steep crests in the wind, broken up by noise
    const float steep = sqrtf(hx * hx + hy * hy);
    float foam = smoothstepf(0.55f, 0.9f, up) * smoothstepf(0.3f, 0.7f, steep + wind * 0.3f) * wind;
    foam *= smoothstepf(0.35f, 0.65f, noise2(x * 0.25f + T * 0.5f, y * 0.25f));
    // and the faint streaks old foam leaves, lined up with the wind
    foam += wind * wind * 0.12f * smoothstepf(0.62f, 0.85f, noise2(x * 0.06f - T * 0.08f, y * 0.16f + x * 0.07f));
    return mix(c, P.foam, clampf(foam, 0.f, 0.9f));
  }
 public:
  ~OceanAbove() { release(); }
  void release() override { free(gh); gh = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; lastWind = -1;
    if (!gh) gh = (float*)malloc(sizeof(float) * 3 * GN * GN);
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (fabsf(p.amount2 - lastWind) > 0.01f) setup(p.amount2);
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    if (lastWind < 0) setup(p.amount2);
    const float wind = p.amount2;
    if (!gh) return;
    float hMax = 0;
    for (int i = 0; i < NW; i++) hMax += wv[i].a;
    hMax *= 0.55f;
    if (p.amount < 0.5f) {  // straight down
      const float sc = 0.75f, sp = fmaxf(W, H) * sc / (GN - 2);
      fillGrid(sp, (int)(W * sc / sp) + 2, (int)(H * sc / sp) + 2);
      for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
          float h, hx, hy;
          look(x * sc, y * sc, h, hx, hy);
          out[y * W + x] = toRGB(shade(P, h, hx, hy, wind, x, y, hMax, 0.f));
        }
      return;
    }
    // isometric: a square block of sea, its near sides cut away to show the water. Each screen
    // column is marched from the near edge to the far one with a height buffer (2:1 isometric)
    const float S = W * 0.5f, y0 = H * 0.12f, side = H * 0.26f, hs = 1.1f;
    for (int y = 0; y < H; y++) {
      const RGB bg = toRGB(mix(P.deep, {0, 0, 0}, 0.55f + 0.3f * (float)y / H));
      for (int x = 0; x < W; x++) out[y * W + x] = bg;
    }
    fillGrid(S / (GN - 2), GN - 1, GN - 1);
    for (int x = 0; x < W; x++) {
      const float d = x + 0.5f - W * 0.5f;          // u - v
      const float tNear = fminf(S - d * 0.5f, S + d * 0.5f), tFar = fmaxf(d * 0.5f, -d * 0.5f);
      if (tNear <= tFar) continue;
      int ybuf = H;
      bool first = true;
      for (float t = tNear; t >= tFar; t -= 0.5f) {
        const float u = t + d * 0.5f, v = t - d * 0.5f;
        float h, hx, hy;
        look(u, v, h, hx, hy);
        const int sy = (int)(t * 0.5f + y0 - (h - hMax * 0.5f) * hs + 0.5f);
        if (first) {  // the cut side under the near edge: water, darker with depth, light shafts
          first = false;
          const int yb = (int)(t * 0.5f + y0 + side);
          const bool left = d < 0;  // the two faces catch the light differently
          for (int y = sy + 1; y <= yb && y < H; y++) {
            if (y < 0) continue;
            const float dd = (float)(y - sy) / (yb - sy + 1);
            Col c = mix(mix(P.crest, P.deep, 0.4f), mul(P.deep, 0.5f), dd);
            c = mul(c, left ? 1.f : 0.75f);
            c = add(c, mul(P.crest, 0.12f * (1.f - dd) * smoothstepf(0.4f, 0.9f, noise2(x * 0.3f + T * 0.3f, dd * 2.f))));
            out[y * W + x] = toRGB(c);
          }
          if (yb < H && yb >= 0) out[yb * W + x] = toRGB(mul(P.deep, 0.3f));
          ybuf = sy;
          if (sy >= 0 && sy < H) out[sy * W + x] = toRGB(mix(shade(P, h, hx, hy, wind, u * 1.3f, v * 1.3f, hMax, 0.12f), P.foam, 0.25f));
          continue;
        }
        if (sy >= ybuf) continue;
        const Col c = shade(P, h, hx, hy, wind, u * 1.3f, v * 1.3f, hMax, 0.12f);
        for (int y = sy < 0 ? 0 : sy; y < ybuf && y < H; y++) out[y * W + x] = toRGB(y == sy ? c : mul(c, 0.82f));
        ybuf = sy < 0 ? 0 : sy;
        if (ybuf <= 0) break;
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(oceanabove, fx::effect<fx::OceanAbove>("oceanabove", "Ocean from above")
    .group("water", 40)
    .card(R"card(cl:['Deep water','Crests','Sky'],amt:'View',amtOpts:['From above','Isometric'],amt2:'Wind',pals:[['Tropical','#003250','#14aaaa'],['Atlantic','#021228','#145064'],['Sunset','#140e28','#e68c64'],['Moonlight','#01040e','#d2dcff'],['Arctic','#041e32','#3c8ca0'],['Emerald','#00281e','#14a06e'],['Stormy','#080e14','#324650'],['Golden','#141e32','#f0be6e']])card"));
