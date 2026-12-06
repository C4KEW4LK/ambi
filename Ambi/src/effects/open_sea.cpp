#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Open sea (surface, perspective)
// Looking out over open water to the horizon: rolling swells and wind chop, the sky reflected more
// strongly towards the horizon, a glittering path under the sun (or moon), whitecaps in wind.
// Amount = wave height, amount2 = wind.
class OpenSea : public Effect {
  struct Pal { Col zen, hor, sun, water, sss, foam; float sunX, sunEl, sunSize; bool night; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{40, 100, 200}, {190, 220, 240}, {255, 250, 225}, {6, 40, 80}, {20, 120, 130}, {235, 245, 250}, 0.25f, 0.11f, 1.f, false},   // day
        {{40, 30, 90}, {255, 150, 80}, {255, 220, 140}, {20, 20, 50}, {90, 60, 70}, {255, 220, 200}, 0.f, 0.04f, 1.4f, false},       // sunset
        {{1, 3, 12}, {16, 26, 52}, {235, 240, 255}, {1, 6, 18}, {6, 20, 40}, {150, 170, 200}, -0.2f, 0.12f, 0.8f, true},             // moonlight
        {{70, 160, 230}, {210, 240, 245}, {255, 255, 235}, {0, 70, 100}, {10, 180, 170}, {240, 255, 255}, 0.35f, 0.15f, 1.f, false},  // tropical
        {{60, 70, 140}, {255, 190, 170}, {255, 240, 200}, {20, 40, 70}, {80, 90, 110}, {255, 235, 225}, -0.3f, 0.05f, 1.2f, false},  // dawn
        {{40, 46, 56}, {120, 128, 135}, {220, 220, 215}, {12, 22, 28}, {40, 70, 70}, {200, 205, 210}, 0.1f, 0.2f, 0.9f, false},    // stormy
        {{80, 140, 210}, {220, 235, 245}, {255, 255, 245}, {10, 50, 70}, {40, 130, 150}, {245, 250, 255}, 0.2f, 0.08f, 1.f, false}, // arctic
        {{0, 1, 6}, {8, 10, 30}, {255, 230, 180}, {0, 3, 10}, {4, 12, 24}, {120, 130, 160}, 0.3f, 0.1f, 0.6f, true},               // night
    };
    return P[i % NUM_PALETTES];
  }
  struct Wv { float kx, kz, a, w, ph; };
  Wv wv[6];
 public:
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    // swells mostly towards the viewer, with chop across
    const float d[6][2] = {{0.1f, -1.f}, {-0.35f, -0.94f}, {0.5f, -0.87f}, {-0.8f, -0.6f}, {0.9f, -0.45f}, {-0.2f, -0.98f}};
    const float L[6] = {9.f, 5.5f, 3.6f, 2.1f, 1.4f, 13.f};  // wavelengths in world units
    for (int i = 0; i < 6; i++) {
      float k = 6.2832f / L[i];
      wv[i] = {d[i][0] * k, d[i][1] * k, 0, sqrtf(9.8f * k) * 0.55f, rng.f() * 6.28f};
    }
  }
  void step(float dt, const Params& p) override { T += dt; }
  Col sky(const Pal& P, float el, float az) const {  // el: 0 horizon .. 1 up
    Col c = mix(P.hor, P.zen, powf(clampf(el, 0.f, 1.f), 0.6f));
    float dx = az - P.sunX, dy = el - P.sunEl, d = sqrtf(dx * dx + dy * dy);
    c = add(c, mul(P.sun, 0.45f * expf(-d * 9.f / P.sunSize)));
    return c;
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    const float hy = H * (W > H ? 0.36f : 0.42f), F = W * 0.9f, hc = 1.6f;
    const float amp = 0.04f + 0.2f * p.amount, wind = p.amount2;
    const float sunPx = W * 0.5f + P.sunX * F, sunPy = hy - P.sunEl * F, sunR = H * 0.045f * P.sunSize;
    // sky
    for (int y = 0; y < (int)ceilf(hy) && y < H; y++)
      for (int x = 0; x < W; x++) {
        float el = (hy - y) / F, az = (x - W * 0.5f) / F;
        Col c = sky(P, el * 2.2f, az);
        float dx = x + 0.5f - sunPx, dy = y + 0.5f - sunPy;
        c = add(c, mul(P.sun, clampf(sunR + 0.5f - sqrtf(dx * dx + dy * dy), 0.f, 1.f)));
        if (P.night && hash2(x, y) > 0.985f) c = add(c, mul({200, 210, 240}, (hash2(y, x) * 0.6f + 0.2f) * (0.75f + 0.25f * fsin(T * 3.f + x))));
        out[y * W + x] = toRGB(c);
      }
    // sea
    const float sdx = P.sunX, sdy = P.sunEl, sdz = 1.f, sl = sqrtf(sdx * sdx + sdy * sdy + 1.f);
    for (int y = (int)ceilf(hy); y < H; y++) {
      const float z = hc * F / (y + 0.5f - hy);       // distance
      const float pix = z / F;                         // world size of one pixel here
      float fade[6], a[6];
      for (int i = 0; i < 6; i++) {
        float lambda = 6.2832f / sqrtf(wv[i].kx * wv[i].kx + wv[i].kz * wv[i].kz);
        fade[i] = smoothstepf(2.f, 6.f, lambda / pix);  // drop waves too fine to show here
        float chop = i >= 2 && i <= 4 ? (0.3f + 1.2f * wind) : 1.f;
        a[i] = amp * (i == 5 ? 1.3f : 1.f / (1.f + i * 0.5f)) * chop * fade[i];
      }
      const float haze = smoothstepf(6.f, 60.f, z);
      for (int x = 0; x < W; x++) {
        const float wx = (x + 0.5f - W * 0.5f) * pix;
        float h = 0, hx = 0, hz2 = 0;
        for (int i = 0; i < 6; i++) {
          if (a[i] <= 0.001f) continue;
          float ph = wv[i].kx * wx + wv[i].kz * z + wv[i].w * T * 2.f + wv[i].ph;
          float s = fsin(ph), c = fcos(ph);
          h += a[i] * s; hx += a[i] * wv[i].kx * c; hz2 += a[i] * wv[i].kz * c;
        }
        // normal (y up) and the view ray
        float nx = -hx, ny = 1.f, nz = -hz2, nl = 1.f / sqrtf(nx * nx + ny * ny + nz * nz);
        nx *= nl; ny *= nl; nz *= nl;
        float vx = wx, vy = -hc, vz = z, vl = 1.f / sqrtf(vx * vx + vy * vy + vz * vz);
        vx *= vl; vy *= vl; vz *= vl;
        float vn = vx * nx + vy * ny + vz * nz;
        float rx = vx - 2 * vn * nx, ry = vy - 2 * vn * ny, rz = vz - 2 * vn * nz;
        float cosi = clampf(-vn, 0.f, 1.f), fr = 0.02f + 0.98f * powf(1.f - cosi, 5.f);
        Col refl = mul(sky(P, fmaxf(0.f, ry) * 2.2f, rx / fmaxf(0.05f, rz)), 0.85f);
        Col body = mix(P.water, P.sss, clampf(h / (amp * 1.6f) * 0.5f + 0.3f, 0.f, 1.f) * 0.6f);
        Col c = mix(body, refl, clampf(fr, 0.f, 0.9f));
        float sd = (rx * sdx + ry * sdy + rz * sdz) / sl;
        if (sd > 0.9f) c = add(c, mul(P.sun, powf((sd - 0.9f) * 10.f, 14.f) * 1.4f));  // glitter path
        if (wind > 0.25f) {  // whitecaps on the crests
          float cap = h / (amp * 1.4f) - (1.15f - wind * 0.5f);
          if (cap > 0) c = mix(c, P.foam, clampf(cap * 3.f, 0.f, 0.85f) * noise2(wx * 3.f, z * 3.f + T) * (1.f - haze));
        }
        c = mix(c, P.hor, haze * 0.75f);
        out[y * W + x] = toRGB(c);
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(opensea, fx::effect<fx::OpenSea>("opensea", "Open sea")
    .group("water", 30)
    .card(R"card(cl:['Deep water','Sky and reflections','Sun glitter'],amt:'Wave height',amt2:'Wind',pals:[['Day','#0a2850','#bedcf0'],['Sunset','#281e5a','#ff9650'],['Moonlight','#01030c','#a0aac8'],['Tropical','#004664','#d2f0f5'],['Dawn','#3c468c','#ffbeaa'],['Stormy','#282e38','#78808a'],['Arctic','#0a3246','#dcebf5'],['Night','#000106','#080a1e']])card"));
