#include "body_flow.h"

namespace fx {

// ---------------------------------------------------------------- Wind tunnel
// A smoke rake on the left lets out evenly spaced streams of smoke that flow past an object: an airfoil,
// a racing car (front wing, body and rear wing, each with its own downforce), a ball, a flat plate, a square, a wedge, a teardrop or a cow. The smooth flow round the object is
// solved for its shape (body_flow.h, with lift for the airfoil and teardrop); bluff objects, and the
// airfoil once it stalls, shed vortices that roll the streams up into a turbulent wake.
// amount = object (dropdown), amount2 = angle (-10..30 degrees, nose up; not the ball, car or cow),
// amount3 = number of smoke lines (dropdown), flag = colour the air by its speed, flag2 = pulsed smoke,
// flag3 = sweep the angle slowly through its whole range (the flow follows a degree at a time).
// The racing car's wheels and the cow's legs are only drawn: air flows freely under them.
class WindTunnel : public Effect {
  static const int MAXV = 28, MAXP = 7000, GX = 25, GY = 13;  // 7000 puffs: enough for 24 lines across
  struct Vx { float x, y, g, age, c2; };  // c2: core size squared (soft, so the speed stays finite)
  struct Pt { float x, y, age; uint8_t line; };
  enum { AIRFOIL, CAR, BALL, PLATE, SQUARE, WEDGE, TEARDROP, COW, NOBJ };  // new ones go at the end (saved choices)
  FlowBody body;
  Vx vx[MAXV]; int nv = 0;
  Pt* pt = nullptr; int np = 0;
  float *gu = nullptr, *gv = nullptr;  // the shed vortices' velocity on a coarse grid (flow coordinates)
  uint16_t* sm = nullptr;              // smoke gathered for drawing (r, g, b planes, 1/8 units)
  uint16_t* spd = nullptr;             // the speed colours on a 4-pixel grid (r, g, b, in 1/256 units)
  // the object as a sprite, drawn once whenever it or the colours change (premultiplied colour, alpha)
  struct SprPx { uint16_t o; uint8_t r, g, b, a; };
  SprPx* spr = nullptr; int nspr = 0, sprCap = 0; uint32_t sprKey = 0xFFFFFFFFu;
  float L = 128, S = 64, U = 28, h = 8, shed = 0, shedT = 0, shedGap = 1, eddyT = 0, emitAcc = 0;
  int obj = 0, sel = -1, nextSide = 0, lines = 12;
  float carX = 0, carY = 0, carLen = 1, wheelR = 1;  // where the car (or the cow) is, for the parts only drawn
  float sweepT = 0;  // time into the angle sweep
  static constexpr float VS = 1.3f;  // the racing car is drawn this much taller than true scale, to read on the panel
  struct Pal { Col bg, a, b, body; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{1, 2, 5}, {230, 232, 240}, {170, 195, 235}, {235, 95, 40}},    // white smoke
        {{2, 4, 12}, {60, 170, 255}, {255, 110, 60}, {210, 210, 220}},   // blue / orange
        {{4, 0, 8}, {255, 60, 200}, {80, 230, 255}, {230, 230, 255}},    // neon
        {{6, 2, 0}, {255, 170, 40}, {210, 50, 10}, {255, 230, 190}},     // fire
        {{1, 4, 1}, {90, 220, 80}, {220, 220, 60}, {215, 225, 205}},     // forest
        {{0, 2, 8}, {200, 230, 255}, {80, 140, 255}, {240, 200, 120}},   // ice
        {{6, 1, 6}, {255, 90, 90}, {255, 190, 60}, {240, 240, 255}},     // sunset
        {{1, 1, 3}, {255, 60, 60}, {150, 80, 255}, {225, 225, 230}},     // rainbow (each line its own hue)
    };
    return P[i % NUM_PALETTES];
  }
  static Col hue(float t) {  // red .. violet
    const float r = 0.5f + 0.5f * fcos(6.2832f * (t * 0.8f)), g = 0.5f + 0.5f * fcos(6.2832f * (t * 0.8f - 0.333f)),
                b = 0.5f + 0.5f * fcos(6.2832f * (t * 0.8f - 0.667f));
    return {255.f * r, 255.f * g, 255.f * b};
  }
  // NACA 2413-like section, chord 1 centred on 0: back along the top from the trailing edge, then the bottom
  static const float* airfoil(int& n) {
    static float q[2 * 44];
    static bool made = false;
    const int N = 22;
    if (!made) {
      int k = 0;
      auto put = [&](float x, bool upper) {
        const float t = 0.13f, m = 0.04f, pp = 0.4f;
        const float yt = 5.f * t * (0.2969f * sqrtf(x) - 0.126f * x - 0.3516f * x * x + 0.2843f * x * x * x - 0.1036f * x * x * x * x);
        const float yc = x < pp ? m / (pp * pp) * (2.f * pp * x - x * x) : m / ((1 - pp) * (1 - pp)) * (1.f - 2.f * pp + 2.f * pp * x - x * x);
        q[2 * k] = x - 0.5f; q[2 * k + 1] = -(yc + (upper ? yt : -yt)); k++;  // y down
      };
      for (int i = 0; i <= N; i++) put(0.5f * (1.f + cosf(3.14159f * i / N)), true);
      for (int i = N - 1; i >= 1; i--) put(0.5f * (1.f + cosf(3.14159f * i / N)), false);
      made = true;
    }
    n = 2 * N;
    return q;
  }
  // the cow's body and head, side view facing the wind: length 1, nose at x = 0, y up is negative
  // (0 = the ground: the legs, only drawn, fill the gap below the belly)
  static const float* cowShape(int& n) {
    static const float q[] = {0.00f, -0.44f, 0.00f, -0.56f, 0.03f, -0.63f, 0.07f, -0.69f, 0.04f, -0.74f, 0.10f, -0.71f,
                              0.15f, -0.67f, 0.22f, -0.71f, 0.50f, -0.68f, 0.80f, -0.71f, 0.90f, -0.70f, 0.95f, -0.64f,
                              0.96f, -0.52f, 0.94f, -0.40f, 0.86f, -0.31f, 0.74f, -0.29f, 0.72f, -0.24f, 0.65f, -0.24f,
                              0.63f, -0.29f, 0.32f, -0.30f, 0.23f, -0.35f, 0.17f, -0.44f, 0.09f, -0.42f};
    n = sizeof(q) / sizeof(q[0]) / 2;
    return q;
  }
  // set the object's outline (and how strongly it sheds), then solve its flow; warm: the same object at
  // a slightly different angle, so the flow it already has is the starting point
  void makeBody(float angDeg, bool warm) {
    const float a = angDeg * (3.14159f / 180.f), cy = S * 0.5f;
    float cFix = U * cy, kx = 0, ky = 0;
    body.clear();
    switch (obj) {
      case AIRFOIL: {
        int n; const float* q = airfoil(n);
        const float c = L * 0.42f, ox = L * 0.36f;
        body.setPoly(q, n, ox, cy, c, a);
        kx = ox + (0.5f * c + 2.5f) * cosf(a); ky = cy + (0.5f * c + 2.5f) * sinf(a); cFix = -1;
        shed = smoothstepf(11.f, 19.f, fabsf(angDeg));
        break;
      }
      case CAR: {
        // a racing car, side view, in metres (x back from the tip of the front wing, h up from the ground),
        // after the 2026 rules: 3.4 m wheelbase, about 5 m long, 0.72 m wheels, rear wing top near 0.95 m.
        // Heights are stretched by VS, and the floor rides higher than a real one (0.14 m) so air visibly
        // passes underneath. Three pieces:
        // the body (with the floor and diffuser), the front wing and the rear wing, with air between them.
        static const float M[] = {0.45f, 0.40f, 0.45f, 0.47f, 1.20f, 0.56f, 1.90f, 0.64f, 2.25f, 0.68f, 2.50f, 0.84f,
                                  2.80f, 0.96f, 3.05f, 0.96f, 3.60f, 0.74f, 4.20f, 0.56f, 4.55f, 0.47f, 4.78f, 0.44f,
                                  4.80f, 0.32f, 3.95f, 0.14f, 1.70f, 0.14f, 1.45f, 0.24f, 0.90f, 0.34f};
        const int nb = sizeof(M) / sizeof(M[0]) / 2;
        float q[2 * 20];
        for (int i = 0; i < nb; i++) { q[2 * i] = M[2 * i] / 5.f; q[2 * i + 1] = -M[2 * i + 1] * VS / 5.f; }
        carLen = L * 0.72f; carX = L * 0.07f; carY = S;
        body.addPoly(q, nb, carX, carY, carLen, 0, 0);
        // the wings: the airfoil upside down (camber and lift downwards), thickened to stay solid on the
        // grid, trailing edge up. chord, centre (metres), angle
        int na; const float* af = airfoil(na);
        float w[2 * 44];
        for (int i = 0; i < na; i++) { w[2 * i] = af[2 * i]; w[2 * i + 1] = -af[2 * i + 1] * 1.7f; }
        const float wing[2][4] = {{0.70f, 0.36f, 0.20f, -0.22f}, {0.70f, 4.62f, 0.84f, -0.30f}};
        for (int k = 0; k < 2; k++) {
          const float c = wing[k][0] / 5.f * carLen, ox = carX + wing[k][1] / 5.f * carLen, oy = carY - wing[k][2] * VS / 5.f * carLen, an = wing[k][3];
          body.addPoly(w, na, ox, oy, c, an, 1 + k);
          body.setKutta(1 + k, ox + (0.5f * c + 2.5f) * cosf(an), oy + (0.5f * c + 2.5f) * sinf(an));
        }
        wheelR = 0.36f * VS / 5.f * carLen;  // the wheels are only drawn: air flows freely past them
        // the body's own Kutta point: just behind the diffuser's exit
        kx = carX + 4.80f / 5.f * carLen + 2.5f; ky = carY - 0.30f * VS / 5.f * carLen; cFix = -1;
        shed = 0.45f;
        break;
      }
      case BALL: body.addCircle(L * 0.3f, cy, S * 0.15f); shed = 1.f; break;
      case PLATE: {
        const float hh = S * 0.19f, t = 1.f / hh, q[] = {-t, -1, t, -1, t, 1, -t, 1};
        body.setPoly(q, 4, L * 0.3f, cy, hh, a); shed = 1.f;
        break;
      }
      case SQUARE: { static const float q[] = {-1, -1, 1, -1, 1, 1, -1, 1}; body.setPoly(q, 4, L * 0.3f, cy, S * 0.12f, a); shed = 1.f; break; }
      case WEDGE: { static const float q[] = {-1.1f, 0, 0.75f, -1.f, 0.75f, 1.f}; body.setPoly(q, 3, L * 0.3f, cy, S * 0.15f, a); shed = 1.f; break; }
      default: {  // teardrop: a round nose of radius 1 and a tail tapering to a point 3 behind it
        static float q[2 * 40]; static bool made = false;
        if (!made) {
          int k = 0;
          for (int i = 0; i < 12; i++) {  // the top of the tail, from its tip forward
            const float x = 3.f * (1.f - i / 12.f), f = 1.f - powf(x / 3.f, 1.5f);
            q[2 * k] = x; q[2 * k + 1] = -f; k++;
          }
          for (int i = 0; i <= 16; i++) {  // the nose
            const float th = 1.5708f + 3.14159f * i / 16.f;
            q[2 * k] = cosf(th); q[2 * k + 1] = -sinf(th); k++;
          }
          for (int i = 1; i < 12; i++) {  // the bottom of the tail, back to the tip
            const float x = 3.f * i / 12.f, f = 1.f - powf(x / 3.f, 1.5f);
            q[2 * k] = x; q[2 * k + 1] = f; k++;
          }
          made = true;
        }
        const float r = S * 0.12f, ox = L * 0.24f;
        body.setPoly(q, 40, ox, cy, r, a);
        kx = ox + (3.f * r + 2.5f) * cosf(a); ky = cy + (3.f * r + 2.5f) * sinf(a); cFix = -1;
        shed = 0.1f + 0.7f * smoothstepf(10.f, 25.f, fabsf(angDeg));
        break;
      }
      case COW: {
        int n; const float* q = cowShape(n);
        carLen = L * 0.38f; carX = L * 0.24f; carY = S;
        body.setPoly(q, n, carX, carY, carLen, 0);
        kx = carX + 0.94f * carLen + 2.5f; ky = carY - 0.40f * carLen; cFix = -1;
        shed = 0.7f;
        break;
      }
    }
    if (warm) body.reshape(kx, ky); else body.build(U, cFix, kx, ky);
    if (obj == CAR) {  // the wake leaves from the rear wing's trailing edge and the diffuser's exit
      body.topX = carX + 4.95f / 5.f * carLen; body.topY = carY - 0.98f * VS / 5.f * carLen;
      body.botX = carX + 4.80f / 5.f * carLen; body.botY = carY - 0.32f * VS / 5.f * carLen;
    }
    if (obj == COW) {  // the flow leaves at the rump and the back of the belly
      body.topX = carX + 0.95f * carLen; body.topY = carY - 0.66f * carLen;
      body.botX = carX + 0.92f * carLen; body.botY = carY - 0.36f * carLen;
    }
    h = body.halfD();
  }
  // the shed vortices' velocity (soft cores), each with its mirror images in the two walls so the air
  // flows along the walls, not through them
  void vel(float x, float y, float& u, float& v) const {
    u = v = 0;
    for (int i = 0; i < nv; i++) {
      const float c2 = vx[i].c2;
      const float g = vx[i].g * smoothstepf(0.f, 0.8f, vx[i].age) * (1.f / 6.2832f), ex = x - vx[i].x;
      // the images matter only for vortices near a wall (their pull falls off with distance)
      const float ys[3] = {vx[i].y, -vx[i].y, 2.f * S - vx[i].y};
      const int nm = vx[i].y < S * 0.3f ? 2 : vx[i].y > S * 0.7f ? 3 : 1;
      for (int m = 0; m < nm; m++) {
        if (m == 1 && nm == 3) continue;  // near the bottom wall: its image only
        const float ey = y - ys[m], d2 = ex * ex + ey * ey + c2;
        union { float f; uint32_t i; } r{d2};
        r.i = 0x7EF311C3 - r.i; r.f *= 2.f - d2 * r.f;  // 1 / d2 to about 0.2 %: plenty here
        const float f = (m ? -g : g) * r.f;
        u -= f * ey; v += f * ex;
      }
    }
  }
  void flowAt(float x, float y, float& u, float& v) const {
    float bu, bv; body.baseAt(x, y, bu, bv);
    const float gxf = clampf(x * (GX - 1) / L, 0.f, GX - 1.001f), gyf = clampf(y * (GY - 1) / S, 0.f, GY - 1.001f);
    const int ix = (int)gxf, iy = (int)gyf, k = iy * GX + ix;
    const float fx = gxf - ix, fy = gyf - iy;
    u = bu + lerpf(lerpf(gu[k], gu[k + 1], fx), lerpf(gu[k + GX], gu[k + GX + 1], fx), fy);
    v = bv + lerpf(lerpf(gv[k], gv[k + 1], fx), lerpf(gv[k + GX], gv[k + GX + 1], fx), fy);
  }
  Col lineCol(const Params& p, const Pal& P, int k) const {
    const float t = lines > 1 ? (float)k / (lines - 1) : 0.f;
    if (p.direct) return mix(directCol(p, 0), directCol(p, 1), t);
    if (p.palette % NUM_PALETTES == 7) return hue(t);
    return mix(P.a, P.b, t);
  }

 public:
  ~WindTunnel() { free(pt); free(gu); free(sm); free(spd); free(spr); }
  void release() override {
    body.release(); free(pt); free(gu); free(sm); free(spd); free(spr);
    pt = nullptr; gu = gv = nullptr; sm = spd = nullptr; spr = nullptr; nspr = sprCap = 0; sprKey = 0xFFFFFFFFu;
  }
  void reset(int w, int hgt) override {
    W = w; H = hgt; T = 0;
    L = (float)(w > hgt ? w : hgt); S = (float)(w > hgt ? hgt : w);
    U = L * 0.2f;
    free(pt); pt = (Pt*)malloc(sizeof(Pt) * MAXP);
    free(gu); gu = (float*)calloc(GX * GY * 2, sizeof(float)); gv = gu ? gu + GX * GY : nullptr;
    free(sm); sm = (uint16_t*)malloc(sizeof(uint16_t) * 3 * W * H);
    free(spd); spd = (uint16_t*)malloc(sizeof(uint16_t) * 3 * (W / 4 + 2) * (H / 4 + 2));
    sprKey = 0xFFFFFFFFu;
    body.alloc((int)L, (int)S);
    np = nv = 0; sel = -1; shedT = 0; emitAcc = 0;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!pt || !gu) return;
    static const int LN[4] = {8, 12, 16, 24};
    const int o = optIndex(p.amount, NOBJ);
    float angF = -10.f + 40.f * p.amount2;
    if (p.flag3) {  // up and down through -10..30 degrees, about 40 s each way at 1x
      sweepT += dt;
      angF = 10.f - 20.f * fcos(sweepT * (3.14159f / 40.f));
    }
    const int ang = (int)lroundf(angF);
    const int key = o * 1000 + ((o == BALL || o == CAR || o == COW) ? 0 : ang + 100);
    if (key != sel) {
      const bool warm = sel >= 0 && o == obj;  // only the angle changed
      sel = key; obj = o; makeBody((float)ang, warm);
      if (!warm) { nv = 0; shedT = eddyT = 0; }
    }
    body.relax(2);
    lines = LN[optIndex(p.amount3, 4)];
    // vortices shed alternately from the top and bottom, Strouhal number about 0.2 (with a little jitter)
    if (shed > 0.12f) {
      shedT += dt;
      if (shedT > shedGap) {
        shedT = 0; shedGap = (0.5f / (0.2f * U / (2.f * h))) * (0.85f + 0.3f * rng.f());
        if (nv >= MAXV) { for (int i = 1; i < nv; i++) vx[i - 1] = vx[i]; nv--; }
        const float sgn = nextSide ? 1.f : -1.f, y = nextSide ? body.botY - h * 0.25f : body.topY + h * 0.25f;
        const float side = (obj == CAR && nextSide) ? 0.6f : 1.f;  // the car's lower vortex is weaker (the ground)
        vx[nv++] = {body.rearX + h * 0.1f, y, -sgn * 2.4f * 3.1416f * h * U * 0.55f * shed * side, 0.f, h * h * 0.35f};
        nextSide ^= 1;
      }
      // and smaller eddies of either sense, which break the wake up into turbulent smoke
      eddyT += dt;
      if (eddyT > shedGap * 0.45f) {
        eddyT = 0;
        if (nv >= MAXV) { for (int i = 1; i < nv; i++) vx[i - 1] = vx[i]; nv--; }
        const float y = body.midY() + (rng.f() - 0.5f) * 2.f * h, g = (rng.f() - 0.5f) * 2.f * 3.1416f * h * U * 0.5f * shed;
        vx[nv++] = {body.rearX + h * (0.3f + 0.8f * rng.f()), y, g, 0.f, h * h * 0.12f};
      }
    } else nv = 0;
    const uint32_t t0 = FX_NOW_US();
    for (int j = 0; j < GY; j++)
      for (int i = 0; i < GX; i++) vel(i * L / (GX - 1), j * S / (GY - 1), gu[j * GX + i], gv[j * GX + i]);
    const uint32_t t1 = FX_NOW_US(); fxProf[5] += t1 - t0;
    for (int i = 0; i < nv; i++) {
      float u, v; flowAt(vx[i].x, vx[i].y, u, v);
      vx[i].x += u * 0.85f * dt; vx[i].y += v * 0.5f * dt; vx[i].age += dt;
      vx[i].y = clampf(vx[i].y, h * 0.5f, S - h * 0.5f);
    }
    int k = 0;
    for (int i = 0; i < nv; i++) if (vx[i].x < L + h * 4.f) vx[k++] = vx[i];
    nv = k;
    // the rake lets out a puff on every line each time the air has moved on a pixel
    emitAcc += U * dt;
    const bool on = !p.flag2 || fmodf(T, 0.7f) < 0.28f;
    while (emitAcc >= 1.25f) {  // a puff every 1.25 px: the blur joins them into lines
      emitAcc -= 1.25f;
      if (!on) continue;
      for (int l = 0; l < lines && np < MAXP; l++)
        pt[np++] = {emitAcc, (l + 0.5f) * S / lines + (rng.f() - 0.5f) * 0.3f, emitAcc / U, (uint8_t)l};
    }
    // smoke moves with the air; behind the object it is also stirred (turbulence too small to model)
    // (one Euler step a frame: under a pixel at these speeds, and half the cost of a midpoint step)
    const float wake0 = body.rearX - 1.f, my = body.midY(), maxAge = 4.f * L / U;
    const float sg = sqrtf(2.f * (0.03f + 0.4f * shed) * dt) * 1.4f;  // random-walk step for the stirring
    k = 0;
    for (int i = 0; i < np; i++) {
      Pt& q = pt[i];
      float u, v; flowAt(q.x, q.y, u, v);
      q.x += u * dt; q.y += v * dt; q.age += dt;
      if (q.x > wake0) {
        const float reach = h + 0.25f * (q.x - body.rearX) + 2.f, dy = fabsf(q.y - my);
        if (dy < reach + 3.f) {
          const float k2 = dy > reach ? 1.f - (dy - reach) * (1.f / 3.f) : 1.f;  // fading out at the wake's edge
          q.y += sg * k2 * 2.f * (rng.f() + rng.f() - 1.f);
          q.x += sg * k2 * (rng.f() - 0.5f);
        }
      }
      body.pushOut(q.x, q.y, 0.3f);
      if (q.y < 0.3f) q.y = 0.6f - q.y; else if (q.y > S - 0.3f) q.y = 2.f * S - 0.6f - q.y;
      if (q.x < L + 1.f && q.age < maxAge) pt[k++] = q;
    }
    np = k;
    fxProf[4] += FX_NOW_US() - t1;
  }
  // flow-coordinate pixel -> the frame (or nullptr off it)
  RGB* px(RGB* out, int x, int y, bool tr) const {
    const int sx = tr ? y : x, sy = tr ? x : y;
    return (sx >= 0 && sy >= 0 && sx < W && sy < H) ? out + sy * W + sx : nullptr;
  }
  // a soft-edged bar from (x0, y0) to (x1, y1), half width r (flow coordinates): legs and tail
  void bar(RGB* out, bool tr, float x0, float y0, float x1, float y1, float r, Col c) const {
    const float ex = x1 - x0, ey = y1 - y0, e2 = ex * ex + ey * ey + 1e-6f;
    for (int y = (int)fminf(y0, y1) - 2; y <= (int)fmaxf(y0, y1) + 2; y++)
      for (int x = (int)fminf(x0, x1) - 2; x <= (int)fmaxf(x0, x1) + 2; x++) {
        const float wx = x + 0.5f - x0, wy = y + 0.5f - y0, t = clampf((wx * ex + wy * ey) / e2, 0.f, 1.f);
        const float dx = wx - ex * t, dy = wy - ey * t, cov = clampf(r + 0.5f - sqrtf(dx * dx + dy * dy), 0.f, 1.f);
        RGB* o = px(out, x, y, tr);
        if (o && cov > 0.f) *o = toRGB(mix(Col{(float)o->r, (float)o->g, (float)o->b}, c, cov));
      }
  }
  // the racing car's details over its body: carbon wings and their mounts, the driver's helmet under the
  // halo, the wheels (only drawn) and the track
  void drawRacer(RGB* out, const Params& p, bool tr, Col livery) const {
    (void)p;
    const Col carbon = {105, 105, 118}, tyre = {22, 22, 26};
    auto P = [&](float xm, float hm, float& x, float& y) { x = carX + xm / 5.f * carLen; y = carY - hm * VS / 5.f * carLen; };
    float x0, y0, x1, y1;
    // mounts: the rear wing's pylon to the gearbox, the front wing's pillars to the nose
    P(4.55f, 0.80f, x0, y0); P(4.45f, 0.45f, x1, y1); bar(out, tr, x0, y0, x1, y1, 0.5f, carbon);
    P(0.45f, 0.30f, x0, y0); P(0.55f, 0.25f, x1, y1); bar(out, tr, x0, y0, x1, y1, 0.45f, carbon);
    body.drawPoly(out, W, H, tr, 1, carbon);
    body.drawPoly(out, W, H, tr, 2, carbon);
    // a darker stripe along the floor and sidepod, the helmet, and the halo over it
    for (int y = (int)(carY - 0.26f * VS / 5.f * carLen); y < (int)S; y++)
      for (int x = (int)(carX + 1.6f / 5.f * carLen); x < (int)(carX + 4.0f / 5.f * carLen); x++) {
        const float h = (carY - y - 0.5f) / carLen * 5.f / VS;
        if (h < 0.14f || h > 0.24f || body.sdAt(x + 0.5f, y + 0.5f) > -0.3f) continue;
        if (RGB* o = px(out, x, y, tr)) *o = toRGB(mul(livery, 0.35f));
      }
    P(2.62f, 0.80f, x0, y0);
    {
      const float r = 0.13f * VS / 5.f * carLen + 0.3f;
      shadedBall(out, W, H, tr ? y0 : x0, tr ? x0 : y0, r, Col{250, 215, 40});
      if (RGB* o = px(out, (int)(x0 - r * 0.5f), (int)y0, tr)) *o = RGB{20, 20, 30};  // visor
    }
    P(2.25f, 0.68f, x0, y0); P(2.55f, 0.90f, x1, y1); bar(out, tr, x0, y0, x1, y1, 0.4f, carbon);
    P(2.55f, 0.90f, x0, y0); P(2.85f, 0.93f, x1, y1); bar(out, tr, x0, y0, x1, y1, 0.4f, carbon);
    // the wheels, near side, in front of the body: tyre, rim, hub
    for (int k = 0; k < 2; k++) {
      P(k ? 4.40f : 1.00f, 0.36f, x0, y0);
      shadedBall(out, W, H, tr ? y0 : x0, tr ? x0 : y0, wheelR, tyre);
      shadedBall(out, W, H, tr ? y0 : x0, tr ? x0 : y0, wheelR * 0.55f, Col{70, 70, 80});
      shadedBall(out, W, H, tr ? y0 : x0, tr ? x0 : y0, wheelR * 0.22f, mul(livery, 0.9f));
    }
    // the track
    for (int x = 0; x < (int)L; x++)
      if (RGB* q = px(out, x, (int)S - 1, tr)) *q = toRGB(add(Col{(float)q->r, (float)q->g, (float)q->b}, Col{40, 40, 44}));
  }
  void drawCow(RGB* out, const Params& p, bool tr) const {
    const Col hide = p.direct ? directCol(p, 2) : Col{235, 232, 225}, patch = {28, 26, 26}, pink = {235, 150, 150};
    const float len = carLen, gx = carX, gy = carY;
    auto at = [&](float lx, float ly, float& x, float& y) { x = gx + lx * len; y = gy - ly * len; };
    float x0, y0, x1, y1;
    // the far legs first (darker), then the near ones; hooves dark
    const float legs[4] = {0.27f, 0.82f, 0.33f, 0.88f};
    for (int k = 0; k < 4; k++) {
      const Col c = k < 2 ? mul(hide, 0.55f) : mul(hide, 0.9f);
      at(legs[k], 0.34f, x0, y0); at(legs[k] + (k & 1 ? -0.01f : 0.01f), 0.03f, x1, y1);
      bar(out, tr, x0, y0, x1, y1, 0.022f * len, c);
      at(legs[k] + (k & 1 ? -0.01f : 0.01f), 0.03f, x0, y0); at(legs[k] + (k & 1 ? -0.01f : 0.01f), 0.0f, x1, y1);
      bar(out, tr, x0, y0, x1, y1 - 0.5f, 0.024f * len, Col{40, 32, 28});
    }
    // the tail, blown back by the wind, with a tuft
    at(0.95f, 0.64f, x0, y0); at(1.03f, 0.38f, x1, y1);
    bar(out, tr, x0, y0, x1, y1, 0.008f * len + 0.2f, mul(hide, 0.8f));
    bar(out, tr, x1, y1, x1 + 0.01f * len, y1 + 0.05f * len, 0.02f * len, patch);
    body.draw(out, W, H, tr, hide);
    // patches, muzzle, udder and eye, on top of the shaded hide (multiplied, so the shading stays)
    const float inv = 1.f / len;
    for (int y = (int)body.by0; y <= (int)body.by1; y++)
      for (int x = (int)body.bx0; x <= (int)body.bx1; x++) {
        const float fx = x + 0.5f, fy = y + 0.5f, d = body.sdAt(fx, fy);
        if (d > 0.4f) continue;
        RGB* o = px(out, x, y, tr);
        if (!o) continue;
        const float lx = (fx - gx) * inv, ly = (gy - fy) * inv;
        Col tint = {1, 1, 1};
        if (lx < 0.06f && ly < 0.6f) tint = {pink.r / 255.f, pink.g / 255.f, pink.b / 255.f};        // muzzle
        else if (ly < 0.295f && lx > 0.6f && lx < 0.76f) tint = {pink.r / 255.f, pink.g / 255.f, pink.b / 255.f};  // udder
        else if (lx > 0.17f && noise2(lx * 9.f + 3.1f, ly * 9.f + 7.7f) > 0.6f) tint = {patch.r / 255.f, patch.g / 255.f, patch.b / 255.f};
        else if (lx < 0.15f && ly > 0.6f) tint = {patch.r / 255.f, patch.g / 255.f, patch.b / 255.f};  // dark ears and poll
        if (tint.r == 1.f) continue;
        *o = RGB{(uint8_t)(o->r * tint.r), (uint8_t)(o->g * tint.g), (uint8_t)(o->b * tint.b)};
      }
    at(0.075f, 0.6f, x0, y0);
    if (RGB* o = px(out, (int)x0, (int)y0, tr)) *o = RGB{10, 10, 10};  // the eye
    // the ground
    for (int x = 0; x < (int)L; x++)
      if (RGB* q = px(out, x, (int)S - 1, tr)) *q = toRGB(add(Col{(float)q->r, (float)q->g, (float)q->b}, Col{20, 40, 10}));
  }
  int customColours() const override { return 3; }  // smoke (top line), smoke (bottom line), object
  void paletteColours(int i, uint8_t* rgb) const override {
    const Pal& P = pal(i);
    if (i % NUM_PALETTES == 7) { putCol(rgb, 0, hue(0)); putCol(rgb, 1, hue(1)); } else { putCol(rgb, 0, P.a); putCol(rgb, 1, P.b); }
    putCol(rgb, 2, P.body);
  }
  // the object with all its details, drawn straight into a frame (see makeSprite)
  void drawObject(RGB* out, const Params& p, bool tr) const {
    if (obj == COW) { drawCow(out, p, tr); return; }
    const Col bodyC = p.direct ? directCol(p, 2) : pal(p.palette).body;
    body.draw(out, W, H, tr, bodyC);
    if (obj == CAR) drawRacer(out, p, tr, bodyC);
  }
  // Draw the object once onto black and once onto white: where they differ it is see-through, and the
  // black one is its colour already multiplied by its opacity. Kept as a list of pixels to blend each frame.
  void makeSprite(const Params& p, bool tr) {
    const int N = W * H;
    RGB* a = (RGB*)malloc(sizeof(RGB) * 2 * N);
    if (!a) { nspr = 0; return; }
    RGB* b = a + N;
    memset(a, 0, sizeof(RGB) * N); memset(b, 255, sizeof(RGB) * N);
    ditherReset(); drawObject(a, p, tr);
    ditherReset(); drawObject(b, p, tr);
    int n = 0;
    for (int i = 0; i < N; i++) if (a[i].r | a[i].g | a[i].b || (b[i].r & b[i].g & b[i].b) != 255) n++;
    if (n > sprCap) { free(spr); spr = (SprPx*)malloc(sizeof(SprPx) * n); sprCap = spr ? n : 0; }
    nspr = 0;
    if (!spr) { free(a); return; }
    for (int i = 0; i < N; i++) {
      if (!(a[i].r | a[i].g | a[i].b) && (b[i].r & b[i].g & b[i].b) == 255) continue;
      const int see = ((b[i].r - a[i].r) + (b[i].g - a[i].g) + (b[i].b - a[i].b)) / 3;  // 255: fully see-through
      spr[nspr++] = {(uint16_t)i, a[i].r, a[i].g, a[i].b, (uint8_t)clampf(255.f - see, 0.f, 255.f)};
    }
    free(a);
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    const Col bg = p.direct ? Col{0, 0, 0} : P.bg;
    const bool tr = W < H;
    const int N = W * H;
    if (!sm || !pt || !gu || !spd) { for (int i = 0; i < N; i++) out[i] = toRGB(bg); return; }
    uint32_t t0 = FX_NOW_US();
    // smoke: each puff spread over the four pixels round it, in integers (1/8 units)
    memset(sm, 0, sizeof(uint16_t) * 3 * N);  // r, g, b side by side for each pixel
    Col lc[24];
    for (int l = 0; l < lines; l++) lc[l] = lineCol(p, P, l);
    const float fade0 = L * 0.8f, fadeK = 1.f / (L * 0.2f);
    for (int i = 0; i < np; i++) {
      const Pt& q = pt[i];
      if (q.line >= lines) continue;
      float a = 4.f * clampf(q.age * (1.f / 0.15f), 0.f, 1.f);  // 0.5 opacity, x 8 units
      if (q.x > fade0) a *= 1.f - clampf((q.x - fade0) * fadeK, 0.f, 1.f);
      const float wall = fminf(q.y, S - q.y);  // smoke swept against a wall would pile into a bright line
      if (wall < 1.5f) a *= wall * (1.f / 1.5f);
      const float sx = tr ? q.y : q.x, sy = tr ? q.x : q.y;
      const int x0 = (int)(sx + 1.5f) - 2, y0 = (int)(sy + 1.5f) - 2;  // floor(s - 0.5), for s > -1.5
      const int fx = (int)((sx - 0.5f - x0) * 256.f), fy = (int)((sy - 0.5f - y0) * 256.f);
      const Col& c = lc[q.line];
      const int cr = (int)(c.r * a), cg = (int)(c.g * a), cb = (int)(c.b * a);  // this puff, x 8, before the split
      for (int kk = 0; kk < 4; kk++) {
        const int x = x0 + (kk & 1), y = y0 + (kk >> 1);
        if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H) continue;
        const int w = ((kk & 1) ? fx : 256 - fx) * ((kk >> 1) ? fy : 256 - fy);  // 16 bits
        uint16_t* d = sm + 3 * (y * W + x);
        const int r = d[0] + ((cr * w) >> 16), g = d[1] + ((cg * w) >> 16), b = d[2] + ((cb * w) >> 16);
        d[0] = r > 65535 ? 65535 : r; d[1] = g > 65535 ? 65535 : g; d[2] = b > 65535 ? 65535 : b;
      }
    }
    uint32_t t1 = FX_NOW_US(); fxProf[0] += t1 - t0;
    // soften it, so the streams read as smoke, not dots: [1 2 1] across and down
    // (row by row in memory order both ways: the buffer is in PSRAM, where jumping about is slow)
    const int RW = 3 * W;
    for (int y = 0; y < H; y++) {
      uint16_t* r = sm + y * RW;
      for (int c = 0; c < 3; c++) {
        int prev = r[c];
        for (int x = c; x < RW; x += 3) {
          const int cur = r[x], nx = x + 3 < RW ? r[x + 3] : cur;
          r[x] = (uint16_t)((prev + 2 * cur + nx) >> 2); prev = cur;
        }
      }
    }
    // (the [1 2 1] down the columns is done while the pixels are put together, below)
    uint32_t t2 = FX_NOW_US(); fxProf[1] += t2 - t1;
    // the air: plain, or coloured by its speed (slow blue, as fast as the inflow dark, faster orange),
    // worked out on a 4-pixel grid and blended between
    static const Col SPD[4] = {{0, 22, 80}, {3, 5, 14}, {40, 16, 2}, {95, 40, 6}};
    const int SW = W / 4 + 1, SH = H / 4 + 1;
    if (p.flag) {
      const float invU = 1.f / U;
      for (int j = 0; j < SH; j++)
        for (int i = 0; i < SW; i++) {
          const float x = fminf(i * 4.f, W - 0.5f), y = fminf(j * 4.f, H - 0.5f);
          float u, v; flowAt(tr ? y : x, tr ? x : y, u, v);
          const float s2 = (u * u + v * v) * invU * invU;
          Col c = gradient(SPD, 4, s2 > 1e-6f ? s2 * fastRsqrt(s2) * (1.f / 3.f) : 0.f);
          if (p.direct) c = mul(c, 0.6f);
          uint16_t* d = spd + 3 * (j * SW + i);
          d[0] = (uint16_t)(c.r * 256.f); d[1] = (uint16_t)(c.g * 256.f); d[2] = (uint16_t)(c.b * 256.f);
        }
    }
    const int bgr = (int)(bg.r * 256.f), bgg = (int)(bg.g * 256.f), bgb = (int)(bg.b * 256.f);
    static const uint8_t BAYER[16] = {0, 128, 32, 160, 192, 64, 224, 96, 48, 176, 16, 144, 240, 112, 208, 80};
    int rowBg[3 * 70];  // this row's speed colours at the grid columns
    for (int y = 0; y < H; y++) {
      const int j = y >> 2, wy = y & 3;
      if (p.flag)
        for (int i = 0; i < SW && i < 70; i++)
          for (int c = 0; c < 3; c++) {
            const uint16_t* a = spd + 3 * (j * SW + i) + c;
            rowBg[3 * i + c] = (a[0] * (4 - wy) + a[3 * SW] * wy) >> 2;
          }
      const uint16_t* sp = sm + y * RW;
      const uint16_t* su = y > 0 ? sp - RW : sp;      // the rows above and below, for the blur down
      const uint16_t* sd = y + 1 < H ? sp + RW : sp;
      for (int x = 0; x < W; x++, sp += 3, su += 3, sd += 3) {
        const int o = y * W + x;
        int r = bgr, g = bgg, b = bgb;
        if (p.flag) {
          const int* a = rowBg + 3 * (x >> 2), wx = x & 3;
          r = (a[0] * (4 - wx) + a[3] * wx) >> 2; g = (a[1] * (4 - wx) + a[4] * wx) >> 2; b = (a[2] * (4 - wx) + a[5] * wx) >> 2;
        }
        // smoke (1/8 units to 1/256: x 32); where it piles up (a vortex core, the still air behind the
        // object) it saturates gently
        int mr = (su[0] + 2 * sp[0] + sd[0]) << 3, mg = (su[1] + 2 * sp[1] + sd[1]) << 3, mb = (su[2] + 2 * sp[2] + sd[2]) << 3;
        const int m = mr > mg ? (mr > mb ? mr : mb) : (mg > mb ? mg : mb);
        if (m > 150 * 256) {
          const int k = (int)((150.f * 256.f + (m - 150 * 256) * 0.2f) * 256.f / m);
          mr = (mr * k) >> 8; mg = (mg * k) >> 8; mb = (mb * k) >> 8;
        }
        const int d = BAYER[(x & 3) | ((y & 3) << 2)];
        r = (r + mr + d) >> 8; g = (g + mg + d) >> 8; b = (b + mb + d) >> 8;
        out[o] = RGB{(uint8_t)(r > 255 ? 255 : r), (uint8_t)(g > 255 ? 255 : g), (uint8_t)(b > 255 ? 255 : b)};
      }
    }
    uint32_t t3 = FX_NOW_US(); fxProf[2] += t3 - t2;
    // the object: redrawn only when it or the colours change
    const uint32_t key = colourKey(p) * 2654435761u ^ (uint32_t)sel * 40503u ^ (tr ? 1u : 0u);
    if (key != sprKey) { makeSprite(p, tr); sprKey = key; }
    for (int i = 0; i < nspr; i++) {
      const SprPx& q = spr[i];
      RGB& o = out[q.o];
      const int k = 255 - q.a;
      const int r = ((o.r * k) >> 8) + q.r, g = ((o.g * k) >> 8) + q.g, b = ((o.b * k) >> 8) + q.b;
      o = RGB{(uint8_t)(r > 255 ? 255 : r), (uint8_t)(g > 255 ? 255 : g), (uint8_t)(b > 255 ? 255 : b)};
    }
    fxProf[3] += FX_NOW_US() - t3;
  }
};

}  // namespace fx

FX_REGISTER(windtunnel, fx::effect<fx::WindTunnel>("windtunnel", "Wind tunnel")
    .smoothSmall()
    .group("science", 15)
    .amount(0)
    .amount2(45)
    .amount3(33)
    .card(R"card(amt:'Object',amtOpts:['Airfoil','Racing car','Ball','Flat plate','Square','Wedge','Teardrop','Cow'],amt2:'Angle',amt2If:[['flag3',0],['amount',[0,3,4,5,6]]],amt3:'Smoke lines',amt3Opts:['8','12','16','24'],tog2:'Colour by speed',tog3:'Pulsed smoke',tog4:'Change the angle over time',cl:['Background','Smoke','Object'],cc:['Smoke (top)','Smoke (bottom)','Object'],pals:[['White smoke','#aac3eb','#e6e8f0'],['Blue / orange','#3caaff','#ff6e3c'],['Neon','#ff3cc8','#50e6ff'],['Fire','#d2320a','#ffaa28'],['Forest','#5adc50','#dcdc3c'],['Ice','#508cff','#c8e6ff'],['Sunset','#ff5a5a','#ffbe3c'],['Rainbow','#ff3c3c','#9650ff']])card"));
