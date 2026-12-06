#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Ripple tank
// A 2D wave simulation, like the school ripple tank: waves from a vibrating bar or dippers spread,
// reflect off walls, squeeze through slits, bend through a lens. Edges absorb (no echoes).
// Amount = scenario, amount2 = wavelength. Waves travel along the panel's long side.
class RippleTank : public Effect {
  float *u = nullptr, *v = nullptr;   // height, previous height
  uint8_t* wall = nullptr;            // 1 = obstacle
  uint8_t* slow = nullptr;            // wave speed, 255 = normal (lens glass is slower)
  int L = 128, S = 64, scen = -1, choice = -1;
  float acc = 0, tSim = 0, scenT = 0, dropT = 0, srcX = 0;
  struct Pal { Col lo, mid, hi, wall; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 10, 40}, {10, 70, 140}, {200, 240, 255}, {230, 200, 120}},   // tank blue
        {{0, 0, 0}, {30, 30, 34}, {240, 240, 240}, {200, 60, 40}},        // monochrome
        {{30, 0, 40}, {150, 20, 90}, {255, 200, 120}, {120, 230, 255}},   // plasma
        {{0, 20, 10}, {0, 100, 60}, {190, 255, 170}, {255, 220, 120}},    // green
        {{20, 2, 0}, {140, 40, 0}, {255, 220, 120}, {120, 170, 255}},     // ember
        {{10, 0, 30}, {90, 30, 170}, {240, 200, 255}, {255, 210, 90}},    // violet
        {{0, 4, 14}, {40, 90, 150}, {240, 250, 255}, {255, 150, 80}},     // ice
        {{20, 4, 30}, {180, 50, 80}, {255, 210, 110}, {80, 200, 255}},    // sunset
    };
    return P[i % NUM_PALETTES];
  }
  int idx(int l, int s) const { return W >= H ? s * W + l : l * W + s; }  // long / short axis -> cell
  void clear() {
    memset(u, 0, sizeof(float) * W * H); memset(v, 0, sizeof(float) * W * H);
    memset(wall, 0, W * H); memset(slow, 255, W * H);
  }
  void wallRect(int l0, int l1, int s0, int s1) {
    for (int l = l0; l <= l1; l++) for (int s = s0; s <= s1; s++) if (l >= 0 && s >= 0 && l < L && s < S) wall[idx(l, s)] = 1;
  }
  void setup(int k) {
    scen = k; clear(); scenT = 0; srcX = L * 0.15f;
    const int c = S / 2;
    if (k == 0) {  // double slit
      int x = (int)(L * 0.32f), g = S / 7;
      wallRect(x, x + 1, 0, S - 1);
      for (int s = c - g - 2; s <= c - g + 1; s++) for (int l = x; l <= x + 1; l++) wall[idx(l, s)] = 0;
      for (int s = c + g - 1; s <= c + g + 2; s++) for (int l = x; l <= x + 1; l++) wall[idx(l, s)] = 0;
    } else if (k == 1) {  // single slit
      int x = (int)(L * 0.32f), g = S / 10;
      wallRect(x, x + 1, 0, c - g - 1); wallRect(x, x + 1, c + g, S - 1);
    } else if (k == 4) {  // parabolic mirror: plane waves focus
      const float f = L * 0.18f, vx = L * 0.92f;
      for (int s = 0; s < S; s++) {
        float d = s - c, xm = vx - d * d / (4.f * f);
        for (int l = (int)xm; l <= (int)xm + 1; l++) if (l >= 0 && l < L) wall[idx(l, s)] = 1;
      }
    } else if (k == 5) {  // convex lens: slower inside, so waves bend to a focus
      const float r = S * 0.9f, cx = L * 0.42f, half = S * 0.42f;
      for (int s = 0; s < S; s++)
        for (int l = 0; l < L; l++) {
          float d = s - c;
          if (fabsf(d) > half) continue;
          float t = sqrtf(fmaxf(0.f, r * r - d * d)) - sqrtf(r * r - half * half);  // half thickness
          if (fabsf(l - cx) < t) slow[idx(l, s)] = 150;
        }
    } else if (k == 6) {  // rain on a pond with a few stones
      for (int i = 0; i < 3; i++) {
        float ox = L * (0.25f + 0.25f * i), oy = S * (0.3f + 0.4f * hash1(i * 7 + 3)), rr = S * 0.07f;
        for (int s = 0; s < S; s++) for (int l = 0; l < L; l++) if ((l - ox) * (l - ox) + (s - oy) * (s - oy) < rr * rr) wall[idx(l, s)] = 1;
      }
    }
  }
 public:
  ~RippleTank() { free(u); free(v); free(wall); free(slow); }
  void release() override { free(u); free(v); free(wall); free(slow); u = v = nullptr; wall = slow = nullptr; choice = -1; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    L = w > h ? w : h; S = w > h ? h : w;
    free(u); free(v); free(wall); free(slow);
    u = (float*)malloc(sizeof(float) * w * h); v = (float*)malloc(sizeof(float) * w * h);
    wall = (uint8_t*)malloc(w * h); slow = (uint8_t*)malloc(w * h);
    choice = -1; acc = 0;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    // scenarios: 0 double slit, 1 single slit, 2 two sources, 3 moving source (Doppler),
    // 4 parabolic mirror, 5 lens, 6 rain on a pond, 7 a source at each end (meeting in the middle
    // as a standing wave pattern)
    int c = optIndex(p.amount, 8);
    if (c != choice) { choice = c; setup(c); }
    scenT += dt;
    const float lambda = S * (0.1f + 0.25f * p.amount2);   // wavelength in cells
    acc += dt * 160.f;
    int n = 0;
    while (acc >= 1.f && n < 10) {
      acc -= 1.f; n++; tSim += 1.f;
      const float c2 = 0.24f, w = 6.2832f * sqrtf(c2) / lambda;
      const float drive = sinf(w * tSim);
      // sources
      if (scen <= 1 || scen == 4 || scen == 5) for (int s = 0; s < S; s++) u[idx(3, s)] = drive;  // vibrating bar
      else if (scen == 2) {
        const float d = S * 0.16f;
        for (int k = -1; k <= 1; k += 2) { int l = (int)(L * 0.25f), s = (int)(S * 0.5f + k * d); u[idx(l, s)] = 2.f * drive; u[idx(l + 1, s)] = 2.f * drive; }
      } else if (scen == 7) {
        const int s = S / 2;
        for (int k = 0; k < 2; k++) { int l = k ? L - 1 - (int)(L * 0.1f) : (int)(L * 0.1f); u[idx(l, s)] = 2.f * drive; u[idx(l, s - 1)] = 2.f * drive; }
      } else if (scen == 3) {  // dipper moving at 60 % of the wave speed, back and forth
        srcX += 0.6f * sqrtf(c2) * (fmodf(tSim / (L * 1.4f / 0.29f), 2.f) < 1.f ? 1.f : -1.f);
        srcX = clampf(srcX, L * 0.12f, L * 0.88f);
        int l = (int)srcX, s = S / 2;
        u[idx(l, s)] = 2.f * drive; u[idx(l, s - 1)] = 2.f * drive;
      } else if (scen == 6) {
        dropT -= 1.f;
        if (dropT <= 0) {
          dropT = 25.f + rng.f() * 110.f;
          int l = 4 + (int)(rng.f() * (L - 8)), s = 4 + (int)(rng.f() * (S - 8));
          for (int a = -2; a <= 2; a++) for (int b = -2; b <= 2; b++) {
            int k = idx(l + a, s + b);
            if (!wall[k]) u[k] -= 1.6f * expf(-(a * a + b * b) * 0.5f);
          }
        }
      }
      // wave equation (leapfrog); v holds the previous step and becomes the next
      for (int y = 1; y < H - 1; y++)
        for (int x = 1; x < W - 1; x++) {
          int k = y * W + x;
          if (wall[k]) { v[k] = 0; continue; }
          float lap = u[k - 1] + u[k + 1] + u[k - W] + u[k + W] - 4.f * u[k];
          float cc = c2 * (slow[k] / 255.f) * (slow[k] / 255.f);
          v[k] = (2.f * u[k] - v[k] + cc * lap) * 0.9992f;
        }
      // absorbing edges: a gentle sponge (an abrupt one reflects). With a plane wave from the bar the
      // long sides stay reflective, like a real tank's walls, so the wave front stays straight
      const int sp = 14;
      const bool bar = scen <= 1 || scen == 4 || scen == 5;
      // where the long sides start absorbing: everywhere for point sources; past the slits / lens
      // for the bar (the mirror needs its plane wave all the way)
      const int sideFrom = !bar ? 0 : (scen == 4 ? L : (int)(L * (scen == 5 ? 0.5f : 0.36f)));
      for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
          int l = W >= H ? x : y, sh = W >= H ? y : x;
          int d = l < L - 1 - l ? l : L - 1 - l;
          if (l >= sideFrom) { int e = sh < S - 1 - sh ? sh : S - 1 - sh; d = d < e ? d : e; }
          const bool sides = !bar;
          if (d < sp && !(l <= 3 && !sides)) { float q = (float)(sp - d) / sp; v[y * W + x] *= 1.f - 0.08f * q * q; }
        }
      float* t = u; u = v; v = t;
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    if (!u) return;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        int k = y * W + x;
        if (wall[k]) { out[k] = toRGB(P.wall); continue; }
        // shading like a ripple tank's projected light: height plus a little slope lighting
        float h = u[k];
        float gx = (x > 0 && x < W - 1) ? u[k + 1] - u[k - 1] : 0, gy = (y > 0 && y < H - 1) ? u[k + W] - u[k - W] : 0;
        float e = 2.2f * h - 1.2f * (gx + gy);           // weak waves lifted, strong ones not clipped
        float b = clampf(0.5f + 0.5f * e / (1.f + fabsf(e)), 0.f, 1.f);
        Col c = b < 0.5f ? mix(P.lo, P.mid, b * 2.f) : mix(P.mid, P.hi, (b - 0.5f) * 2.f);
        if (slow[k] < 255) c = mix(c, P.wall, 0.12f);  // the lens glass, faintly
        out[k] = toRGB(c);
      }
  }
};

}  // namespace fx

FX_REGISTER(ripple, fx::effect<fx::RippleTank>("ripple", "Ripple tank")
    .group("science", 20)
    .amount(0)
    .cycleChoices(60)
    .card(R"card(cl:['Troughs','Water','Crests'],amt:'Scenario',amtOpts:['Double slit','Single slit','Two sources','Moving source','Curved mirror','Lens','Rain on a pond','Source at each end'],amt2:'Wavelength',pals:[['Tank','#0a468c','#c8f0ff'],['Mono','#1e1e22','#f0f0f0'],['Plasma','#961e5a','#ffc878'],['Green','#00643c','#beffaa'],['Ember','#8c2800','#ffdc78'],['Violet','#5a1eaa','#f0c8ff'],['Ice','#285a96','#f0faff'],['Sunset','#b43250','#ffd26e']])card"));
