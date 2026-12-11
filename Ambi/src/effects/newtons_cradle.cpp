#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Newton's cradle
// Steel balls on strings knocking each other in turn. Amount = balls lifted, amount2 = number of
// balls. When it runs down, the end balls are lifted again (alternating sides).
class Cradle : public Effect {
  static const int MAXN = 7;
  float th[MAXN], om[MAXN], from[MAXN], gap[MAXN];  // gap: tiny spacing differences between the balls
  int n = 5, lifted = 1, side = 0, phase = 0;
  float pt = 0, runT = 0, e0 = 1, lowT = 0;
  float r = 4, L = 30, pivY = 6, baseY = 58, x0 = 0;
  struct Pal { Col bg0, bg1, ball, ballDark, frame, base, string; bool neon; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{6, 8, 16}, {22, 26, 40}, {220, 228, 240}, {40, 44, 60}, {150, 155, 170}, {30, 30, 36}, {120, 125, 140}, false},   // chrome
        {{14, 8, 4}, {44, 28, 16}, {255, 205, 90}, {90, 50, 10}, {120, 70, 35}, {70, 40, 20}, {200, 170, 120}, false},     // brass
        {{10, 4, 4}, {40, 18, 16}, {240, 140, 90}, {80, 30, 20}, {90, 90, 96}, {28, 26, 28}, {170, 130, 110}, false},      // copper
        {{0, 0, 0}, {6, 4, 14}, {255, 255, 255}, {20, 0, 40}, {60, 50, 120}, {14, 10, 30}, {90, 70, 160}, true},           // neon
        {{8, 6, 2}, {30, 24, 10}, {255, 225, 120}, {110, 70, 10}, {200, 170, 90}, {40, 30, 14}, {220, 200, 150}, false},     // gold
        {{10, 10, 12}, {30, 30, 36}, {120, 125, 140}, {14, 14, 18}, {70, 72, 80}, {20, 20, 24}, {110, 110, 120}, false},     // gunmetal
        {{12, 6, 6}, {40, 22, 22}, {255, 190, 170}, {110, 50, 50}, {180, 140, 130}, {40, 26, 24}, {220, 180, 170}, false},   // rose gold
        {{2, 6, 14}, {12, 26, 44}, {220, 240, 255}, {40, 80, 120}, {140, 170, 200}, {20, 30, 44}, {160, 190, 220}, false},   // ice
    };
    return P[i % NUM_PALETTES];
  }
  float pivX(int i) const { return x0 + r + i * 2.f * r + gap[i]; }
  void layout() {
    const float maxA = 0.62f;
    r = fminf(H * 0.08f, W / (2.f * n + 10.f));
    L = fminf(H * 0.58f, (W - 8.f - 2.f * r * n) / (2.f * sinf(maxA)));
    float total = L + r + 10.f;
    pivY = (H - total) * 0.5f + 4.f;
    baseY = pivY + L + r + 6.f;
    x0 = W * 0.5f - n * r;
  }
  float energy() const { float e = 0; for (int i = 0; i < n; i++) e += 0.5f * om[i] * om[i] + 39.5f * (1.f - cosf(th[i])); return e; }
 public:
  void reset(int w, int h) override {
    W = w; H = h; T = 0; phase = 0; pt = 0; side = 0;
    for (int i = 0; i < MAXN; i++) th[i] = om[i] = from[i] = 0;
    gap[0] = 0;
    for (int i = 1; i < MAXN; i++) gap[i] = gap[i - 1] + 0.006f * rng.f();  // not perfectly touching, as in a real one
    layout();
  }
  void step(float dt, const Params& p) override {
    T += dt;
    int want = 3 + (int)(p.amount2 * 4.f + 0.5f);
    if (want != n) { n = want; layout(); phase = 0; pt = 0; for (int i = 0; i < MAXN; i++) { th[i] = om[i] = from[i] = 0; } }
    lifted = 1 + (int)(p.amount * 3.f + 0.5f);
    if (lifted > n - 1) lifted = n - 1;
    const float g = 39.5f;  // period about 1 s
    if (phase == 0) {  // lift: chosen balls rise, the rest settle
      if (pt == 0) for (int i = 0; i < n; i++) from[i] = th[i];
      pt += dt;
      float k = smoothstepf(0.f, 1.3f, pt);
      for (int i = 0; i < n; i++) {
        bool up = side == 0 ? i < lifted : i >= n - lifted;
        float target = up ? (side == 0 ? -0.6f : 0.6f) : 0.f;
        th[i] = lerpf(from[i], target, k);
        om[i] = 0;
      }
      if (pt > 1.6f) { phase = 1; pt = 0; runT = 0; e0 = energy(); }
      return;
    }
    runT += dt;
    // Steel balls as stiff springs where they touch (Hertz contact: force ~ overlap^1.5, with a
    // little damping so each knock loses a few percent). A knock then travels through the row as a
    // short pulse: the middle balls shiver, the end balls don't quite stop, and over a minute the
    // swing spreads until the whole row moves together, as on a real cradle. Contacts last a few ms,
    // so this runs in small steps (5 m/s-ish knocks need about 0.25 ms).
    const float Kc = 7.5e5f, lam = 1e-4f;      // contact stiffness (px^-0.5 s^-2), damping (s/px)
    const float h0 = 2.5e-4f;
    int sub = (int)ceilf(dt / h0);
    if (sub > 240) sub = 240;                  // very fast speeds: run the physics a little slower instead
    const float h = fminf(dt / sub, h0 * 1.5f);
    float x[MAXN], v[MAXN], F[MAXN];
    for (int s = 0; s < sub; s++) {
      for (int i = 0; i < n; i++) { x[i] = pivX(i) + L * sinf(th[i]); v[i] = om[i] * L * cosf(th[i]); F[i] = 0; }
      for (int i = 0; i + 1 < n; i++) {
        const float d = 2.f * r - (x[i + 1] - x[i]);  // overlap
        if (d <= 0) continue;
        const float rd = sqrtf(d), dd = v[i] - v[i + 1];  // closing speed
        const float f = fmaxf(0.f, Kc * d * rd * (1.f + lam * dd));
        F[i] -= f; F[i + 1] += f;
      }
      for (int i = 0; i < n; i++) {
        om[i] += (-g * sinf(th[i]) + F[i] * cosf(th[i]) / L) * h;
        om[i] *= 1.f - 0.03f * h;              // air
        th[i] += om[i] * h;
      }
    }
    // run down: lift again (energy briefly dips during each knock, while it sits in the contacts)
    lowT = energy() < e0 * 0.25f ? lowT + dt : 0.f;
    if (runT > 45.f || lowT > 0.5f) { phase = 0; pt = 0; side ^= 1; lowT = 0; }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int y = 0; y < H; y++) {
      Col c = mix(P.bg0, P.bg1, (float)y / H);
      for (int x = 0; x < W; x++) out[y * W + x] = toRGB(c);
    }
    const float fx0 = x0 - r - L * 0.62f - 2.f, fx1 = x0 + 2.f * r * n + r + L * 0.62f + 2.f;
    const float left = fmaxf(1.f, fx0), right = fminf(W - 2.f, fx1);
    // base
    {
      float bx[4] = {left - 2.f, right + 2.f, right + 2.f, left - 2.f}, by[4] = {baseY, baseY, baseY + 4.f, baseY + 4.f};
      fillConvex(out, W, H, bx, by, 4, P.base, 1.f);
      blendLine(out, W, H, left - 2.f, baseY + 0.5f, right + 2.f, baseY + 0.5f, mix(P.base, P.frame, 0.6f), 0.8f);
    }
    // frame: posts and top bar
    const float posts[2] = {left, right};
    for (float px : posts) {
      float qx[4] = {px - 0.8f, px + 0.8f, px + 0.8f, px - 0.8f}, qy[4] = {pivY - 2.f, pivY - 2.f, baseY, baseY};
      fillConvex(out, W, H, qx, qy, 4, P.frame, 1.f);
    }
    {
      float qx[4] = {left - 0.8f, right + 0.8f, right + 0.8f, left - 0.8f}, qy[4] = {pivY - 2.f, pivY - 2.f, pivY, pivY};
      fillConvex(out, W, H, qx, qy, 4, P.frame, 1.f);
    }
    for (int i = 0; i < n; i++) {
      float bx = pivX(i) + L * sinf(th[i]), by = pivY + L * cosf(th[i]);
      // shadow on the base, smaller and fainter the higher the ball
      float hgt = baseY - (by + r);
      float sw = r * (1.1f - 0.02f * hgt);
      for (int x = (int)(bx - sw - 1); x <= (int)(bx + sw + 1); x++) {
        float k = 1.f - fabsf(x + 0.5f - bx) / sw;
        if (k > 0) blendPx(out, W, H, x, (int)baseY, {0, 0, 0}, k * 0.6f * clampf(1.f - hgt / (H * 0.4f), 0.2f, 1.f));
      }
      blendLine(out, W, H, pivX(i), pivY, bx, by, P.string, 0.7f);
    }
    for (int i = 0; i < n; i++) {
      float bx = pivX(i) + L * sinf(th[i]), by = pivY + L * cosf(th[i]);
      if (P.neon) {
        Col c = hueCol((float)i / n + T * 0.03f);
        dot(out, W, H, bx, by, r + 1.5f, c, 0.25f, true);
        shadedBall(out, W, H, bx, by, r, mix(c, P.ball, 0.25f));
        continue;
      }
      // chrome: reflects a bright sky above and the dark room below, plus a highlight
      int xa = (int)floorf(bx - r - 1), xb = (int)ceilf(bx + r + 1), ya = (int)floorf(by - r - 1), yb = (int)ceilf(by + r + 1);
      for (int y = ya; y <= yb; y++)
        for (int x = xa; x <= xb; x++) {
          float dx = (x + 0.5f - bx) / r, dy = (y + 0.5f - by) / r, d2 = dx * dx + dy * dy;
          float cov = clampf((1.f - sqrtf(d2)) * r + 0.5f, 0.f, 1.f);
          if (cov <= 0) continue;
          float nz = sqrtf(fmaxf(0.f, 1.f - d2));
          float env = smoothstepf(0.15f, -0.25f, dy) * (0.6f + 0.4f * nz);  // sky reflection on the upper half
          Col c = mix(P.ballDark, P.ball, clampf(env * 0.85f + 0.15f * nz, 0.f, 1.f));
          float spec = powf(clampf(-0.4f * dx - 0.5f * dy + 0.77f * nz, 0.f, 1.f), 30.f);
          c = add(c, mul({255, 255, 255}, spec));
          blendPx(out, W, H, x, y, c, cov);
        }
    }
  }
};

}  // namespace fx

FX_REGISTER(cradle, fx::effect<fx::Cradle>("cradle", "Newton's cradle")
    .smoothSmall()
    .group("physics", 70)
    .amount(0)
    .amount2(50)
    .card(R"card(cl:['Background','Frame','Balls'],amt:'Balls lifted',amtOpts:['1','2','3','4'],amt2:'Balls',amt2Count:[3,7],pals:[['Chrome','#283c50','#dce4f0'],['Brass','#784628','#ffcd5a'],['Copper','#5a5a60','#f08c5a'],['Neon','#3c3278','#ffffff'],['Gold','#6e460a','#ffe178'],['Gunmetal','#464850','#787d8c'],['Rose gold','#6e3232','#ffbeaa'],['Ice','#28506e','#dcf0ff']])card"));
