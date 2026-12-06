#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Ink in water
#ifndef INK_FULL
#define INK_FULL 0.30f  // average ink per pixel (all three inks) at which the water counts as full
#endif
// Drops of ink fall into still water: heavier than the water, they sink in curling plumes and
// mushroom clouds, then slowly spread and fade. A small fluid simulation (half resolution) moves
// the water; the ink is carried at full resolution. Amount = drops, amount2 = swirl, flag = drops come in
// from any side (else from the top), flag2 = gravity (off: the ink doesn't sink, it just drifts and spreads),
// amount3 = momentum (Low / Medium / High): how long the water keeps moving once a drop has pushed it (and,
// with gravity, how hard drops push as they arrive). Water pushed in one spot turns into a pair of opposite
// swirls (the 2D view of a vortex ring), which carries the drop on as a mushroom even with no gravity.
class Ink : public Effect {
  int gw = 0, gh = 0, N = 0;
  float* mem = nullptr;
  float *u = nullptr, *v = nullptr, *u0 = nullptr, *v0 = nullptr, *pr = nullptr, *dv = nullptr, *cu = nullptr, *dn = nullptr;
  // the ink, W x H pixels of 3 floats (ink 1, 2, 3) side by side, and the same again for the next step.
  // Side by side, not as 3 planes: the planes were 32 KB apart in PSRAM, so reading 3 and writing 3 of
  // them at once kept evicting each other from the cache (most reads missed, ~0.5 us each)
  float* dye = nullptr;
  float* dye2 = nullptr;
  float dropAcc = 0;
  // drops on their way in: they start above the panel and fall into view, so none just appear
  struct Fall { float x, y, r, mx, my, gone; int ch; bool on; };  // m: the way it's moving (in from its edge); gone: how far in
  static const int NFALL = 4;
  bool grav = true;  // flag2
  int mom = 0;       // amount3: momentum, 0 Low (the original behaviour), 1 Medium, 2 High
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
        float& k = dye[(yy * W + xx) * 3 + f.ch];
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
      if (!grav) {
        // no gravity: the water round the drop's head is brought up to the drop's own speed all the way
        // in, so the water is already carrying the ink when the drop stops being drawn and nothing changes
        // suddenly there (a single kick on arrival made the head burst apart). The pressure step turns the
        // moving patch into a pair of swirls behind it, which build up as it goes and carry it on.
        const float SPEED = 35.f;  // the drop's 70 px a second, in grid cells a second
        const float a = fminf(1.f, 10.f * h);
        for (int j = -2; j <= 1; j++)        // from 2 cells behind the head to 1 ahead
          for (int k = -2; k <= 2; k++) {    // and 2 either side
            int X = gx + (f.mx != 0 ? j * (int)f.mx : k), Y = gy + (f.my != 0 ? j * (int)f.my : k);
            if (X <= 0 || Y <= 0 || X >= gw - 1 || Y >= gh - 1) continue;
            const float wgt = a * (1.f - 0.2f * k * k) * (j == 1 ? 0.5f : 1.f);
            const int i = Y * gw + X;
            u[i] += (f.mx * SPEED - u[i]) * wgt; v[i] += (f.my * SPEED - v[i]) * wgt;
          }
        if (f.gone >= stop) f.on = false;  // arrived: the moving water carries it on from here
        continue;
      }
      if (f.gone < stop) {  // still coming in: the water just ahead of it starts moving its way
        const float push = 20.f;
        if (gx > 0 && gy > 0 && gx < gw - 1 && gy < gh - 1) { u[gy * gw + gx] += f.mx * push * h; v[gy * gw + gx] += f.my * push * h; }
        continue;
      }
      // arrived moving in (as drops always did), with a little sideways wobble. More momentum: a wider,
      // harder push (strongest in the middle, as a drop is), which the pressure step rolls into a vortex pair
      static const float KICK[3] = {1.f, 1.7f, 2.4f};
      const int across = mom ? 2 : 1, ahead = mom ? 3 : 2;
      for (int dy = -1; dy <= ahead; dy++)
        for (int dx = -across; dx <= across; dx++) {
          int X = gx + (f.mx != 0 ? dy * (int)f.mx : dx), Y = gy + (f.my != 0 ? dy * (int)f.my : dx);
          if (X > 0 && Y > 0 && X < gw - 1 && Y < gh - 1) {
            const float w = (rng.f() - 0.5f) * 3.f;
            const float shape = mom ? 1.f - 0.18f * dx * dx : 1.f;
            const float kick = (f.my > 0 ? 14.f : 26.f) * KICK[mom] * shape;  // from the sides and below it pushes harder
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
        const float* d = dye + ((2 * y) * W + 2 * x) * 3, *e = d + 3 * W;
        dn[y * gw + x] = 0.25f * (d[0] + d[1] + d[2] + d[3] + d[4] + d[5] + e[0] + e[1] + e[2] + e[3] + e[4] + e[5]);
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
        const float il = fastRsqrt(nx * nx + ny * ny + 1e-10f);
        nx *= il; ny *= il;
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
    static const float DAMP[3] = {0.25f, 0.08f, 0.03f};  // speed lost a second, by momentum
    const float damp = 1.f - DAMP[mom] * h;
    for (int i = 0; i < N; i++) { u[i] *= damp; v[i] *= damp; }
    // carry the ink (full resolution), slowly diluting it, and add up how much there is
    const float fadeK = expf(-h * (phase == 2 ? 2.2f : 0.05f));  // clearing: gone in about 2 s
    float tot = 0;
    for (int y = 0; y < H; y++) {
      // the water's velocity at this pixel (bilinear from the half-resolution grid, shared by u and v)
      const float gy = clampf((y + 0.5f) * 0.5f - 0.5f, 0.f, gh - 1.001f);
      const int iy = (int)gy; const float fy = gy - iy;
      float* o = dye2 + y * W * 3;
      for (int x = 0; x < W; x++, o += 3) {
        const float gx = clampf((x + 0.5f) * 0.5f - 0.5f, 0.f, gw - 1.001f);
        const int ix = (int)gx; const float fx = gx - ix;
        const int g = iy * gw + ix;
        const float vu = lerpf(lerpf(u[g], u[g + 1], fx), lerpf(u[g + gw], u[g + gw + 1], fx), fy);
        const float vv = lerpf(lerpf(v[g], v[g + 1], fx), lerpf(v[g + gw], v[g + gw + 1], fx), fy);
        // where this pixel's ink was a moment ago: bilinear from there, all three inks at once
        const float px = clampf(x - 2.f * vu * h, 0.f, W - 1.001f), py = clampf(y - 2.f * vv * h, 0.f, H - 1.001f);
        const int jx = (int)px, jy = (int)py; const float ax = px - jx, ay = py - jy;
        const float w11 = ax * ay, w10 = ay - w11, w01 = ax - w11, w00 = 1.f - ax - ay + w11;
        const float* a = dye + (jy * W + jx) * 3, *b = a + 3 * W;
        for (int c = 0; c < 3; c++) {
          const float k = (a[c] * w00 + a[c + 3] * w01 + b[c] * w10 + b[c + 3] * w11) * fadeK;
          o[c] = k; tot += k;
        }
      }
    }
    inkTot = tot / WH;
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
    // steps of up to 0.07 s (the sim stays stable with long steps). Shorter ones made a slow frame
    // need more steps, which made the next frame slower still, down to ~9 fps above 1x speed
    int ns = (int)ceilf(dt / 0.07f);
    if (ns > 3) ns = 3;
    grav = p.flag2;
    mom = optIndex(p.amount3, 3);
    for (int k = 0; k < ns; k++) { falling(dt / ns); sim(dt / ns, p); }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal P = use(p);
    // how much the ink covers the water: 1 - exp(-1.8 s), from a table (s = 0..4 in 256 steps)
    static float cover[258];
    static bool coverOk = false;
    if (!coverOk) { for (int k = 0; k < 258; k++) cover[k] = 1.f - expf(-1.8f * k * (4.f / 256.f)); coverOk = true; }
    for (int y = 0; y < H; y++) {
      Col bg = mul(P.bg, 1.12f - 0.24f * y / H);  // light from above
      for (int x = 0; x < W; x++) {
        int i = y * W + x;
        if (!mem) { out[i] = toRGB(bg); continue; }
        const float* d = dye + i * 3;
        const float c0 = d[0], c1 = d[1], c2 = d[2], s = c0 + c1 + c2;
        Col c = bg;
        if (s > 1e-4f) {
          Col ink = mul(add(add(mul(P.ink[0], c0), mul(P.ink[1], c1)), mul(P.ink[2], c2)), fastRecip(s));
          const float q = fminf(s, 3.999f) * 64.f; const int k = (int)q;
          c = mix(bg, ink, lerpf(cover[k], cover[k + 1], q - k));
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
    .amount3(50)
    .flag2(1)
    .card(R"card(tog2:'Drops from any side',tog3:'Gravity',cc:['Water','Ink 1','Ink 2','Ink 3'],cl:['Water','Ink','Ink 2'],amt:'Drops',amt2:'Swirl',amt3:'Momentum',amt3Opts:['Low','Medium','High'],pals:[['Neon inks','#ff28a0','#1ed2ff'],['Calligraphy','#464034','#820e18'],['Fire','#ff3c00','#ffaa14'],['Ocean','#14c8be','#2870ff'],['Sunset','#ff503c','#c8288c'],['Forest','#3cc850','#c8e63c'],['Violet','#a03cff','#ff5ac8'],['Ice','#78b4ff','#f0faff']])card"));
