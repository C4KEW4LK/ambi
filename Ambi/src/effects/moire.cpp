#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Moire
// Two patterns of fine lines laid over each other and moved slowly: where their lines fall in and out of
// step, large ghostly bands appear. Amount = pattern (rings, lines, spokes, grid), amount2 = line
// spacing, flag = colour layers (each pattern its own colour, adding where they cross; off: the patterns
// as dark sheets with clear lines, light showing only where both are clear).
class Moire : public Effect {
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {
        {{255, 255, 255}, {255, 255, 255}, {0, 0, 0}},    // black and white
        {{255, 40, 40}, {40, 120, 255}, {0, 0, 0}},       // red and blue
        {{255, 0, 200}, {0, 230, 255}, {10, 0, 20}},      // neon
        {{255, 140, 0}, {255, 230, 120}, {20, 5, 0}},     // amber
        {{40, 255, 120}, {40, 160, 255}, {0, 10, 10}},    // green and blue
        {{255, 80, 170}, {170, 80, 255}, {10, 0, 15}},    // pink and violet
        {{255, 210, 120}, {200, 220, 255}, {0, 0, 0}},    // gold and silver
        {{255, 60, 0}, {0, 200, 255}, {0, 0, 0}},         // orange and cyan
    };
    return P[i % NUM_PALETTES];
  }
  // a line pattern 0..1 from a stripe coordinate v (in periods): bright thin lines with soft edges
  static float lines(float v) {
    v -= floorf(v);
    const float d = fabsf(v - 0.5f);  // 0 on the line .. 0.5 between
    return clampf((0.22f - d) * 8.f, 0.f, 1.f);
  }

 public:
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override { W = w; H = h; T = 0; }
  void step(float dt, const Params&) override { T += dt; }
  void draw(RGB* out, const Params& p) override {
    const int pattern = optIndex(p.amount, 4);
    const float sc = 64.f / (W < H ? W : H);
    const float spacing = (2.5f + 6.f * p.amount2) / sc;  // pixels between lines
    const float isp = 1.f / spacing;
    Col C[3];
    for (int k = 0; k < 3; k++) C[k] = p.direct ? directCol(p, k) : pal(p.palette)[k];
    const bool colour = p.flag;
    const float t = T * 0.25f;
    // layer centres drift round the middle, in opposite directions
    const float m = (W < H ? W : H) * 0.22f;
    const float ax = W * 0.5f + fcos(t) * m * 1.3f, ay = H * 0.5f + fsin(t * 0.8f) * m;
    const float bx = W * 0.5f - fcos(t * 0.9f) * m * 1.3f, by = H * 0.5f - fsin(t * 0.7f) * m;
    // line directions turn slowly against each other
    const float th1 = t * 0.35f, th2 = -t * 0.3f + 0.15f;
    const float c1 = fcos(th1), s1 = fsin(th1), c2 = fcos(th2), s2 = fsin(th2);
    const int spokes = (int)(6.2832f * (W < H ? W : H) * 0.4f * isp);  // about the spacing apart mid-way out
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        const float px = x + 0.5f, py = y + 0.5f;
        float l1, l2;
        switch (pattern) {
          case 0: {  // rings round two moving centres
            const float dx1 = px - ax, dy1 = py - ay, dx2 = px - bx, dy2 = py - by;
            l1 = lines(sqrtf(dx1 * dx1 + dy1 * dy1) * isp);
            l2 = lines(sqrtf(dx2 * dx2 + dy2 * dy2) * isp);
            break;
          }
          case 1:  // straight lines at slowly changing angles
            l1 = lines((px * c1 + py * s1) * isp);
            l2 = lines((px * c2 + py * s2) * isp + t);
            break;
          case 2: {  // spokes from two moving centres
            l1 = lines(fastAtan2(py - ay, px - ax) * 0.15915494f * spokes);
            l2 = lines(fastAtan2(py - by, px - bx) * 0.15915494f * spokes);
            break;
          }
          default: {  // square grids, turned against each other
            const float u1 = (px - W * 0.5f) * c1 + (py - H * 0.5f) * s1, v1 = -(px - W * 0.5f) * s1 + (py - H * 0.5f) * c1;
            const float u2 = (px - W * 0.5f) * c2 + (py - H * 0.5f) * s2, v2 = -(px - W * 0.5f) * s2 + (py - H * 0.5f) * c2;
            l1 = fmaxf(lines(u1 * isp), lines(v1 * isp));
            l2 = fmaxf(lines(u2 * isp), lines(v2 * isp));
            break;
          }
        }
        Col c;
        if (colour) c = add(add(mul(C[2], 1.f - fmaxf(l1, l2)), mul(C[0], l1 * 0.8f)), mul(C[1], l2 * 0.8f));
        else c = mix(C[2], mix(C[0], C[1], 0.5f), (1.f - l1) * (1.f - l2));  // light where neither has a line
        out[y * W + x] = toRGB(c);
      }
  }
};

}  // namespace fx

FX_REGISTER(moire, fx::effect<fx::Moire>("moire", "Moire")
    .group("maths", 106)
    .amount(0)
    .amount2(20)
    .card(R"card(tog2:'Colour layers',cc:['First pattern','Second pattern','Background'],cl:['First pattern','Second pattern','Background'],amt:'Pattern',amtOpts:['Rings','Lines','Spokes','Grid'],amt2:'Line spacing',pals:[['Black and white','#000000','#ffffff'],['Red and blue','#ff2828','#2878ff'],['Neon','#ff00c8','#00e6ff'],['Amber','#ff8c00','#ffe678'],['Green and blue','#28ff78','#28a0ff'],['Pink and violet','#ff50aa','#aa50ff'],['Gold and silver','#ffd278','#c8dcff'],['Orange and cyan','#ff3c00','#00c8ff']])card"));
