#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Reaction-diffusion
// Gray-Scott: two chemicals that feed and consume each other grow coral, dividing cells, worms,
// mazes and travelling waves. Amount = pattern, amount2 = scale. Changing pattern glides from one into the next.
class Reaction : public Effect {
  float* mem = nullptr;
  float *u = nullptr, *v = nullptr, *u2 = nullptr, *v2 = nullptr, *cb = nullptr;  // cb: pattern per pixel, for drawing
  int gw = 0, gh = 0, div = -1, sel = -1;
  float F = 0.0545f, K = 0.062f, fromF = 0, fromK = 0, toF = 0, toK = 0, blendT = 1.f, iterAcc = 0, checkT = 0;
  static const int NPRE = 6, NPROBE = 256;
  float probe[NPROBE] = {};  // the pattern at a few fixed spots at the last check, to see if it still changes
  int still = 0, itSince = 0;  // steps since the last check
  static void preset(int i, float& f, float& k) {
    static const float P[NPRE][2] = {{0.0545f, 0.062f},   // coral
                                     {0.0367f, 0.0649f},  // cells dividing
                                     {0.078f, 0.061f},    // worms
                                     {0.029f, 0.057f},    // maze
                                     {0.025f, 0.060f},    // spots
                                     {0.018f, 0.055f}};   // waves (keep churning)
    f = P[i][0]; k = P[i][1];
  }
  struct Pal { Col s[4]; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{{2, 10, 30}, {20, 70, 130}, {255, 110, 70}, {255, 225, 190}}},   // coral reef
        {{{4, 4, 6}, {40, 40, 48}, {225, 225, 230}, {255, 255, 255}}},     // zebra
        {{{10, 0, 0}, {120, 12, 0}, {255, 120, 10}, {255, 240, 150}}},     // lava
        {{{0, 8, 12}, {0, 60, 70}, {60, 255, 180}, {220, 255, 240}}},      // bioluminescent
        {{{20, 10, 0}, {90, 50, 10}, {230, 170, 70}, {255, 230, 170}}},    // leopard
        {{{0, 8, 2}, {20, 60, 20}, {120, 200, 60}, {230, 255, 180}}},      // moss
        {{{6, 0, 14}, {60, 10, 100}, {220, 80, 220}, {255, 220, 255}}},    // violet
        {{{0, 4, 16}, {20, 60, 140}, {140, 210, 255}, {245, 252, 255}}},   // ice
    };
    return P[i % NUM_PALETTES];
  }
  void seed(int count) {
    for (int n = 0; n < count; n++) {
      int cx = rng.next() % gw, cy = rng.next() % gh, r = 2 + rng.next() % 3;
      for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++) {
          int x = (cx + dx + gw) % gw, y = (cy + dy + gh) % gh;
          u[y * gw + x] = 0.5f; v[y * gw + x] = 0.25f + 0.1f * rng.f();
        }
    }
  }
  void clearSeed() {
    if (!mem) return;
    for (int i = 0; i < gw * gh; i++) { u[i] = 1.f; v[i] = 0.f; }
    seed(3 + gw * gh / 260);
    still = 0;
  }
  // A pattern that has filled the panel and stopped (cells with no room left to divide, a finished maze):
  // wipe a round patch so it grows back in, which sets it going again.
  void clearPatch() {
    const int r = (gw < gh ? gw : gh) * 7 / 20 + 1, cx = rng.next() % gw, cy = rng.next() % gh;
    for (int dy = -r; dy <= r; dy++)
      for (int dx = -r; dx <= r; dx++) {
        if (dx * dx + dy * dy > r * r) continue;
        const int k = ((cy + dy + gh) % gh) * gw + (cx + dx + gw) % gw;
        u[k] = 1.f; v[k] = 0.f;
      }
  }
  void setup(int d) {
    div = d;
    gw = (W + d - 1) / d; gh = (H + d - 1) / d;
    free(mem);
    mem = (float*)malloc(sizeof(float) * (gw * gh * 4 + W * H));
    if (!mem) return;
    u = mem; v = u + gw * gh; u2 = v + gw * gh; v2 = u2 + gw * gh; cb = v2 + gw * gh;
    clearSeed();
  }
  // One Gray-Scott step over rows y0..y1-1 (9-point Laplacian, wrapping edges). The two halves of the
  // grid run on the board's two cores at once.
  __attribute__((optimize("O2"))) void rows(int ya, int yb) {
    const float f = F, fk = F + K;
    for (int y = ya; y < yb; y++) {
      const int ym = (y ? y - 1 : gh - 1) * gw, y0 = y * gw, yp = (y + 1 < gh ? y + 1 : 0) * gw;
      const float *ua = u + ym, *ub = u + y0, *uc_ = u + yp, *va = v + ym, *vb = v + y0, *vc_ = v + yp;
      float *uo = u2 + y0, *vo = v2 + y0;
      auto cell = [&](int x, int xm, int xp) __attribute__((always_inline)) {
        const float uc = ub[x], vc = vb[x];
        const float lu = 0.2f * (ub[xm] + ub[xp] + ua[x] + uc_[x]) + 0.05f * (ua[xm] + ua[xp] + uc_[xm] + uc_[xp]) - uc;
        const float lv = 0.2f * (vb[xm] + vb[xp] + va[x] + vc_[x]) + 0.05f * (va[xm] + va[xp] + vc_[xm] + vc_[xp]) - vc;
        const float r = uc * vc * vc;
        uo[x] = uc + (lu - r + f * (1.f - uc));
        vo[x] = vc + (0.5f * lv + r - fk * vc);
      };
      cell(0, gw - 1, 1);
      for (int x = 1; x < gw - 1; x++) cell(x, x - 1, x + 1);
      cell(gw - 1, gw - 2, 0);
    }
  }
  static const int CHUNKS = 16;  // bands of rows, shared out between the cores
  static void job(void* c, int k) {
    Reaction* r = (Reaction*)c;
    r->rows(r->gh * k / CHUNKS, r->gh * (k + 1) / CHUNKS);
  }
  void iterate() {
    fxParallel(job, this, CHUNKS);
    float* t = u; u = u2; u2 = t;
    t = v; v = v2; v2 = t;
  }
 public:
  ~Reaction() { free(mem); }
  void release() override { free(mem); mem = nullptr; div = -1; }
  void reset(int w, int h) override { W = w; H = h; T = 0; div = -1; sel = -1; }
  void step(float dt, const Params& p) override {
    T += dt;
    int d = 1 + optIndex(p.amount2, 3);
    if (d != div) { setup(d); sel = -1; }
    if (!mem) return;
    int s = optIndex(p.amount, NPRE);
    if (s != sel) {
      if (sel < 0) { preset(s, F, K); blendT = 1.f; clearSeed(); }  // first time (or a new scale): start afresh
      else { fromF = F; fromK = K; preset(s, toF, toK); blendT = 0; seed(3); }  // glide into the new pattern
      sel = s;
    }
    if (blendT < 1.f) {
      blendT = fminf(1.f, blendT + dt / 6.f);
      float e = smoothstepf(0.f, 1.f, blendT);
      F = lerpf(fromF, toF, e); K = lerpf(fromK, toK, e);
    }
    // 1500 steps a second at 1x. As many as fit in ~30 ms a frame (on the board, where FX_NOW_US is a real
    // clock; elsewhere up to 32): past that the pattern grows slower than asked rather than the picture stalling.
    iterAcc += dt * 1500.f;
    const uint32_t t0 = FX_NOW_US();
    int n = 0;
    while (iterAcc >= 1.f && n < 400 && (FX_NOW_US() == 0u ? n < 32 : FX_NOW_US() - t0 < 30000u)) { iterate(); iterAcc -= 1.f; n++; }
    itSince += n;
    if (iterAcc > 1.f) iterAcc = 0;  // running behind
    checkT += dt;
    if (checkT > 2.f) {  // every 2 s: restart a pattern that died out, wake one that stopped changing
      checkT = 0;
      float sum = 0;
      for (int i = 0; i < gw * gh; i++) sum += v[i];
      if (sum / (gw * gh) < 0.002f) clearSeed();
      else {
        float change = 0;
        for (int i = 0; i < NPROBE; i++) {
          const float x = v[(int)((uint32_t)i * 2654435761u % (uint32_t)(gw * gh))];
          change += fabsf(x - probe[i]); probe[i] = x;
        }
        // (per step, so a slow speed setting doesn't look stopped). Growing reads 0.02..0.09 a probe per
        // 3000 steps, a pattern that has all but stopped (cells only drifting into a lattice) under 0.012.
        if (itSince > 0 && change < NPROBE * 0.012f * itSince / 3000.f) { if (++still >= 1) { clearPatch(); still = 0; } }
        else still = 0;
      }
      itSince = 0;
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    if (!mem) { for (int i = 0; i < W * H; i++) out[i] = toRGB(P.s[0]); return; }
    // the pattern at every pixel (straight from the grid at the finest scale, else bilinear)
    if (div == 1) memcpy(cb, v, sizeof(float) * W * H);
    else {
      const float inv = 1.f / div;
      for (int y = 0; y < H; y++) {
        const float gy = (y + 0.5f) * inv - 0.5f;
        const int iy = (int)floorf(gy);
        const float fy = gy - iy;
        const float* r0 = v + ((iy + gh) % gh) * gw;
        const float* r1 = v + ((iy + 1) % gh) * gw;
        for (int x = 0; x < W; x++) {
          const float gx = (x + 0.5f) * inv - 0.5f;
          const int ix = (int)floorf(gx);
          const float fx = gx - ix;
          const int x0 = (ix + gw) % gw, x1 = (ix + 1) % gw;
          cb[y * W + x] = lerpf(lerpf(r0[x0], r0[x1], fx), lerpf(r1[x0], r1[x1], fx), fy);
        }
      }
    }
    // colour it, lit from the upper left for a gentle relief
    const float k = 3.5f * div;
    static const int NL = 128;  // colour by pattern level 0..0.5, looked up rather than worked out per pixel
    Col lut[NL];
    for (int i = 0; i < NL; i++) lut[i] = gradient(P.s, 4, smoothstepf(0.03f, 0.4f, i * (0.5f / (NL - 1))));
    for (int y = 0; y < H; y++) {
      const float* ra = cb + (y ? y - 1 : 0) * W;
      const float* rb = cb + (y + 1 < H ? y + 1 : H - 1) * W;
      for (int x = 0; x < W; x++) {
        const float c = cb[y * W + x];
        const float d = ra[x ? x - 1 : 0] - rb[x + 1 < W ? x + 1 : W - 1];
        const int li = (int)(c * ((NL - 1) / 0.5f) + 0.5f);
        const Col col = mul(lut[li < 0 ? 0 : (li >= NL ? NL - 1 : li)], 1.f + clampf(d * k, -0.35f, 0.35f));
        out[y * W + x] = toRGB(col);
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(reaction, fx::effect<fx::Reaction>("reaction", "Reaction-diffusion")
    .group("science", 40)
    .amount(0)
    .amount2(0)
    .cycleChoices(30)
    .card(R"card(cl:['Background','Middle','Pattern'],amt:'Pattern',amtOpts:['Coral','Cells dividing','Worms','Maze','Spots','Waves'],amt2:'Scale',amt2Opts:['Fine','Medium','Large'],pals:[['Coral reef','#144682','#ff6e46'],['Zebra','#28282e','#e1e1e6'],['Lava','#780c00','#ff780a'],['Bioluminescent','#003c46','#3cffb4'],['Leopard','#5a320a','#e6aa46'],['Moss','#143c14','#78c83c'],['Violet','#3c0a64','#dc50dc'],['Ice','#143c8c','#8cd2ff']])card"));
