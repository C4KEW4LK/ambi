#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Binary and Berlin clocks
// Amount = style (binary digits in columns, binary bars, Berlin clock), flag = seconds.
class BinaryClock : public Effect {
  struct Pal { Col bg, on, off, on2; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 0, 0}, {255, 40, 20}, {40, 8, 6}, {255, 200, 30}, false},   // Berlin red and yellow
        {{0, 0, 2}, {40, 140, 255}, {8, 20, 40}, {120, 220, 255}, false}, // blue
        {{0, 2, 0}, {40, 255, 90}, {6, 34, 12}, {170, 255, 120}, false},  // green
        {{0, 0, 0}, {0, 0, 0}, {20, 20, 24}, {0, 0, 0}, true},             // rainbow
        {{0, 0, 0}, {255, 140, 10}, {36, 18, 2}, {255, 210, 100}, false},   // amber
        {{1, 0, 3}, {170, 60, 255}, {24, 8, 40}, {255, 120, 220}, false},   // violet
        {{0, 0, 0}, {230, 230, 240}, {24, 24, 28}, {170, 200, 255}, false}, // white
        {{0, 1, 2}, {0, 200, 190}, {4, 30, 30}, {255, 110, 80}, false},     // teal and coral
    };
    return P[i % NUM_PALETTES];
  }
  static void lamp(RGB* out, int W, int H, float x0, float y0, float x1, float y1, Col c) {
    // a rounded rectangle with a soft edge
    const float r = fminf(2.f, fminf(x1 - x0, y1 - y0) * 0.4f);
    for (int y = (int)floorf(y0); y <= (int)ceilf(y1); y++)
      for (int x = (int)floorf(x0); x <= (int)ceilf(x1); x++) {
        float px = x + 0.5f, py = y + 0.5f;
        float dx = fmaxf(fmaxf(x0 + r - px, px - (x1 - r)), 0.f), dy = fmaxf(fmaxf(y0 + r - py, py - (y1 - r)), 0.f);
        float d = sqrtf(dx * dx + dy * dy) - r;
        float a = clampf(0.5f - d, 0.f, 1.f);
        if (a > 0) blendPx(out, W, H, x, y, c, a);
      }
  }
 public:
  void reset(int w, int h) override { W = w; H = h; T = 0; }
  void step(float dt, const Params&) override { T += dt; }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg);
    int h = p.epoch ? p.hour : 10, m = p.epoch ? p.minute : 10, s = p.epoch ? p.second : 0;
    const int style = optIndex(p.amount, 3);
    auto onCol = [&](int k, int n) { return P.rainbow ? hueCol((float)k / n * 0.8f) : P.on; };
    if (style == 0) {
      // binary-coded digits: one column per digit, 1 2 4 8 from the bottom
      int hd = h;
      if (!p.h24) { hd = h % 12; if (hd == 0) hd = 12; }
      int digits[6] = {hd / 10, hd % 10, m / 10, m % 10, s / 10, s % 10};
      const int nd = p.flag ? 6 : 4;
      const bool wide = W >= H;
      const float cell = wide ? fminf((float)W / (nd + (nd / 2 - 1) * 0.6f + 0.5f), H / 4.4f) : fminf((float)H / (nd + (nd / 2 - 1) * 0.6f + 0.5f), W / 4.4f);
      const float total = cell * (nd + (nd / 2 - 1) * 0.6f);
      for (int d = 0; d < nd; d++) {
        float along = ((wide ? W : H) - total) * 0.5f + cell * (d + (d / 2) * 0.6f);
        for (int b = 0; b < 4; b++) {
          bool on = (digits[d] >> b) & 1;
          float across = ((wide ? H : W) - cell * 4) * 0.5f + cell * (3 - b);
          float x0 = wide ? along : across, y0 = wide ? across : along;
          if (!wide) { x0 = ((W - cell * 4) * 0.5f) + cell * b; }
          lamp(out, W, H, x0 + 1.f, y0 + 1.f, x0 + cell - 1.f, y0 + cell - 1.f, on ? onCol(d, nd) : P.off);
        }
      }
    } else if (style == 1) {
      // binary bars: hours, minutes (and seconds) as rows of bits, biggest on the left
      int vals[3] = {h, m, s}, bits[3] = {5, 6, 6};
      const int nr = p.flag ? 3 : 2;
      const bool wide = W >= H;
      const float cell = wide ? fminf(W / 6.5f, H / (nr * 1.3f + 0.3f)) : fminf(W / 6.5f, H / (nr * 1.6f));
      const float gx = (W - cell * 6) * 0.5f, gy = (H - cell * 1.3f * nr) * 0.5f;
      for (int r = 0; r < nr; r++)
        for (int b = 0; b < 6; b++) {
          int bit = 5 - b;
          if (bit >= bits[r]) continue;
          bool on = (vals[r] >> bit) & 1;
          float x0 = gx + b * cell, y0 = gy + r * cell * 1.3f;
          lamp(out, W, H, x0 + 1.f, y0 + 1.f, x0 + cell - 1.f, y0 + cell - 1.f, on ? onCol(r, nr) : P.off);
        }
    } else {
      // Berlin clock: seconds lamp, 5-hour, 1-hour, 5-minute (quarters in red), 1-minute rows
      const bool wide = W >= H;
      const float rowH = wide ? (H - 2.f) / 5.4f : fminf(14.f, (H - 2.f) / 6.f);
      const float top = (H - rowH * 5.4f) * 0.5f;
      const float m0 = 2.f, width = W - 4.f;
      Col red = P.rainbow ? hueCol(0.0f) : P.on, yel = P.rainbow ? hueCol(0.15f) : P.on2;
      // seconds lamp: on for even seconds
      const float cr = rowH * 0.6f, cx = W * 0.5f, cy = top + rowH * 0.7f;
      Col sc = (!p.flag || (s & 1) == 0) ? yel : P.off;
      for (int y = (int)(cy - cr - 1); y <= (int)(cy + cr + 1); y++)
        for (int x = (int)(cx - cr - 1); x <= (int)(cx + cr + 1); x++) {
          float d = sqrtf((x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - cy) * (y + 0.5f - cy));
          float a = clampf(cr - d + 0.5f, 0.f, 1.f);
          if (a > 0) blendPx(out, W, H, x, y, sc, a);
        }
      auto row = [&](int r, int n, int lit, bool fiveMin) {
        const float y0 = top + rowH * (1.4f + r), lw = width / n;
        for (int k = 0; k < n; k++) {
          bool on = k < lit;
          Col c = on ? ((fiveMin && (k % 3) != 2) ? yel : red) : P.off;
          if (!fiveMin && r == 3) c = on ? yel : P.off;
          lamp(out, W, H, m0 + k * lw + 0.6f, y0 + 0.8f, m0 + (k + 1) * lw - 0.6f, y0 + rowH - 0.8f, c);
        }
      };
      row(0, 4, h / 5, false);
      row(1, 4, h % 5, false);
      row(2, 11, m / 5, true);
      row(3, 4, m % 5, false);
    }
  }
};

}  // namespace fx

FX_REGISTER(binclock, fx::effect<fx::BinaryClock>("binclock", "Binary clock")
    .group("clocks", 30)
    .amount(0)
    .flag(1)
    .fixedSpeed()
    .card(R"card(clock:1,noSpeed:1,tog2:'Seconds',cl:['Background','Off','On'],amt:'Style',amtOpts:['Binary digits','Binary bars','Berlin clock'],pals:[['Berlin red and yellow','#ff2814','#ffc81e'],['Blue','#288cff','#78dcff'],['Green','#28ff5a','#aaff78'],['Rainbow','#ff3c3c','#3cc8ff'],['Amber','#ff8c0a','#ffd264'],['Violet','#aa3cff','#ff78dc'],['White','#e6e6f0','#aac8ff'],['Teal and coral','#00c8be','#ff6e50']])card"));
