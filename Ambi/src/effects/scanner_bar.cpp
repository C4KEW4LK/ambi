#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Scanner bar
// Bars sweeping back and forth across the panel, each leaving a fading tail. Amount = number of bars,
// amount2 = tail length, amount3 = direction (side to side, up and down, or both at once), amount4 = bar
// width, flag = wrap round (out one side, in at the other) instead of bouncing, flag2 = slow down at
// the ends, flag3 = mirror (a second bar opposite each one).
// The light is kept per column (and per row): each step fades it, then paints the bars at their places
// in small steps, so a fast bar leaves an even tail without gaps.
class ScannerBar : public Effect {
  Col* bx = nullptr;  // light in each column (side-to-side bars)
  Col* by = nullptr;  // in each row (up-and-down bars)
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {
        {{255, 0, 0}, {255, 0, 0}, {255, 0, 0}},          // red scanner
        {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}},          // rainbow (drawn as hues)
        {{30, 90, 255}, {30, 90, 255}, {30, 90, 255}},    // blue
        {{40, 255, 60}, {40, 255, 60}, {40, 255, 60}},    // green
        {{255, 130, 0}, {255, 130, 0}, {255, 130, 0}},    // amber
        {{170, 40, 255}, {255, 40, 200}, {90, 60, 255}},  // purple
        {{240, 240, 255}, {240, 240, 255}, {240, 240, 255}}, // white
        {{255, 20, 20}, {30, 60, 255}, {255, 20, 20}},    // police: red and blue
    };
    return P[i % NUM_PALETTES];
  }
  // where bar i is along a line of length len (its left or top edge), for phase u (in sweeps)
  static float place(float u, float len, float w, bool wrap, bool ease) {
    u -= floorf(u);
    if (wrap) return u * (len + w) - w;
    float tri = u < 0.5f ? u * 2.f : 2.f - u * 2.f;  // 0 -> 1 -> 0
    if (ease) tri = 0.5f - 0.5f * fcos(tri * 3.14159265f);
    return tri * (len - w);
  }
  // add a bar [a, a + w) to a line of light, edges anti-aliased; keeps the brighter of what is there
  static void paint(Col* b, int n, float a, float w, Col c) {
    const int i0 = (int)floorf(a), i1 = (int)ceilf(a + w);
    for (int i = i0 < 0 ? 0 : i0; i < i1 && i < n; i++) {
      const float cov = clampf(fminf(i + 1.f, a + w) - fmaxf((float)i, a), 0.f, 1.f);
      if (cov <= 0) continue;
      Col& o = b[i];
      o.r = fmaxf(o.r, c.r * cov); o.g = fmaxf(o.g, c.g * cov); o.b = fmaxf(o.b, c.b * cov);
    }
  }

 public:
  ~ScannerBar() { release(); }
  void release() override { free(bx); free(by); bx = by = nullptr; }
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override {
    release();
    W = w; H = h; T = 0;
    bx = (Col*)calloc(W, sizeof(Col));
    by = (Col*)calloc(H, sizeof(Col));
  }
  void step(float dt, const Params& p) override {
    if (!bx || !by) return;
    static const int NB[5] = {1, 2, 3, 4, 6};
    static const float WD[5] = {1, 2, 4, 8, 16};
    const int n = NB[optIndex(p.amount, 5)], dirs = optIndex(p.amount3, 3);
    const float tail = 0.04f + 1.5f * p.amount2 * p.amount2;  // seconds for the tail to fade to a third
    const float fade = expf(-dt / tail);
    for (int i = 0; i < W; i++) bx[i] = mul(bx[i], fade);
    for (int i = 0; i < H; i++) by[i] = mul(by[i], fade);
    const float wsc = (W < H ? W : H) / 64.f;  // widths are for a 64 px high panel
    const float w = fmaxf(1.f, WD[optIndex(p.amount4, 5)] * wsc);
    const bool wrap = p.flag, ease = p.flag2, mirror = p.flag3;
    const float rate = wrap ? 0.6f : 0.4f;  // sweeps a second: a bounce is two sweeps
    const bool rainbow = !p.direct && p.palette % NUM_PALETTES == 1;
    // paint in steps of about a pixel of movement
    const float moveX = (W + w) * rate * 2.f * dt;
    const int sub = 1 + (int)(moveX > 64.f ? 64.f : moveX);
    for (int s = 1; s <= sub; s++) {
      const float t = T + dt * s / sub;
      for (int i = 0; i < n; i++) {
        const float u = t * rate + (float)i / n;
        Col c = rainbow ? hueCol((float)i / n + T * 0.03f) : (p.direct ? directCol(p, i % 3) : pal(p.palette)[i % 3]);
        if (dirs != 1) {
          const float a = place(u, (float)W, w, wrap, ease);
          paint(bx, W, a, w, c);
          if (mirror) paint(bx, W, W - w - a, w, c);
        }
        if (dirs != 0) {
          const float wy = fmaxf(1.f, w * (float)H / W);  // keep up-and-down bars in proportion
          const float a = place(u + (dirs == 2 ? 0.25f : 0.f), (float)H, wy, wrap, ease);
          paint(by, H, a, wy, c);
          if (mirror) paint(by, H, H - wy - a, wy, c);
        }
      }
    }
    T += dt;
  }
  void draw(RGB* out, const Params& p) override {
    if (!bx || !by) return;
    const int dirs = optIndex(p.amount3, 3);
    for (int y = 0; y < H; y++) {
      const Col r = dirs == 0 ? Col{0, 0, 0} : by[y];
      for (int x = 0; x < W; x++) {
        const Col c = dirs == 1 ? r : add(bx[x], r);
        out[y * W + x] = toRGB(c);
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(scanner_bar, fx::effect<fx::ScannerBar>("scannerbar", "Scanner bar")
    .group("glow", 96)
    .amount(0)
    .amount2(30)
    .amount3(0)
    .amount4(50)
    .flag2(1)
    .card(R"card(tog2:'Wrap round instead of bouncing',tog3:'Slow down at the ends',tog4:'Mirror',cc:['Bar 1','Bar 2','Bar 3'],cl:['Bar 1','Bar 2','Bar 3'],amt:'Bars',amtOpts:['1','2','3','4','6'],amt2:'Tail',amt3:'Direction',amt3Opts:['Side to side','Up and down','Both'],amt4:'Bar width',amt4Opts:['1 pixel','2 pixels','4 pixels','8 pixels','16 pixels'],pals:[['Red','#500000','#ff0000'],['Rainbow','#ff0000','#0000ff'],['Blue','#061230','#1e5aff'],['Green','#083010','#28ff3c'],['Amber','#301800','#ff8200'],['Purple','#2a0a40','#ff28c8'],['White','#303034','#f0f0ff'],['Police','#ff1414','#1e3cff']])card"));
