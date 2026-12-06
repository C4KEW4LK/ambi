#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Voronoi cells
// Each cell is the area closest to its centre; the centres wander, so the cells keep squeezing,
// splitting and swapping neighbours. Amount = edge width, amount2 = number of cells,
// flag = show the centres.
class Voronoi : public Effect {
  static const int MAXN = 40;
  struct Sd { float x, y, vx, vy, ph, hue; };
  Sd sd[MAXN];
  int n = 0;
  struct Pal { Col a, b, c, edge; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {4, 4, 8}, true},                     // stained glass
        {{20, 60, 160}, {40, 170, 220}, {170, 240, 255}, {2, 6, 20}, false},    // ice
        {{120, 20, 0}, {230, 110, 10}, {255, 220, 120}, {20, 4, 0}, false},     // lava crust
        {{20, 70, 30}, {90, 170, 60}, {200, 240, 140}, {6, 16, 6}, false},      // leaf
        {{60, 20, 140}, {170, 70, 230}, {255, 190, 255}, {4, 0, 10}, false},    // violet
        {{150, 80, 30}, {220, 150, 70}, {250, 220, 160}, {20, 10, 4}, false},   // desert
        {{0, 60, 90}, {20, 170, 180}, {170, 255, 230}, {0, 8, 14}, false},      // ocean
        {{60, 60, 70}, {140, 140, 150}, {240, 240, 245}, {0, 0, 0}, false},     // mono
    };
    return P[i % NUM_PALETTES];
  }
 public:
  void reset(int w, int h) override {
    W = w; H = h; T = 0; n = 0;
    for (int i = 0; i < MAXN; i++) {
      Sd& s = sd[i];
      s.x = rng.f() * w; s.y = rng.f() * h;
      float a = rng.f() * 6.2832f, sp = fminf(w, h) * (0.05f + 0.1f * rng.f());
      s.vx = cosf(a) * sp; s.vy = sinf(a) * sp; s.ph = rng.f() * 6.28f; s.hue = rng.f();
    }
  }
  int customBase() const override { return 1; }  // custom colours recolour the Ice palette (dark to bright)
  void step(float dt, const Params& p) override {
    T += dt;
    n = 6 + (int)(p.amount2 * (MAXN - 6) + 0.5f);
    for (int i = 0; i < n; i++) {
      Sd& s = sd[i];
      // wander: the heading turns slowly, bounce off the edges
      float turn = (noise1(T * 0.3f + i * 7.1f) - 0.5f) * 2.f * dt;
      float c = cosf(turn), sn = sinf(turn), vx = s.vx * c - s.vy * sn, vy = s.vx * sn + s.vy * c;
      s.vx = vx; s.vy = vy;
      s.x += s.vx * dt; s.y += s.vy * dt;
      if (s.x < 0) { s.x = -s.x; s.vx = fabsf(s.vx); }
      if (s.x > W) { s.x = 2.f * W - s.x; s.vx = -fabsf(s.vx); }
      if (s.y < 0) { s.y = -s.y; s.vy = fabsf(s.vy); }
      if (s.y > H) { s.y = 2.f * H - s.y; s.vy = -fabsf(s.vy); }
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    const float ew = 0.3f + 2.2f * p.amount + (p.flag2 ? 0.4f : 0.f);  // edge width, px
    Col cc[MAXN];
    for (int i = 0; i < n; i++) {
      float t = sd[i].hue;
      if (P.rainbow) cc[i] = mul(hueCol(t + T * 0.01f), 0.85f);
      else cc[i] = t < 0.5f ? mix(P.a, P.b, t * 2.f) : mix(P.b, P.c, t * 2.f - 1.f);
    }
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        float px = x + 0.5f, py = y + 0.5f, d1 = 1e9f, d2 = 1e9f;
        int i1 = 0, i2 = 0;
        for (int i = 0; i < n; i++) {
          float dx = px - sd[i].x, dy = py - sd[i].y, d = dx * dx + dy * dy;
          if (d < d1) { d2 = d1; i2 = i1; d1 = d; i1 = i; } else if (d < d2) { d2 = d; i2 = i; }
        }
        // distance to the edge between the two nearest centres
        float ex = sd[i2].x - sd[i1].x, ey = sd[i2].y - sd[i1].y, el = sqrtf(ex * ex + ey * ey) + 1e-4f;
        float edge = (d2 - d1) / (2.f * el);
        float shade = 1.f - 0.35f * clampf(sqrtf(d1) / (fminf(W, H) * 0.35f), 0.f, 1.f);  // brighter at the centre
        const float inside = clampf((edge - ew * 0.5f) + 0.5f, 0.f, 1.f);
        Col c;
        if (p.flag2) {  // borders only: glowing lines in the colours of the cells they divide, on black
          Col line = mix(cc[i1], cc[i2], 0.5f);
          if (!P.rainbow) line = add(line, mul(P.c, 0.25f));
          c = mul(line, (1.f - inside) * 1.2f);
        } else {
          c = mix(P.edge, mul(cc[i1], shade), inside);
        }
        out[y * W + x] = toRGB(c);
      }
    if (p.flag) for (int i = 0; i < n; i++) dot(out, W, H, sd[i].x, sd[i].y, 0.8f, {255, 255, 255}, 0.8f, false);
  }
};

}  // namespace fx

FX_REGISTER(voronoi, fx::effect<fx::Voronoi>("voronoi", "Voronoi")
    .group("maths", 60)
    .amount(30)
    .amount2(40)
    .card(R"card(tog2:'Show centres',tog3:'Borders only',cl:['Edges','Cells','Bright cells'],amt:'Edge width',amt2:'Cells',amt2Count:[6,40],pals:[['Stained glass','#ff3c3c','#3c8cff'],['Ice','#1440a0','#aaf0ff'],['Lava crust','#e66e0a','#ffdc78'],['Leaf','#5aaa3c','#c8f08c'],['Violet','#aa46e6','#ffbeff'],['Desert','#dc9646','#fadca0'],['Ocean','#14aab4','#aaffe6'],['Mono','#8c8c96','#f0f0f5']])card"));
