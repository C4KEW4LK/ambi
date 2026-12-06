#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Slime mould
// Physarum: thousands of agents follow and lay scent trails, forming vein networks.
// Amount = agents, amount2 = pattern, flag = three species that avoid each other.
class Slime : public Effect {
  struct Ag { float x, y, a; uint8_t s; };
  Ag* ag = nullptr;
  float *tr = nullptr, *tmp = nullptr;  // 3 channels
  int n = 0, maxN = 0, preset = -1;
  bool species = false;
  float acc = 0;
  struct Set { float sa, ra, so, sp, decay; };
  struct Pal { Col bg, s[3]; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 0, 0}, {{255, 200, 60}, {60, 160, 255}, {255, 60, 140}}},    // gold (one species) / mixed
        {{0, 2, 4}, {{60, 255, 200}, {255, 120, 40}, {160, 80, 255}}},    // bioluminescent
        {{4, 0, 6}, {{255, 60, 200}, {0, 220, 255}, {255, 220, 0}}},      // neon
        {{2, 2, 2}, {{230, 230, 220}, {200, 120, 60}, {110, 150, 200}}},  // ink
        {{2, 0, 0}, {{255, 120, 20}, {255, 40, 40}, {255, 220, 90}}},     // ember
        {{0, 1, 4}, {{40, 160, 255}, {30, 230, 200}, {170, 230, 255}}},   // ocean
        {{0, 2, 0}, {{120, 230, 60}, {230, 220, 60}, {40, 170, 120}}},    // forest
        {{2, 0, 4}, {{180, 80, 255}, {255, 90, 180}, {100, 120, 255}}},   // violet
    };
    return P[i % NUM_PALETTES];
  }
  float sense(const Ag& a, float ang, float so) const {
    int x = (int)(a.x + cosf(ang) * so + W) % W, y = (int)(a.y + sinf(ang) * so + H) % H;
    const int i = y * W + x, N = W * H;
    if (!species) return tr[i];
    float own = tr[a.s * N + i], other = tr[((a.s + 1) % 3) * N + i] + tr[((a.s + 2) % 3) * N + i];
    return own - 0.6f * other;
  }
  void seed() {
    const float cx = W * 0.5f, cy = H * 0.5f, r = fminf(W, H) * 0.35f;
    for (int i = 0; i < maxN; i++) {
      float a = rng.f() * 6.2832f, d = sqrtf(rng.f()) * r;
      ag[i] = {cx + cosf(a) * d, cy + sinf(a) * d, a + 3.1416f, (uint8_t)(i % 3)};  // facing in
    }
    memset(tr, 0, sizeof(float) * 3 * W * H);
  }
 public:
  ~Slime() { release(); }
  void release() override { free(ag); free(tr); free(tmp); ag = nullptr; tr = tmp = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; release();
    maxN = W * H * 2 / 3;  // up to two agents per three pixels
    ag = (Ag*)malloc(sizeof(Ag) * maxN);
    tr = (float*)calloc(3 * W * H, sizeof(float));
    tmp = (float*)calloc(W * H, sizeof(float));
    if (ag && tr && tmp) seed();
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!ag || !tr || !tmp) return;
    if (p.flag != species) { species = p.flag; seed(); }
    n = (int)(maxN * (0.1f + 0.9f * p.amount));
    static const Set S[4] = {
        {0.39f, 0.60f, 5.f, 0.8f, 0.92f},  // veins
        {0.79f, 0.79f, 3.f, 0.7f, 0.88f},  // fine network
        {1.00f, 0.45f, 6.f, 0.8f, 0.90f},  // cells
        {0.45f, 0.30f, 8.f, 1.0f, 0.93f},  // wandering streams
    };
    const int pr = optIndex(p.amount2, 4);
    if (pr != preset) { preset = pr; seed(); }
    const Set& s = S[pr];
    const int N = W * H;
    acc += dt * 60.f;
    int steps = 0;
    while (acc >= 1.f && steps < 3) {
      acc -= 1.f; steps++;
      for (int i = 0; i < n; i++) {
        Ag& a = ag[i];
        float f = sense(a, a.a, s.so), l = sense(a, a.a - s.sa, s.so), r = sense(a, a.a + s.sa, s.so);
        if (f >= l && f >= r) {}
        else if (f < l && f < r) a.a += (rng.f() < 0.5f ? -s.ra : s.ra);
        else if (l > r) a.a -= s.ra;
        else a.a += s.ra;
        a.a += (rng.f() - 0.5f) * 0.25f;  // a little wandering
        a.x += cosf(a.a) * s.sp; a.y += sinf(a.a) * s.sp;
        if (a.x < 0) a.x += W;
        if (a.x >= W) a.x -= W;
        if (a.y < 0) a.y += H;
        if (a.y >= H) a.y -= H;
        int k = (int)a.y * W + (int)a.x;
        if (k >= 0 && k < N) { float& t = tr[(species ? a.s : 0) * N + k]; t = fminf(t + 1.f, 3.f); }  // capped: busy strands stop pulling everyone in
      }
      // spread and fade
      for (int c = 0; c < (species ? 3 : 1); c++) {
        float* t = tr + c * N;
        for (int y = 0; y < H; y++) {
          const float *up = t + ((y + H - 1) % H) * W, *mid = t + y * W, *dn = t + ((y + 1) % H) * W;
          for (int x = 0; x < W; x++) {
            int xl = x ? x - 1 : W - 1, xr = x + 1 < W ? x + 1 : 0;
            float sum = up[xl] + up[x] + up[xr] + mid[xl] + mid[x] + mid[xr] + dn[xl] + dn[x] + dn[xr];
            tmp[y * W + x] = lerpf(mid[x], sum * (1.f / 9.f), 0.25f) * s.decay;
          }
        }
        memcpy(t, tmp, sizeof(float) * N);
      }
    }
    if (acc > 3.f) acc = 0;
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    if (!tr) { for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg); return; }
    const int N = W * H;
    for (int i = 0; i < N; i++) {
      Col c = P.bg;
      if (species) {
        for (int k = 0; k < 3; k++) { float v = 1.f - expf(-tr[k * N + i] * 0.55f); c = add(c, mul(P.s[k], v)); }
      } else {
        float v = 1.f - expf(-tr[i] * 0.7f);
        c = add(c, mix(mul(P.s[0], v * 0.6f), {255, 250, 235}, v * v * 0.5f));
      }
      out[i] = toRGB(c);
    }
  }
};

}  // namespace fx

FX_REGISTER(slime, fx::effect<fx::Slime>("slime", "Slime mould")
    .group("science", 50)
    .amount2(0)
    .card(R"card(tog2:'Three species',cl:['Background','Faint trails','Busy trails'],amt:'Agents',amt2:'Pattern',amt2Opts:['Veins','Fine network','Cells','Wandering streams'],pals:[['Gold','#ffc83c','#3ca0ff'],['Bioluminescent','#3cffc8','#ff7828'],['Neon','#ff3cc8','#00dcff'],['Ink','#e6e6dc','#c8783c'],['Ember','#ff7814','#ff2828'],['Ocean','#28a0ff','#1ee6c8'],['Forest','#78e63c','#e6dc3c'],['Violet','#b450ff','#ff5ab4']])card"));
