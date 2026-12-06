#include "body_flow.h"

namespace fx {

// ---------------------------------------------------------------- Vortex street
// Flow past an object (cylinder, square, diamond, flat plate or triangle): vortices peel off its top and
// bottom in turn and drift downstream as a von Karman vortex street, made visible by streams of smoke
// released at the object. Point vortices (with soft cores) plus the smooth flow round the object (solved
// for its shape, see body_flow.h) give the velocity; the smoke is carried along with it. Amount = object
// size, amount2 = smoke, amount3 = shape (dropdown), flag = colour the whole flow: the
// water arriving above the centre line is one colour, below it the other, and the wake winds the two
// together. Flow runs along the long side.
class Vortex : public Effect {
  static const int MAXV = 48, MAXP = 3000, GX = 33, GY = 17;
  struct Vx { float x, y, g, age; };  // circulation builds up over the first moments (no jolt)
  struct Pt { float x, y, age; uint8_t side, w; };  // w: weight across the stream (soft edges)
  Vx vx[MAXV]; int nv = 0;
  Pt* pt = nullptr; int np = 0;
  float *gu = nullptr, *gv = nullptr;  // velocity on a coarse grid, in flow coordinates (allocated with pt)
  float *dyeMem = nullptr, *dye = nullptr, *dye2 = nullptr;  // colour carried by the flow, one cell per pixel
                                                             // (flow coordinates); two buffers in one block
  float dyeT = 0;
  float* sm = nullptr;  // smoke gathered for drawing (r, g, b planes), then softened
  int DL = 0, DS = 0;
  float L = 128, S = 64, U = 30, R = 6, cx = 30, cy = 32, shedT = 0, emitAcc = 0;
  float h = 6;  // half the object's height across the flow
  int nextSide = 0, sizeSel = -1, shape = 0;
  FlowBody body;
  enum { CYLINDER, SQUARE, DIAMOND, PLATE, TRIANGLE, NSHAPES };
  void makeBody() {
    body.clear();
    if (shape == CYLINDER) body.addCircle(cx, cy, R);
    else if (shape == SQUARE) { static const float q[] = {-1, -1, 1, -1, 1, 1, -1, 1}; body.setPoly(q, 4, cx, cy, R * 0.88f, 0); }
    else if (shape == DIAMOND) { static const float q[] = {-1, 0, 0, -1, 1, 0, 0, 1}; body.setPoly(q, 4, cx, cy, R * 1.2f, 0); }
    else if (shape == PLATE) { const float t = 0.95f / (R * 1.3f); const float q[] = {-t, -1, t, -1, t, 1, -t, 1}; body.setPoly(q, 4, cx, cy, R * 1.3f, 0); }
    else { static const float q[] = {-1.1f, 0, 0.75f, -1.15f, 0.75f, 1.15f}; body.setPoly(q, 3, cx, cy, R, 0); }
    body.build(U, U * cy, 0, 0);
    h = body.halfD();
  }
  struct Pal { Col bg, a, b, cyl; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{2, 4, 12}, {60, 170, 255}, {255, 110, 60}, {200, 200, 210}},   // blue / orange
        {{0, 0, 0}, {230, 230, 240}, {150, 160, 190}, {90, 90, 100}},     // smoke
        {{4, 0, 8}, {255, 60, 200}, {80, 230, 255}, {220, 200, 255}},     // neon
        {{6, 2, 0}, {255, 160, 30}, {200, 40, 10}, {255, 220, 170}},      // fire
        {{1, 4, 1}, {90, 220, 80}, {220, 220, 60}, {200, 220, 190}},     // forest
        {{0, 2, 8}, {200, 230, 255}, {80, 140, 255}, {220, 230, 255}},   // ice
        {{6, 1, 6}, {255, 90, 90}, {255, 190, 60}, {255, 220, 200}},     // sunset
        {{3, 0, 8}, {170, 80, 255}, {60, 200, 255}, {220, 210, 255}},    // violet
    };
    return P[i % NUM_PALETTES];
  }
  // velocity of the shed vortices at (x, y) in flow coordinates (x along the flow); the smooth flow
  // round the object is added from body (see gridVel)
  void vel(float x, float y, float& u, float& v) const {
    const float R2 = h * h;
    u = v = 0;
    for (int i = 0; i < nv; i++) {
      float ex = x - vx[i].x, ey = y - vx[i].y, d2 = ex * ex + ey * ey + R2 * 0.35f;
      float f = vx[i].g * smoothstepf(0.f, 0.8f, vx[i].age) / (6.2832f * d2);
      u -= f * ey; v += f * ex;
    }
  }
  void gridVel(float x, float y, float& u, float& v) const {
    float gxf = clampf(x / L * (GX - 1), 0.f, GX - 1.001f), gyf = clampf(y / S * (GY - 1), 0.f, GY - 1.001f);
    int ix = (int)gxf, iy = (int)gyf; float fx = gxf - ix, fy = gyf - iy;
    int k = iy * GX + ix;
    float bu, bv; body.baseAt(x, y, bu, bv);
    u = bu + lerpf(lerpf(gu[k], gu[k + 1], fx), lerpf(gu[k + GX], gu[k + GX + 1], fx), fy);
    v = bv + lerpf(lerpf(gv[k], gv[k + 1], fx), lerpf(gv[k + GX], gv[k + GX + 1], fx), fy);
  }
  void toScreen(float x, float y, float& sx, float& sy) const {
    if (W >= H) { sx = x; sy = y; } else { sx = y; sy = x; }
  }
 public:
  ~Vortex() { free(pt); free(gu); free(dyeMem); free(sm); }
  void release() override { body.release(); free(pt); free(gu); free(dyeMem); free(sm); pt = nullptr; gu = gv = nullptr; dyeMem = dye = dye2 = sm = nullptr; }
  // the dye arriving from upstream: which side of the centre line it is on, softened a little
  float inflow(float y) const { return smoothstepf(-1.5f, 1.5f, y - cy); }
  void resetDye() {
    if (!dye) return;
    for (int j = 0; j < DS; j++) { float c = inflow(j + 0.5f); for (int i = 0; i < DL; i++) dye[j * DL + i] = c; }
  }
  float dyeAt(float x, float y) const {
    if (x < 0.5f) return inflow(y);
    float fx = clampf(x - 0.5f, 0.f, DL - 1.001f), fy = clampf(y - 0.5f, 0.f, DS - 1.001f);
    int ix = (int)fx, iy = (int)fy; fx -= ix; fy -= iy;
    const float* d = dye + iy * DL + ix;
    return lerpf(lerpf(d[0], d[1], fx), lerpf(d[DL], d[DL + 1], fx), fy);
  }
  // move the dye along with the flow (semi-Lagrangian: look back along the velocity)
  void advectDye(float dt) {
    for (int j = 0; j < DS; j++)
      for (int i = 0; i < DL; i++) {
        float x = i + 0.5f, y = j + 0.5f, u, v; gridVel(x, y, u, v);
        float mx = x - u * dt * 0.5f, my = y - v * dt * 0.5f; gridVel(mx, my, u, v);  // midpoint
        dye2[j * DL + i] = dyeAt(x - u * dt, y - v * dt);
      }
    float* t = dye; dye = dye2; dye2 = t;
  }
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    L = (float)(w > h ? w : h); S = (float)(w > h ? h : w);
    free(pt);
    pt = (Pt*)malloc(sizeof(Pt) * MAXP);
    free(gu);
    gu = (float*)calloc(GX * GY * 2, sizeof(float)); gv = gu + GX * GY;
    DL = (int)L; DS = (int)S;
    free(dyeMem);
    free(sm);
    sm = (float*)malloc(sizeof(float) * 3 * W * H);
    dye = dyeMem = (float*)malloc(sizeof(float) * DL * DS * 2); dye2 = dye ? dye + DL * DS : nullptr;
    body.alloc((int)L, (int)S);
    np = 0; nv = 0; sizeSel = -1; shedT = 0; emitAcc = 0; dyeT = 0;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!pt || !gu) return;
    U = L * 0.22f;
    const int shp = optIndex(p.amount3, NSHAPES), sz = (int)(p.amount * 10.f) + 16 * shp;
    if (sz != sizeSel) {
      sizeSel = sz; shape = shp; R = S * (0.07f + 0.07f * p.amount); cx = L * 0.2f; cy = S * 0.5f;
      makeBody(); nv = 0; np = 0; resetDye();
    }
    // shedding: alternate sides, Strouhal number about 0.2
    const float period = 0.2f * U / (2.f * h);
    shedT += dt;
    if (shedT > 0.5f / period) {
      shedT = 0;
      if (nv >= MAXV) { for (int i = 1; i < nv; i++) vx[i - 1] = vx[i]; nv--; }
      float sgn = nextSide ? 1.f : -1.f;  // top side sheds clockwise, bottom anticlockwise
      vx[nv++] = {body.rearX + h * 0.1f, cy + sgn * h * 0.75f, -sgn * 2.4f * 3.1416f * h * U * 0.55f, 0.f};
      nextSide ^= 1;
    }
    // coarse velocity grid
    for (int j = 0; j < GY; j++)
      for (int i = 0; i < GX; i++) vel(i * L / (GX - 1), j * S / (GY - 1), gu[j * GX + i], gv[j * GX + i]);
    // vortices drift with the flow (slower than it, as in a real street) and push each other
    for (int i = 0; i < nv; i++) {
      float u, v; gridVel(vx[i].x, vx[i].y, u, v);
      vx[i].x += (u * 0.85f) * dt; vx[i].y += v * 0.5f * dt; vx[i].age += dt;
    }
    int k = 0;
    for (int i = 0; i < nv; i++) if (vx[i].x < L + h * 4.f) vx[k++] = vx[i];
    nv = k;
    // smoke released just behind the top and bottom of the cylinder
    emitAcc += dt * (120.f + 900.f * p.amount2);
    while (emitAcc >= 1.f) {
      emitAcc -= 1.f;
      if (np >= MAXP) break;
      // released across a band reaching out from the cylinder, densest in its middle and fading to
      // nothing at both edges, so the streams are wide and soft across the flow
      int side = rng.next() & 1;
      float u = rng.f(), w = fsin(3.1416f * u), x, y;
      if (shape == CYLINDER) {
        float a = (side ? 1.f : -1.f) * (1.45f + 0.3f * rng.f()), r = R * (1.02f + 0.75f * u);
        x = cx + r * cosf(a); y = cy + r * sinf(a);
      } else {  // the same band, reaching out from the object's top or bottom edge
        x = (side ? body.botX : body.topX) + (rng.f() - 0.6f) * 0.3f * h;
        y = side ? body.botY + h * (0.02f + 0.75f * u) : body.topY - h * (0.02f + 0.75f * u);
        body.pushOut(x, y, 0.3f);
      }
      pt[np++] = {x, y, 0.f, (uint8_t)side, (uint8_t)(255.f * w * w)};
    }
    k = 0;
    for (int i = 0; i < np; i++) {
      Pt& q = pt[i];
      float u, v; gridVel(q.x, q.y, u, v);
      float mx = q.x + u * dt * 0.5f, my = q.y + v * dt * 0.5f, u2, v2;  // midpoint step
      gridVel(mx, my, u2, v2);
      q.x += u2 * dt; q.y += v2 * dt; q.age += dt;
      body.pushOut(q.x, q.y, 0.f);
      if (q.x < L + 1.f && q.y > -2.f && q.y < S + 2.f) pt[k++] = q;
    }
    np = k;
    // the coloured flow: moved in steps of about a pixel, which keeps its edges crisp
    if (p.flag && dye) {
      dyeT += dt;
      if (dyeT * U >= 1.f) { advectDye(dyeT); dyeT = 0; }
    }
  }
  // blur one line of the smoke buffer in place with a [1 2 1] kernel (n samples, stride st)
  static void blur121(float* v, int n, int st) {
    float prev = v[0];
    for (int i = 0; i < n; i++) {
      float cur = v[i * st], next = i + 1 < n ? v[(i + 1) * st] : cur;
      v[i * st] = (prev + 2.f * cur + next) * 0.25f; prev = cur;
    }
  }
  int customColours() const override { return 4; }  // top flow, bottom flow, smoke 1, smoke 2 (see draw)
  void paletteColours(int i, uint8_t* rgb) const override {
    const Pal& P = pal(i);
    putCol(rgb, 0, mix(P.bg, P.b, 0.55f)); putCol(rgb, 1, mix(P.bg, P.a, 0.55f)); putCol(rgb, 2, P.b); putCol(rgb, 3, P.a);
  }
  void draw(RGB* out, const Params& p) override {
    Pal P = pal(p.palette);
    const bool flow = p.flag && dye;
    Col ca = mix(P.bg, P.a, 0.55f), cb = mix(P.bg, P.b, 0.55f);  // the coloured flow, dimmed
    Col smoke[2] = {P.b, P.a};  // smoke from the top side, the bottom side
    const bool direct = p.direct != nullptr;  // custom colours: top flow, bottom flow, smoke 1, smoke 2
    if (direct) {
      auto C = [&](int k) { return Col{(float)p.direct[k * 3], (float)p.direct[k * 3 + 1], (float)p.direct[k * 3 + 2]}; };
      cb = C(0); ca = C(1); smoke[0] = C(2); smoke[1] = C(3);
      P.bg = flow ? Col{0, 0, 0} : mul(mix(cb, ca, 0.5f), 0.06f);
    }
    if (!sm) {
      for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg);
    } else {
      // smoke is gathered into a buffer and softened, so the streams read as smoke, not dots
      const int N = W * H;
      float *sr = sm, *sg = sm + N, *sb = sm + 2 * N;
      memset(sm, 0, sizeof(float) * 3 * N);
      for (int i = 0; pt && i < np; i++) {
        const Pt& q = pt[i];
        float sx, sy; toScreen(q.x, q.y, sx, sy);
        // fades in gently as it leaves the cylinder, thins slowly downstream, fades at the end
        float a = 0.75f * (q.w * (1.f / 255.f)) * smoothstepf(0.f, 1.2f, q.age) * (1.f - smoothstepf(L * 0.75f, L, q.x)) * (0.45f + 0.55f * expf(-q.age * 0.12f));
        // colour: pale where it is released, deepening to the side's colour as it is carried off
        // (over the coloured flow it stays pale, so it shows up against both colours)
        Col c = direct ? smoke[q.side]
                       : flow ? mix(mix(P.a, P.b, 0.5f), Col{255, 255, 255}, 0.4f)
                              : mix(mix(P.a, P.b, 0.5f), smoke[q.side], smoothstepf(0.f, 2.5f, q.age));
        int x0 = (int)floorf(sx - 0.5f), y0 = (int)floorf(sy - 0.5f);
        float fx = sx - 0.5f - x0, fy = sy - 0.5f - y0;
        for (int k = 0; k < 4; k++) {
          int x = x0 + (k & 1), y = y0 + (k >> 1);
          if (x < 0 || y < 0 || x >= W || y >= H) continue;
          float w = a * ((k & 1) ? fx : 1.f - fx) * ((k >> 1) ? fy : 1.f - fy);
          int o = y * W + x; sr[o] += c.r * w; sg[o] += c.g * w; sb[o] += c.b * w;
        }
      }
      for (int ch = 0; ch < 3; ch++) {
        float* b = sm + ch * N;
        for (int pass = 0; pass < 2; pass++) {
          for (int y = 0; y < H; y++) blur121(b + y * W, W, 1);
          for (int x = 0; x < W; x++) blur121(b + x, H, W);
        }
      }
      for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
          int o = y * W + x;
          Col c = P.bg;
          if (flow) { float fxp = W >= H ? x : y, fyp = W >= H ? y : x; c = mix(cb, ca, dye[(int)fyp * DL + (int)fxp]); }
          c.r += sr[o]; c.g += sg[o]; c.b += sb[o];
          out[o] = toRGB(c);
        }
    }
    if (shape == CYLINDER) { float sx, sy; toScreen(cx, cy, sx, sy); shadedBall(out, W, H, sx, sy, R, P.cyl); }
    else body.draw(out, W, H, W < H, P.cyl);
  }
};

}  // namespace fx

FX_REGISTER(vortex, fx::effect<fx::Vortex>("vortex", "Vortex street")
    .group("science", 10)
    .amount2(50)
    .amount3(0)
    .card(R"card(tog2:'Colour the flow',cl:['Background','Smoke','Object'],cc:['Top flow','Bottom flow','Smoke 1','Smoke 2'],amt:'Object size',amt3:'Shape',amt3Opts:['Cylinder','Square','Diamond','Flat plate','Triangle'],amt2:'Smoke',pals:[['Blue / orange','#3caaff','#ff6e3c'],['Smoke','#969fbe','#e6e6f0'],['Neon','#ff3cc8','#50e6ff'],['Fire','#c8280a','#ffa01e'],['Forest','#5adc50','#dcdc3c'],['Ice','#508cff','#dce6ff'],['Sunset','#ff5a5a','#ffbe3c'],['Violet','#aa50ff','#3cc8ff']])card"));
