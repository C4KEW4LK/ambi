#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Orbits
// Bodies circling a star on tilted, elliptical (Kepler) orbits, seen at an angle so they pass in
// front of and behind it. Each trails a comet-like tail along its path, longer where it moves
// fastest (close in). Amount = tail length, amount2 = number of bodies, flag = draw the orbits.
class Orbits : public Effect {
  static const int MAXO = 16;
  struct Orb { float a, e, inc, node, arg, M0, sz; uint8_t c; bool comet; };
  Orb ob[MAXO];
  float cx = 0, cy = 0, Rm = 1, el = 0.45f;
  int built = -1;
  struct Pal { Col bg, star, glow; Col c[4]; Col comet; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 0, 3}, {255, 240, 190}, {255, 160, 40}, {{120, 170, 255}, {255, 140, 90}, {130, 230, 160}, {230, 200, 140}}, {190, 230, 255}},  // solar
        {{0, 2, 6}, {200, 230, 255}, {60, 140, 255}, {{120, 220, 255}, {200, 240, 255}, {80, 160, 255}, {160, 200, 255}}, {220, 250, 255}},  // ice
        {{2, 0, 6}, {255, 120, 220}, {200, 40, 255}, {{255, 60, 160}, {60, 255, 220}, {255, 230, 60}, {120, 120, 255}}, {255, 200, 255}},   // neon
        {{4, 0, 0}, {255, 200, 120}, {255, 70, 0}, {{255, 120, 40}, {255, 200, 80}, {220, 60, 30}, {255, 160, 100}}, {255, 230, 180}},     // ember
        {{0, 2, 0}, {230, 255, 200}, {80, 200, 60}, {{120, 230, 90}, {200, 240, 120}, {60, 180, 140}, {240, 220, 110}}, {200, 255, 220}},     // green
        {{3, 0, 2}, {255, 220, 230}, {255, 80, 140}, {{255, 120, 170}, {255, 200, 150}, {220, 80, 200}, {255, 160, 190}}, {255, 230, 240}},   // rose
        {{2, 1, 0}, {255, 240, 180}, {255, 180, 30}, {{255, 210, 90}, {240, 170, 60}, {255, 240, 170}, {200, 140, 50}}, {255, 250, 220}},     // gold
        {{0, 0, 1}, {255, 255, 255}, {160, 170, 200}, {{220, 225, 235}, {170, 175, 190}, {240, 240, 245}, {130, 135, 150}}, {255, 255, 255}}, // mono
    };
    return P[i % NUM_PALETTES];
  }
  // custom colours: space, the star, the bodies from one colour to the other
  int customColours() const override { return 4; }
  static Pal use(const Params& p) {
    if (!p.direct) return pal(p.palette);
    const Col star = directCol(p, 1), a = directCol(p, 2), b = directCol(p, 3);
    Pal P{directCol(p, 0), star, mul(star, 0.7f), {}, mix(b, Col{255, 255, 255}, 0.5f)};
    for (int k = 0; k < 4; k++) P.c[k] = mix(a, b, k / 3.f);
    return P;
  }
  void paletteColours(int i, uint8_t* rgb) const override {
    const Pal& P = pal(i);
    putCol(rgb, 0, P.bg); putCol(rgb, 1, P.star); putCol(rgb, 2, P.c[0]); putCol(rgb, 3, P.c[1]);
  }
  void build(int n) {
    built = n;
    rng.s = 0xC0FFEEu + n;
    for (int i = 0; i < MAXO; i++) {
      Orb& o = ob[i];
      o.comet = (i % 4) == 3;
      o.a = o.comet ? 0.55f + 0.35f * rng.f() : 0.22f + 0.6f * rng.f();
      o.e = o.comet ? 0.6f + 0.25f * rng.f() : 0.02f + 0.25f * rng.f();
      if (o.a * (1.f + o.e) > 0.98f) o.a = 0.98f / (1.f + o.e);
      o.inc = (rng.f() - 0.5f) * (o.comet ? 1.2f : 0.5f);
      o.node = rng.f() * 6.2832f; o.arg = rng.f() * 6.2832f; o.M0 = rng.f() * 6.2832f;
      o.sz = o.comet ? 0.8f : 0.8f + 0.9f * rng.f();
      o.c = (uint8_t)(rng.next() % 4);
      if (rng.f() < 0.25f && !o.comet) o.M0 = -o.M0, o.node += 3.1416f;  // a few go the other way
    }
  }
  // position at time t (screen x, y and depth: > 0 = behind the star)
  void at(const Orb& o, float t, float& sx, float& sy, float& depth) const {
    float n = 0.9f * powf(o.a, -1.5f);           // Kepler's third law
    float M = o.M0 + n * t * (o.comet && o.M0 < 0 ? -1.f : 1.f);
    float E = M;
    for (int k = 0; k < 6; k++) E -= (E - o.e * sinf(E) - M) / (1.f - o.e * cosf(E));
    float px = o.a * (cosf(E) - o.e), py = o.a * sqrtf(1.f - o.e * o.e) * sinf(E);
    // orientation: argument, inclination, node (orbit plane starts as the ground plane x-z)
    float ca = cosf(o.arg), sa = sinf(o.arg);
    float x1 = px * ca - py * sa, z1 = px * sa + py * ca;
    float y2 = z1 * sinf(o.inc), z2 = z1 * cosf(o.inc);
    float cn = cosf(o.node), sn = sinf(o.node);
    float X = x1 * cn - z2 * sn, Z = x1 * sn + z2 * cn, Y = y2;
    // camera looking down at angle el
    float u = X, v = Z * sinf(el) - Y * cosf(el);
    depth = Z * cosf(el) + Y * sinf(el);
    if (W >= H) { sx = cx + u * Rm; sy = cy + v * Rm; }
    else { sx = cx + v * Rm; sy = cy + u * Rm; }
  }
 public:
  void reset(int w, int h) override {
    W = w; H = h; T = 0; built = -1;
    cx = w * 0.5f; cy = h * 0.5f;
    float L = (float)(w > h ? w : h), S = (float)(w > h ? h : w);
    Rm = L * 0.5f - 2.f;
    el = asinf(clampf((S * 0.5f - 2.f) / Rm, 0.15f, 0.9f));  // tilt so the orbits fill the panel
  }
  void step(float dt, const Params& p) override {
    T += dt;
    int n = 1 + (int)(p.amount2 * (MAXO - 1) + 0.5f);
    if (built < 0) build(n);
    built = n;
  }
  void drawBody(RGB* out, const Pal& P, const Orb& o, float tailT, bool behind) const {
    float hx, hy, hd;
    at(o, T, hx, hy, hd);
    Col c = o.comet ? P.comet : P.c[o.c];
    const int n = 36;
    float px = hx, py = hy, pd = hd;
    for (int i = 1; i <= n; i++) {  // tail along the path, tapering and fading behind the body
      float k = (float)i / n, x, y, d;
      at(o, T - tailT * k * (o.comet ? 1.6f : 1.f), x, y, d);
      if ((d > 0) == behind) softLine(out, W, H, px, py, x, y, mix(c, P.bg, k * 0.5f), (o.comet ? 0.9f : 0.6f) * powf(1.f - k, 1.4f));
      px = x; py = y; pd = d;
    }
    (void)pd;
    if ((hd > 0) == behind) {
      dot(out, W, H, hx, hy, o.sz + 1.2f, c, 0.25f, true);
      dot(out, W, H, hx, hy, o.sz * 0.6f, mix(c, {255, 255, 255}, 0.4f), 1.f, false);
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal P = use(p);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        Col c = P.bg;
        if (hash2(x, y) > 0.992f) c = add(c, mul({180, 190, 220}, 0.25f + 0.3f * hash2(y, x)));
        out[y * W + x] = toRGB(c);
      }
    const int n = built < 0 ? 0 : built;
    const float tailT = 0.1f + 1.3f * p.amount;
    for (int pass = 0; pass < 2; pass++) {
      const bool behind = pass == 0;
      if (p.flag)
        for (int i = 0; i < n; i++) {  // the orbit paths, faint
          const Orb& o = ob[i];
          float per = 6.2832f / (0.9f * powf(o.a, -1.5f));
          float px, py, pd; at(o, 0, px, py, pd);
          for (int k = 1; k <= 90; k++) {
            float x, y, d; at(o, per * k / 90.f, x, y, d);
            if ((d > 0) == behind) blendLine(out, W, H, px, py, x, y, o.comet ? P.comet : P.c[o.c], 0.12f);
            px = x; py = y;
          }
        }
      for (int i = 0; i < n; i++) drawBody(out, P, ob[i], tailT, behind);
      if (pass == 0) {  // the star, between the far and near halves
        float sr = fminf(W, H) * 0.06f + 1.f;
        dot(out, W, H, cx, cy, sr * 3.5f, P.glow, 0.10f, true);
        dot(out, W, H, cx, cy, sr * 1.8f, P.glow, 0.25f, true);
        dot(out, W, H, cx, cy, sr, P.star, 1.f, false);
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(orbits, fx::effect<fx::Orbits>("orbits", "Orbits")
    .group("sky", 60)
    .amount(40)
    .card(R"card(tog2:'Show orbits',cc:['Space','Star','Body colour 1','Body colour 2'],cl:['Space','Tails','Star and bodies'],amt:'Tail length',amt2:'Bodies',amt2Count:[1,16],pals:[['Solar','#78aaff','#ffa028'],['Ice','#3c8cff','#c8e6ff'],['Neon','#c828ff','#3cffdc'],['Ember','#ff4600','#ffc878'],['Green','#50c83c','#dcffc8'],['Rose','#ff508c','#ffdce6'],['Gold','#ffb41e','#fff0b4'],['Mono','#a0aac8','#ffffff']])card"));
