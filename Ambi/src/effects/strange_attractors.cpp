#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Strange attractors
// The path of a chaotic system drawn as a glowing thread, slowly turning in 3D.
// Amount = which (Lorenz, Aizawa, Thomas, Halvorsen, Rossler, Dadras), amount2 = thread
// length, flag = colour by speed.
class Attractors : public Effect {
  static const int MAXP = 6000;
  float *px = nullptr;  // x, y, z, speed per point
  int count = 0, head = 0, kind = 1, chosen = -1;
  float x = 0.1f, y = 0, z = 0, since = 0, fade = 0, cx = 0, cy = 0, cz = 0, sc = 1;
  float* canvas = nullptr;
  struct Pal { Col bg, a, b; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 0, 2}, {0, 0, 0}, {0, 0, 0}, true},             // rainbow
        {{0, 0, 3}, {40, 80, 255}, {170, 240, 255}, false},  // ice
        {{3, 0, 0}, {220, 40, 0}, {255, 220, 120}, false},   // fire
        {{2, 0, 4}, {200, 0, 255}, {0, 255, 200}, false},    // neon
        {{0, 2, 0}, {30, 150, 50}, {220, 255, 140}, false},   // forest
        {{2, 1, 0}, {170, 100, 0}, {255, 245, 180}, false},   // gold
        {{3, 0, 2}, {180, 20, 80}, {255, 200, 220}, false},   // rose
        {{1, 1, 2}, {100, 100, 115}, {255, 255, 255}, false}, // mono
    };
    return P[i % NUM_PALETTES];
  }
  void deriv(float a, float b, float c, float& dx, float& dy, float& dz) const {
    switch (kind) {
      case 1: dx = 10.f * (b - a); dy = a * (28.f - c) - b; dz = a * b - 8.f / 3.f * c; break;  // Lorenz
      case 2: dx = (c - 0.7f) * a - 3.5f * b; dy = 3.5f * a + (c - 0.7f) * b;                      // Aizawa
              dz = 0.6f + 0.95f * c - c * c * c / 3.f - (a * a + b * b) * (1.f + 0.25f * c) + 0.1f * c * a * a * a; break;
      case 3: dx = sinf(b) - 0.208186f * a; dy = sinf(c) - 0.208186f * b; dz = sinf(a) - 0.208186f * c; break;  // Thomas
      case 4: dx = -1.89f * a - 4 * b - 4 * c - b * b; dy = -1.89f * b - 4 * c - 4 * a - c * c;        // Halvorsen
              dz = -1.89f * c - 4 * a - 4 * b - a * a; break;
      case 5: dx = -b - c; dy = a + 0.2f * b; dz = 0.2f + c * (a - 5.7f); break;                         // Rossler
      default: dx = b - 3.f * a + 2.7f * b * c; dy = 1.7f * b - a * c + c;                                // Dadras
               dz = 2.f * a * b - 9.f * c;
    }
  }
  float hstep() const { static const float D[7] = {0, 0.004f, 0.008f, 0.04f, 0.004f, 0.02f, 0.004f}; return D[kind]; }
  void advance() {
    const float h = hstep();
    float k1x, k1y, k1z, k2x, k2y, k2z, k3x, k3y, k3z, k4x, k4y, k4z;
    deriv(x, y, z, k1x, k1y, k1z);
    deriv(x + h * 0.5f * k1x, y + h * 0.5f * k1y, z + h * 0.5f * k1z, k2x, k2y, k2z);
    deriv(x + h * 0.5f * k2x, y + h * 0.5f * k2y, z + h * 0.5f * k2z, k3x, k3y, k3z);
    deriv(x + h * k3x, y + h * k3y, z + h * k3z, k4x, k4y, k4z);
    x += h / 6.f * (k1x + 2 * k2x + 2 * k3x + k4x);
    y += h / 6.f * (k1y + 2 * k2y + 2 * k3y + k4y);
    z += h / 6.f * (k1z + 2 * k2z + 2 * k3z + k4z);
    if (!(fabsf(x) < 1e4f && fabsf(y) < 1e4f && fabsf(z) < 1e4f)) { x = 0.1f; y = 0.f; z = 0.f; }  // escaped: restart
  }
  void start(int k) {
    kind = k; count = head = 0; since = 0;
    x = 0.1f + 0.01f * rng.f(); y = 0.f; z = kind == 2 ? 0.1f : 0.f;
    if (kind == 3) { x = 1.1f; y = 1.1f; z = -0.01f; }
    if (kind == 4) { x = -1.48f; y = -1.51f; z = 2.04f; }
    for (int i = 0; i < 1500; i++) advance();
    // centre and size from a sample of the path
    float mn[3] = {1e9f, 1e9f, 1e9f}, mx[3] = {-1e9f, -1e9f, -1e9f};
    float sx = x, sy = y, sz = z;
    for (int i = 0; i < 6000; i++) {
      advance();
      float v[3] = {x, y, z};
      for (int k2 = 0; k2 < 3; k2++) { mn[k2] = fminf(mn[k2], v[k2]); mx[k2] = fmaxf(mx[k2], v[k2]); }
    }
    x = sx; y = sy; z = sz;
    cx = 0.5f * (mn[0] + mx[0]); cy = 0.5f * (mn[1] + mx[1]); cz = 0.5f * (mn[2] + mx[2]);
    float ext = fmaxf(mx[0] - mn[0], fmaxf(mx[1] - mn[1], mx[2] - mn[2]));
    sc = ext > 0 ? 2.f / ext : 1.f;
  }
 public:
  ~Attractors() { release(); }
  void release() override { free(px); free(canvas); px = canvas = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; release();
    px = (float*)malloc(sizeof(float) * 4 * MAXP);
    canvas = (float*)malloc(sizeof(float) * 3 * W * H);
    chosen = -1;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!px) return;
    const int want = optIndex(p.amount, 6) + 1;
    if (chosen < 0) { start(want); fade = 0; }
    chosen = want;
    since += dt;
    if (kind != want) { fade -= dt * 0.8f; if (fade <= 0) { start(want); fade = 0; } }  // a new choice: fade out, swap
    else fade = fminf(1.f, fade + dt * 0.8f);
    const int len = 800 + (int)(p.amount2 * (MAXP - 800));
    int add = (int)(dt * 2.f * 600.f) + 1;  // points per frame
    for (int i = 0; i < add; i++) {
      for (int s = 0; s < 2; s++) advance();
      float dx, dy, dz; deriv(x, y, z, dx, dy, dz);
      float* q = px + 4 * head;
      q[0] = (x - cx) * sc; q[1] = (y - cy) * sc; q[2] = (z - cz) * sc; q[3] = sqrtf(dx * dx + dy * dy + dz * dz) * sc;
      head = (head + 1) % MAXP;
      if (count < MAXP) count++;
    }
    if (count > len) count = len;
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    if (!px || !canvas) { for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg); return; }
    memset(canvas, 0, sizeof(float) * 3 * W * H);
    const float ay = T * 0.25f, ax = 0.35f + 0.25f * sinf(T * 0.11f);
    const float cyw = cosf(ay), syw = sinf(ay), cxw = cosf(ax), sxw = sinf(ax);
    // Lorenz and friends stand on z: show z as "up"
    const bool zUp = kind == 1 || kind == 5 || kind == 2;
    const float f = fminf(W, H) * 0.42f * 3.2f, camD = 3.2f;
    float vmax = 0.001f;
    for (int i = 0; i < count; i++) vmax = fmaxf(vmax, px[4 * ((head - 1 - i + MAXP) % MAXP) + 3]);
    for (int i = 0; i < count; i++) {
      const float* q = px + 4 * ((head - 1 - i + MAXP) % MAXP);
      float X = q[0], Y = zUp ? -q[2] : q[1], Z = zUp ? q[1] : q[2];
      float x1 = X * cyw + Z * syw, z1 = -X * syw + Z * cyw;
      float y2 = Y * cxw - z1 * sxw, z2 = Y * sxw + z1 * cxw;
      float d = camD + z2, sx = W * 0.5f + x1 * f / d, sy = H * 0.5f + y2 * f / d;
      float age = (float)i / count;
      float a = (1.f - age * 0.7f) * 0.9f * fade * (3.6f / d);
      Col c = p.flag ? (P.rainbow ? hueCol(0.66f - 0.66f * q[3] / vmax) : mix(P.a, P.b, q[3] / vmax))
                     : (P.rainbow ? hueCol(age * 0.8f + T * 0.03f) : mix(P.b, P.a, age));
      int xi = (int)floorf(sx - 0.5f), yi = (int)floorf(sy - 0.5f);
      float fx2 = sx - 0.5f - xi, fy2 = sy - 0.5f - yi;
      for (int k = 0; k < 4; k++) {
        int X2 = xi + (k & 1), Y2 = yi + (k >> 1);
        if (X2 < 0 || Y2 < 0 || X2 >= W || Y2 >= H) continue;
        float wgt = a * ((k & 1) ? fx2 : 1 - fx2) * ((k >> 1) ? fy2 : 1 - fy2);
        float* o = canvas + 3 * (Y2 * W + X2);
        o[0] += c.r * wgt; o[1] += c.g * wgt; o[2] += c.b * wgt;
      }
    }
    for (int i = 0; i < W * H; i++) {
      const float* o = canvas + 3 * i;
      Col c = add(P.bg, {255.f * (1.f - expf(-o[0] / 255.f)), 255.f * (1.f - expf(-o[1] / 255.f)), 255.f * (1.f - expf(-o[2] / 255.f))});
      out[i] = toRGB(c);
    }
  }
};

}  // namespace fx

FX_REGISTER(attractors, fx::effect<fx::Attractors>("attractors", "Strange attractors")
    .smoothSmall()
    .group("science", 80)
    .amount(0)
    .amount2(50)
    .cycleChoices(30)
    .card(R"card(tog2:'Colour by speed',cl:['Background','Old thread','New thread'],amt:'Attractor',amtOpts:['Lorenz','Aizawa','Thomas','Halvorsen','Rossler','Dadras'],amt2:'Thread length',pals:[['Rainbow','#ff3c3c','#3cc8ff'],['Ice','#2850ff','#aaf0ff'],['Fire','#dc2800','#ffdc78'],['Neon','#c800ff','#00ffc8'],['Forest','#1e9632','#dcff8c'],['Gold','#aa6400','#fff5b4'],['Rose','#b41450','#ffc8dc'],['Mono','#646473','#ffffff']])card"));
