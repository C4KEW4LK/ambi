#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Ink in water
#ifndef INK_FULL
#define INK_FULL 0.30f  // average ink per pixel (all three inks) at which the water counts as full
#endif
// Drops of ink fall into still water: heavier than the water, they sink in curling plumes and
// mushroom clouds, then slowly spread and fade. A small fluid simulation (half resolution) moves
// the water; the ink is carried at full resolution. Amount = drops, amount2 = swirl, flag = drops come in
// from any side (else from the top), flag2 = gravity (off: the ink doesn't sink, it just drifts and spreads).
class Ink : public Effect {
  int gw = 0, gh = 0, N = 0;
  float* mem = nullptr;
  float *u = nullptr, *v = nullptr, *u0 = nullptr, *v0 = nullptr, *pr = nullptr, *dv = nullptr, *cu = nullptr, *dn = nullptr;
  float* dye = nullptr;  // 3 planes, W x H (ink 1, 2, 3), plus 3 more for the next step
  float* dye2 = nullptr;
  float dropAcc = 0;
  // drops on their way in: they start above the panel and fall into view, so none just appear
  struct Fall { float x, y, r, mx, my, gone; int ch; bool on; };  // m: the way it's moving (in from its edge); gone: how far in
  static const int NFALL = 4;
  bool grav = true;  // flag2
  // the cycle: 0 drops keep coming until the water is full of ink, 1 hold (no more drops), 2 clear
  // (the ink fades away), then the water settles and it starts again
  int phase = 0, drops = 0; float phaseT = 0, inkTot = 0;
  static const int FULL_DROPS = 16;  // full after this many drops (or this much ink, or 2 minutes)
  static constexpr float FULL = INK_FULL, HOLD = 6.f;
  static const int NRECENT = 3;
  float recent[NRECENT][2] = {{-1, -1}, {-1, -1}, {-1, -1}};  // where the last drops came in
  Fall fall[NFALL] = {};
  struct Pal { Col bg, ink[3]; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{3, 5, 14}, {{255, 40, 160}, {30, 210, 255}, {255, 210, 40}}},     // neon inks
        {{70, 64, 52}, {{8, 10, 26}, {130, 14, 24}, {14, 48, 110}}},        // calligraphy (dim paper)
        {{8, 2, 0}, {{255, 60, 0}, {255, 170, 20}, {200, 20, 10}}},         // fire
        {{1, 6, 16}, {{20, 200, 190}, {220, 240, 255}, {40, 110, 255}}},    // ocean
        {{6, 2, 8}, {{255, 80, 60}, {255, 170, 40}, {200, 40, 140}}},       // sunset
        {{2, 6, 3}, {{60, 200, 80}, {200, 230, 60}, {20, 140, 120}}},       // forest
        {{4, 1, 10}, {{160, 60, 255}, {255, 90, 200}, {80, 120, 255}}},     // violet
        {{2, 4, 10}, {{200, 230, 255}, {120, 180, 255}, {240, 250, 255}}},  // ice
    };
    return P[i % NUM_PALETTES];
  }
  // custom colours: the water and the three inks
  int customColours() const override { return 4; }
  static Pal use(const Params& p) { return p.direct ? Pal{directCol(p, 0), {directCol(p, 1), directCol(p, 2), directCol(p, 3)}} : pal(p.palette); }
  void paletteColours(int i, uint8_t* rgb) const override {
    const Pal& P = pal(i);
    putCol(rgb, 0, P.bg); for (int k = 0; k < 3; k++) putCol(rgb, k + 1, P.ink[k]);
  }
  float gs(const float* f, float x, float y) const {  // bilinear, clamped, grid units
    x = clampf(x, 0.f, gw - 1.001f); y = clampf(y, 0.f, gh - 1.001f);
    int ix = (int)x, iy = (int)y; float fx = x - ix, fy = y - iy;
    const float* a = f + iy * gw + ix;
    return lerpf(lerpf(a[0], a[1], fx), lerpf(a[gw], a[gw + 1], fx), fy);
  }
  float ds(const float* f, float x, float y) const {  // dye, pixel units (pixel centres at +0.5)
    x = clampf(x - 0.5f, 0.f, W - 1.001f); y = clampf(y - 0.5f, 0.f, H - 1.001f);
    int ix = (int)x, iy = (int)y; float fx = x - ix, fy = y - iy;
    const float* a = f + iy * W + ix;
    return lerpf(lerpf(a[0], a[1], fx), lerpf(a[W], a[W + 1], fx), fy);
  }
  void walls() {
    for (int y = 0; y < gh; y++) { u[y * gw] = 0; u[y * gw + gw - 1] = 0; }
    for (int x = 0; x < gw; x++) { v[x] = 0; v[(gh - 1) * gw + x] = 0; }
  }
  void drop(bool anySide) {  // a new drop, just outside an edge (the top, or any of them)
    for (Fall& f : fall)
      if (!f.on) {
        f.r = fminf(W, H) * 0.045f + 1.2f;
        const int side = anySide ? (int)(rng.f() * 4) % 4 : 0;  // 0 top, 1 right, 2 bottom, 3 left
        // across most of the edge, and away from the last few drops (best of a few tries), so
        // they spread over the whole panel instead of bunching up
        auto at = [&](int sd, float a, float& x, float& y) {
          x = sd == 0 || sd == 2 ? W * a : (sd == 1 ? (float)W : 0.f);
          y = sd == 1 || sd == 3 ? H * a : (sd == 2 ? (float)H : 0.f);
        };
        float along = 0.5f, bestD = -1.f;
        for (int t = 0; t < 5; t++) {
          const float a = 0.06f + 0.88f * rng.f();
          float x, y, d = 1e9f;
          at(side, a, x, y);
          for (int k = 0; k < NRECENT; k++)
            if (recent[k][0] >= 0) d = fminf(d, (x - recent[k][0]) * (x - recent[k][0]) + (y - recent[k][1]) * (y - recent[k][1]));
          if (d > bestD) { bestD = d; along = a; }
        }
        for (int k = NRECENT - 1; k > 0; k--) { recent[k][0] = recent[k - 1][0]; recent[k][1] = recent[k - 1][1]; }
        at(side, along, recent[0][0], recent[0][1]);
        const float out = f.r + 1.f;
        if (side == 0) { f.x = W * along; f.y = -out; f.mx = 0; f.my = 1; }
        else if (side == 1) { f.x = W + out; f.y = H * along; f.mx = -1; f.my = 0; }
        else if (side == 2) { f.x = W * along; f.y = H + out; f.mx = 0; f.my = -1; }
        else { f.x = -out; f.y = H * along; f.mx = 1; f.my = 0; }
        f.gone = -out; f.ch = rng.next() % 3; f.on = true;
        return;
      }
  }
  // the drop where it is now (what's on the panel), leaving a little trail behind; rs / amt thin it
  void stamp(const Fall& f, float rs = 1.f, float amt = 1.4f) {
    const float x = f.x, y = f.y, r = f.r * rs;
    for (int yy = (int)fmaxf(0.f, y - r - 1); yy <= (int)(y + r + 1) && yy < H; yy++)
      for (int xx = (int)fmaxf(0.f, x - r - 1); xx <= (int)(x + r + 1) && xx < W; xx++) {
        float d = sqrtf((xx + 0.5f - x) * (xx + 0.5f - x) + (yy + 0.5f - y) * (yy + 0.5f - y));
        float& k = dye[f.ch * W * H + yy * W + xx];
        k = fmaxf(k, amt * clampf(r - d + 0.5f, 0.f, 1.f));
      }
  }
  void falling(float h) {
    // how far in it has fully arrived and the water takes over. With no gravity to carry the ink on,
    // each drop goes in as a jet a third of the way across, pushing the water ahead of it
    const float stop = fminf(W, H) * (grav ? 0.06f : 0.33f);
    for (Fall& f : fall) {
      if (!f.on) continue;
      const float stepIn = fminf(70.f * h, stop - f.gone);
      f.gone += stepIn; f.x += f.mx * stepIn; f.y += f.my * stepIn;
      if (grav) stamp(f);
      else {  // a jet sheds less and less ink as it goes, then the head it ends in
        const float s = f.gone / stop;
        if (f.gone < stop) stamp(f, 1.f - 0.6f * s, 1.4f * fmaxf(0.22f, 1.f - 2.2f * s));
        else stamp(f, 0.9f, 1.4f);
      }
      const int gx = (int)(clampf(f.x, 0.f, W - 1.f) * 0.5f), gy = (int)(clampf(f.y, 0.f, H - 1.f) * 0.5f);
      if (f.gone < stop) {  // still coming in: the water just ahead of it starts moving its way
        const float push = grav ? 20.f : 60.f;
        if (gx > 0 && gy > 0 && gx < gw - 1 && gy < gh - 1) { u[gy * gw + gx] += f.mx * push * h; v[gy * gw + gx] += f.my * push * h; }
        continue;
      }
      // arrived moving in (as drops always did), with a little sideways wobble
      for (int dy = -1; dy <= 2; dy++)
        for (int dx = -1; dx <= 1; dx++) {
          int X = gx + (f.mx != 0 ? dy * (int)f.mx : dx), Y = gy + (f.my != 0 ? dy * (int)f.my : dx);
          if (X > 0 && Y > 0 && X < gw - 1 && Y < gh - 1) {
            const float w = (rng.f() - 0.5f) * 3.f, kick = f.my > 0 && grav ? 14.f : 26.f;  // from the sides and below (or with no gravity to help) it pushes harder
            u[Y * gw + X] += f.mx * kick + f.my * w; v[Y * gw + X] += f.my * kick + f.mx * w;
          }
        }
      f.on = false;
    }
  }
  void sim(float h, const Params& p) {
    const int WH = W * H;
    // ink is heavier than water: it sinks toward "down" (the real one, if the board can tell)
    if (grav) {
    float dx = 0.f, dy = 1.f;
    if (p.imu) { float l = sqrtf(p.gx * p.gx + p.gy * p.gy); if (l > 0.5f) { dx = p.gx / l; dy = p.gy / l; } }
    for (int y = 0; y < gh; y++)
      for (int x = 0; x < gw; x++) {
        int a = (2 * y) * W + 2 * x;
        float s = 0;
        for (int c = 0; c < 3; c++) { const float* d = dye + c * WH; s += d[a] + d[a + 1] + d[a + W] + d[a + W + 1]; }
        dn[y * gw + x] = s * 0.25f;
      }
    const float buoy = 26.f;
    for (int i = 0; i < N; i++) { u[i] += buoy * dn[i] * dx * h; v[i] += buoy * dn[i] * dy * h; }
    }
    // vorticity confinement keeps the curls alive
    const float eps = 1.f + 9.f * p.amount2;
    for (int y = 1; y < gh - 1; y++)
      for (int x = 1; x < gw - 1; x++) {
        int i = y * gw + x;
        cu[i] = 0.5f * ((v[i + 1] - v[i - 1]) - (u[i + gw] - u[i - gw]));
      }
    for (int y = 2; y < gh - 2; y++)
      for (int x = 2; x < gw - 2; x++) {
        int i = y * gw + x;
        float nx = 0.5f * (fabsf(cu[i + 1]) - fabsf(cu[i - 1])), ny = 0.5f * (fabsf(cu[i + gw]) - fabsf(cu[i - gw]));
        float l = sqrtf(nx * nx + ny * ny) + 1e-5f;
        nx /= l; ny /= l;
        u[i] += eps * ny * cu[i] * h;
        v[i] -= eps * nx * cu[i] * h;
      }
    // carry the water along itself
    memcpy(u0, u, sizeof(float) * N); memcpy(v0, v, sizeof(float) * N);
    for (int y = 0; y < gh; y++)
      for (int x = 0; x < gw; x++) {
        int i = y * gw + x;
        float bx = x - u0[i] * h, by = y - v0[i] * h;
        u[i] = gs(u0, bx, by); v[i] = gs(v0, bx, by);
      }
    walls();
    // make it incompressible (pressure solve, warm-started)
    for (int y = 1; y < gh - 1; y++)
      for (int x = 1; x < gw - 1; x++) { int i = y * gw + x; dv[i] = 0.5f * (u[i + 1] - u[i - 1] + v[i + gw] - v[i - gw]); }
    for (int it = 0; it < 24; it++)
      for (int y = 1; y < gh - 1; y++)
        for (int x = 1; x < gw - 1; x++) {
          int i = y * gw + x;
          float l = x > 1 ? pr[i - 1] : pr[i], r = x < gw - 2 ? pr[i + 1] : pr[i];
          float t = y > 1 ? pr[i - gw] : pr[i], b = y < gh - 2 ? pr[i + gw] : pr[i];
          pr[i] = (l + r + t + b - dv[i]) * 0.25f;
        }
    for (int y = 1; y < gh - 1; y++)
      for (int x = 1; x < gw - 1; x++) {
        int i = y * gw + x;
        float l = x > 1 ? pr[i - 1] : pr[i], r = x < gw - 2 ? pr[i + 1] : pr[i];
        float t = y > 1 ? pr[i - gw] : pr[i], b = y < gh - 2 ? pr[i + gw] : pr[i];
        u[i] -= 0.5f * (r - l); v[i] -= 0.5f * (b - t);
      }
    walls();
    const float damp = 1.f - 0.25f * h;
    for (int i = 0; i < N; i++) { u[i] *= damp; v[i] *= damp; }
    // carry the ink (full resolution), slowly diluting it
    float tot = 0;
    for (int i = 0; i < 3 * WH; i++) tot += dye[i];
    inkTot = tot / WH;
    const float fadeK = expf(-h * (phase == 2 ? 2.2f : 0.05f));  // clearing: gone in about 2 s
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        float gx = (x + 0.5f) * 0.5f - 0.5f, gy = (y + 0.5f) * 0.5f - 0.5f;
        float bx = x + 0.5f - 2.f * gs(u, gx, gy) * h, by = y + 0.5f - 2.f * gs(v, gx, gy) * h;
        for (int c = 0; c < 3; c++) dye2[c * WH + y * W + x] = ds(dye + c * WH, bx, by) * fadeK;
      }
    float* t = dye; dye = dye2; dye2 = t;
  }
 public:
  bool atBreak() const override { return phase == 2; }
  ~Ink() { free(mem); }
  void release() override { free(mem); mem = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; dropAcc = 0.7f; phase = 0; phaseT = 0; inkTot = 0; drops = 0;
    for (Fall& f : fall) f.on = false;
    gw = w / 2; gh = h / 2; N = gw * gh;
    free(mem);
    mem = (float*)calloc(8 * N + 6 * w * h, sizeof(float));
    if (!mem) return;
    u = mem; v = u + N; u0 = v + N; v0 = u0 + N; pr = v0 + N; dv = pr + N; cu = dv + N; dn = cu + N;
    dye = dn + N; dye2 = dye + 3 * w * h;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!mem) return;
    phaseT += dt;
    if (phase == 0) {
      dropAcc += dt * (0.08f + 0.6f * p.amount);
      if (dropAcc >= 1.f) { dropAcc -= 1.f; drop(p.flag); drops++; }
      if (drops >= FULL_DROPS || inkTot > FULL || phaseT > 120.f) { phase = 1; phaseT = 0; }
    } else if (phase == 1) {
      if (phaseT > HOLD) { phase = 2; phaseT = 0; }
    } else if (inkTot < 0.004f || phaseT > 6.f) {  // clear water: still it, and begin again
      memset(mem, 0, sizeof(float) * (8 * N + 6 * W * H));
      phase = 0; phaseT = 0; inkTot = 0; dropAcc = 0.7f; drops = 0;
    }
    int ns = (int)ceilf(dt / 0.034f);
    if (ns > 3) ns = 3;
    grav = p.flag2;
    for (int k = 0; k < ns; k++) { falling(dt / ns); sim(dt / ns, p); }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal P = use(p);
    const int WH = W * H;
    for (int y = 0; y < H; y++) {
      Col bg = mul(P.bg, 1.12f - 0.24f * y / H);  // light from above
      for (int x = 0; x < W; x++) {
        int i = y * W + x;
        if (!mem) { out[i] = toRGB(bg); continue; }
        float c0 = dye[i], c1 = dye[WH + i], c2 = dye[2 * WH + i], s = c0 + c1 + c2;
        Col c = bg;
        if (s > 1e-4f) {
          Col ink = mul(add(add(mul(P.ink[0], c0), mul(P.ink[1], c1)), mul(P.ink[2], c2)), 1.f / s);
          c = mix(bg, ink, 1.f - expf(-1.8f * s));
        }
        out[i] = toRGB(c);
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(ink, fx::effect<fx::Ink>("ink", "Ink in water")
    .group("water", 80)
    .amount2(50)
    .flag2(1)
    .card(R"card(tog2:'Drops from any side',tog3:'Gravity',cc:['Water','Ink 1','Ink 2','Ink 3'],cl:['Water','Ink','Ink 2'],amt:'Drops',amt2:'Swirl',pals:[['Neon inks','#ff28a0','#1ed2ff'],['Calligraphy','#464034','#820e18'],['Fire','#ff3c00','#ffaa14'],['Ocean','#14c8be','#2870ff'],['Sunset','#ff503c','#c8288c'],['Forest','#3cc850','#c8e63c'],['Violet','#a03cff','#ff5ac8'],['Ice','#78b4ff','#f0faff']])card"));
