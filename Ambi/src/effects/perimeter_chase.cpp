#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Perimeter chase
// Colour running round the edge of the panel, in rings one pixel wide, from the border in towards the middle.
// Amount = depth (how many rings: the border alone up to every ring to the centre), amount2 = style
// (spinning rainbow, stripes, chase lights, comets), amount3 = twist (each ring a little ahead of the
// one outside it, either way: spirals), flag = alternate rings turn the other way, flag2 = gaps between
// rings, flag3 = reverse.
// Each pixel belongs to ring r = its distance from the nearest edge; its place round that ring runs
// clockwise from the ring's top left corner, as a fraction of the ring's length, so every ring turns at
// the same rate, like a spinning wheel.
class PerimeterChase : public Effect {
  static const int MAXR = 160;
  float invLen[MAXR];  // 1 / length of each ring, in pixels
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {
        {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}},        // rainbow (drawn as the full spectrum)
        {{255, 30, 20}, {30, 220, 50}, {255, 190, 40}}, // Christmas
        {{255, 0, 200}, {0, 230, 255}, {170, 255, 0}},  // neon
        {{255, 40, 0}, {255, 140, 0}, {255, 230, 60}},  // fire
        {{0, 60, 255}, {0, 200, 255}, {120, 255, 220}}, // ocean
        {{255, 60, 160}, {160, 60, 255}, {60, 120, 255}}, // synthwave
        {{255, 200, 80}, {255, 140, 40}, {255, 240, 200}}, // gold
        {{255, 255, 255}, {120, 140, 255}, {255, 255, 255}}, // police: white and blue
    };
    return P[i % NUM_PALETTES];
  }

 public:
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    for (int r = 0; r < MAXR; r++) {
      const int rw = W - 1 - 2 * r, rh = H - 1 - 2 * r;  // edge lengths
      const int len = 2 * (rw + rh);
      invLen[r] = len > 0 ? 1.f / len : 1.f;
    }
  }
  void step(float dt, const Params&) override { T += dt; }
  void draw(RGB* out, const Params& p) override {
    const int rings = (((W < H ? W : H) + 1) / 2) < MAXR ? ((W < H ? W : H) + 1) / 2 : MAXR;  // to the centre
    const int depth = 1 + (int)(clampf(p.amount, 0.f, 1.f) * (rings - 1) + 0.5f);
    const int style = optIndex(p.amount2, 4);
    const float twist = (p.amount3 - 0.5f) * 0.12f;  // turns per ring
    const bool rainbow = !p.direct && p.palette % NUM_PALETTES == 0;
    Col C[3];
    for (int k = 0; k < 3; k++) C[k] = p.direct ? directCol(p, k) : pal(p.palette)[k];
    static const float RATE[4] = {0.2f, 0.15f, 0.12f, 0.3f};  // turns a second at 1x
    const float spin = T * RATE[style];
    // one turn of colour: the full spectrum, or the three colours blended round in a loop
    auto loopCol = [&](float u) -> Col {
      u -= floorf(u);
      if (rainbow) return hueCol(u);
      const float q = u * 3.f;
      const int i = (int)q;
      return mix(C[i % 3], C[(i + 1) % 3], q - i);
    };
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        int r = x;
        if (y < r) r = y;
        if (W - 1 - x < r) r = W - 1 - x;
        if (H - 1 - y < r) r = H - 1 - y;
        RGB& o = out[y * W + x];
        if (r >= depth || r >= MAXR || (p.flag2 && (r & 1))) { o = {0, 0, 0}; continue; }
        // place round the ring, clockwise from its top left corner
        const int x0 = r, y0 = r, x1 = W - 1 - r, y1 = H - 1 - r, rw = x1 - x0, rh = y1 - y0;
        int s;
        if (y == y0) s = x - x0;
        else if (x == x1) s = rw + (y - y0);
        else if (y == y1) s = rw + rh + (x1 - x);
        else s = 2 * rw + rh + (y1 - y);
        int dir = p.flag3 ? -1 : 1;
        if (p.flag && (r & 1)) dir = -dir;
        const float len = 1.f / invLen[r];
        float u = s * invLen[r] - dir * spin + r * twist;
        u -= floorf(u);
        Col c;
        switch (style) {
          case 0: c = loopCol(u); break;  // spinning rainbow: one turn of colour per ring
          case 1: {  // stripes: six bands with soft edges
            const float q = u * 6.f;
            const int i = (int)q;
            const float f = q - i, e = smoothstepf(0.f, 0.08f, f) * smoothstepf(1.f, 0.92f, f);
            c = rainbow ? mul(hueCol(i / 6.f), 0.15f + 0.85f * e) : mul(C[i % 3], 0.15f + 0.85f * e);
            break;
          }
          case 2: {  // chase lights: a bulb every three pixels, lit two at a time, stepping along
            const int reps = 3 * (len / 9.f < 1.f ? 1 : (int)(len / 9.f + 0.5f));  // a whole number of three-bulb groups
            const float q = u * reps;
            const int i = (int)q;
            const float f = q - i;
            const float on = smoothstepf(0.f, 0.15f, f) * smoothstepf(0.7f, 0.5f, f);
            c = mul(rainbow ? hueCol((float)i / reps) : C[i % 3], 0.05f + 0.95f * on);
            break;
          }
          default: {  // comets: three bright heads per ring with fading tails
            const float q = u * 3.f;
            const int i = (int)q;
            const float f = q - i;  // 0 at the tail end, 1 at the head
            const float tail = f * f * f * f;
            Col k = rainbow ? hueCol((i + r * 0.07f) / 3.f) : C[(i + r) % 3];
            c = add(mul(k, tail), mul({255, 255, 255}, smoothstepf(0.9f, 1.f, f) * 0.6f));
            break;
          }
        }
        o = toRGB(c);
      }
  }
};

}  // namespace fx

FX_REGISTER(perimeter_chase, fx::effect<fx::PerimeterChase>("perimeterchase", "Perimeter chase")
    .group("glow", 94)
    .amount(30)
    .amount2(0)
    .amount3(50)
    .card(R"card(tog2:'Alternate rings turn the other way',tog3:'Gaps between rings',tog4:'Reverse',cc:['Colour 1','Colour 2','Colour 3'],cl:['Colour 1','Colour 2','Colour 3'],amt:'Depth (to the centre)',amt2:'Style',amt2Opts:['Spinning rainbow','Stripes','Chase lights','Comets'],amt3:'Twist',pals:[['Rainbow','#ff0000','#0000ff'],['Christmas','#ff1e14','#1edc32'],['Neon','#ff00c8','#00e6ff'],['Fire','#ff2800','#ffe63c'],['Ocean','#003cff','#78ffdc'],['Synthwave','#ff3ca0','#3c78ff'],['Gold','#ff8c28','#fff0c8'],['Police','#ffffff','#788cff']])card"));
