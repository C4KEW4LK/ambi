#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Digital clock
// The time in one of three old display styles. Nixie tubes: glass tubes with the lit numeral glowing
// in front of the faint stack of the others and the wire mesh; a new numeral fades in as the old one
// fades out. Flip cards: a card per digit, split across the middle; the top half of the old card folds
// down over the new one. 7-segment: slanted segments with the unlit ones faintly showing, like an LED
// or vacuum-fluorescent display.
// Amount = style, flag = seconds, flag2 = blinking colon. Follows the 12 / 24 hour choice.
class DigitalClock : public Effect {
  enum { NIXIE, FLIP, SEG, NSTYLES };
  struct Pal { Col lit, card, ink; };  // lit: tubes and segments; card and ink: the flip cards
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{255, 110, 25}, {38, 38, 42}, {240, 236, 226}},    // neon orange
        {{255, 30, 22}, {150, 22, 22}, {250, 250, 250}},    // red
        {{60, 255, 90}, {22, 52, 32}, {200, 255, 200}},     // green
        {{60, 240, 220}, {16, 42, 56}, {150, 240, 255}},    // cyan
        {{50, 120, 255}, {22, 32, 72}, {220, 230, 255}},    // blue
        {{255, 170, 30}, {62, 42, 16}, {255, 210, 120}},    // amber
        {{235, 240, 255}, {225, 225, 218}, {25, 25, 28}},   // white
        {{255, 60, 170}, {72, 22, 52}, {255, 200, 235}},    // pink
    };
    return P[i % NUM_PALETTES];
  }

  // ---- numerals as strokes in a unit box (x right, y down)
  struct Seg { float x0, y0, x1, y1; };
  static int strokes(int d, Seg* s) {
    int n = 0;
    float lx = 0, ly = 0;
    bool pen = false;
    auto to = [&](float x, float y) { if (pen && n < 64) s[n++] = {lx, ly, x, y}; lx = x; ly = y; pen = true; };
    auto up = [&] { pen = false; };
    auto arc = [&](float cx, float cy, float rx, float ry, float a0, float a1) {
      for (int i = 0; i <= 14; i++) { const float a = (a0 + (a1 - a0) * i / 14.f) * 0.0174533f; to(cx + rx * cosf(a), cy + ry * sinf(a)); }
    };
    auto bez = [&](float x0, float y0, float cx, float cy, float x1, float y1) {
      for (int i = 0; i <= 12; i++) { const float t = i / 12.f, u = 1 - t; to(u * u * x0 + 2 * u * t * cx + t * t * x1, u * u * y0 + 2 * u * t * cy + t * t * y1); }
    };
    switch (d) {
      case 0: arc(.5f, .5f, .42f, .48f, 0, 360); break;
      case 1: to(.26f, .2f); to(.54f, 0); to(.54f, 1); break;
      case 2: arc(.5f, .28f, .4f, .28f, -170, 25); to(.08f, 1); to(.94f, 1); break;
      case 3: arc(.5f, .26f, .36f, .25f, -160, 90); up(); arc(.5f, .74f, .42f, .26f, -90, 160); break;
      case 4: to(.72f, 1); to(.72f, 0); to(.06f, .68f); to(.96f, .68f); break;
      case 5: to(.88f, 0); to(.2f, 0); to(.15f, .45f); arc(.5f, .68f, .42f, .32f, -130, 150); break;
      case 6: bez(.82f, .03f, .1f, .15f, .09f, .68f); up(); arc(.5f, .7f, .41f, .3f, 0, 360); break;
      case 7: to(.05f, 0); to(.95f, 0); to(.38f, 1); break;
      case 8: arc(.5f, .25f, .34f, .25f, 0, 360); up(); arc(.5f, .73f, .42f, .27f, 0, 360); break;
      case 9: arc(.5f, .3f, .41f, .3f, 0, 360); up(); bez(.91f, .32f, .9f, .85f, .18f, .97f); break;
    }
    return n;
  }
  // draws numeral d into a w x h map, inside margins mx, my: core = the stroke (th px wide),
  // glow = a soft halo out to gr px (when wanted). d < 0: blank.
  static void raster(int d, int w, int h, float mx, float my, float th, float gr, uint8_t* core, uint8_t* glow) {
    memset(core, 0, w * h);
    if (glow) memset(glow, 0, w * h);
    if (d < 0) return;
    Seg s[64];
    const int n = strokes(d, s);
    const float sx = w - 2 * mx, sy = h - 2 * my;
    for (int i = 0; i < n; i++) { s[i].x0 = mx + s[i].x0 * sx; s[i].x1 = mx + s[i].x1 * sx; s[i].y0 = my + s[i].y0 * sy; s[i].y1 = my + s[i].y1 * sy; }
    const float igr = gr > 0 ? 1.f / gr : 0.f;
    for (int y = 0; y < h; y++)
      for (int x = 0; x < w; x++) {
        const float px = x + 0.5f, py = y + 0.5f;
        float best = 1e9f;
        for (int i = 0; i < n; i++) {
          const float dx = s[i].x1 - s[i].x0, dy = s[i].y1 - s[i].y0, ll = dx * dx + dy * dy;
          float t = ll > 0 ? ((px - s[i].x0) * dx + (py - s[i].y0) * dy) / ll : 0.f;
          t = clampf(t, 0.f, 1.f);
          const float ex = s[i].x0 + dx * t - px, ey = s[i].y0 + dy * t - py, dd = ex * ex + ey * ey;
          if (dd < best) best = dd;
        }
        const float dist = sqrtf(best);
        core[y * w + x] = (uint8_t)(clampf(th * 0.5f - dist + 0.5f, 0.f, 1.f) * 255.f);
        if (glow) { const float g = clampf(1.f - dist * igr, 0.f, 1.f); glow[y * w + x] = (uint8_t)(g * g * 255.f); }
      }
  }

  int style = -1, nd = 0, ncol = 0;
  bool secs = false;
  int dx[6], cx[2], tw = 0, th = 0, ty = 0;
  uint8_t* maps = nullptr;  // per digit: core, glow, old core, old glow; then the faint stack of every numeral
  int dig[6], old[6];
  float since[6];
  uint8_t* mp(int i, int k) const { return maps + (size_t)(i * 4 + k) * tw * th; }
  void marginsFor(float& mx, float& my, float& lw, float& gr) const {
    if (style == NIXIE) { mx = tw * 0.2f; my = th * 0.13f; lw = fmaxf(1.2f, tw * 0.075f); gr = tw * 0.28f; }
    else { mx = tw * 0.17f; my = th * 0.15f; lw = fmaxf(2.f, tw * 0.17f); gr = 0; }
  }
  void layout(int st, bool s) {
    free(maps); maps = nullptr;
    style = st; secs = s; nd = s ? 6 : 4; ncol = s ? 2 : 1;
    const float m = 2, gapF = 0.12f, colF = 0.45f;
    const float u = (W - 2 * m) / (nd + (nd / 2) * gapF + ncol * colF);
    tw = (int)u;
    const int g = (int)fmaxf(1.f, u * gapF), cg = (int)(u * colF);
    th = (int)fminf(H - 2 * m, tw * (st == SEG ? 1.75f : 1.9f));
    int x = (W - (nd * tw + (nd / 2) * g + ncol * cg)) / 2;
    for (int pr = 0; pr < nd / 2; pr++) {
      dx[2 * pr] = x; dx[2 * pr + 1] = x + tw + g; x = dx[2 * pr + 1] + tw;
      if (pr < ncol) { cx[pr] = x + cg / 2; x += cg; }
    }
    ty = (H - th) / 2;
    if (tw < 3 || th < 5) return;
    maps = (uint8_t*)malloc((size_t)(nd * 4 + 1) * tw * th);
    if (!maps) return;
    for (int i = 0; i < nd; i++) { dig[i] = -2; old[i] = -1; since[i] = 10; }
    memset(maps, 0, (size_t)(nd * 4 + 1) * tw * th);
    if (style == NIXIE) {  // the stack of unlit numerals behind the lit one
      float mx, my, lw, gr;
      marginsFor(mx, my, lw, gr);
      uint8_t* gh = mp(nd, 0);
      uint8_t* tmp = mp(0, 0);
      for (int d = 0; d < 10; d++) {
        raster(d, tw, th, mx, my, lw, 0, tmp, nullptr);
        for (int k = 0; k < tw * th; k++) if (tmp[k] > gh[k]) gh[k] = tmp[k];
      }
    }
  }
  void setDigit(int i, int v, bool animate) {
    float mx, my, lw, gr;
    marginsFor(mx, my, lw, gr);
    memcpy(mp(i, 2), mp(i, 0), (size_t)2 * tw * th);  // the old numeral (core and glow)
    old[i] = dig[i]; dig[i] = v;
    raster(v, tw, th, mx, my, lw, gr, mp(i, 0), style == NIXIE ? mp(i, 1) : nullptr);
    if (!animate) memcpy(mp(i, 2), mp(i, 0), (size_t)2 * tw * th);
    since[i] = animate ? 0.f : 10.f;
  }

  void drawNixie(RGB* out, const Pal& P, bool colonOn) {
    const Col core = mix(P.lit, {255, 255, 255}, 0.45f), ghostC = {60, 50, 44};
    const uint8_t* gh = mp(nd, 0);
    const float r = tw * 0.5f;
    for (int i = 0; i < nd; i++) {
      const float w = clampf(since[i] / 0.15f, 0.f, 1.f);
      const uint8_t *c1 = mp(i, 0), *g1 = mp(i, 1), *c0 = mp(i, 2), *g0 = mp(i, 3);
      const int x0 = dx[i];
      for (int y = 0; y < th; y++) {
        const int Y = ty + y;
        if (Y < 0 || Y >= H) continue;
        for (int x = 0; x < tw; x++) {
          const int X = x0 + x;
          if (X < 0 || X >= W) continue;
          // the glass: a domed top, square at the bottom
          float edge = fminf(fminf(x + 0.5f, tw - x - 0.5f), th - y - 0.5f);
          if (y + 0.5f < r) {
            const float ex = x + 0.5f - r, ey = y + 0.5f - r;
            edge = fminf(edge, r - sqrtf(ex * ex + ey * ey));
          }
          if (edge < -0.5f) continue;
          const int k = y * tw + x;
          const float in = clampf(edge + 0.5f, 0.f, 1.f);
          const float rim = clampf(1.6f - edge, 0.f, 1.f) * 0.45f;
          const float co = (c1[k] * w + c0[k] * (1 - w)) * (1.f / 255.f), gl = (g1[k] * w + g0[k] * (1 - w)) * (1.f / 255.f);
          const bool mesh = ((x + (y >> 1)) & 1) == 0 && (y & 1) == 0;
          Col c = {7, 7, 10};
          c = add(c, mul({60, 64, 76}, rim));
          if (x == (int)(tw * 0.24f) && y > r * 0.6f && y < th * 0.7f) c = add(c, {14, 14, 16});  // a highlight on the glass
          c = add(c, mul(ghostC, gh[k] * (1.f / 255.f) * 0.5f));
          c = add(c, mul(P.lit, gl * (mesh ? 0.75f : 0.5f)));
          if (mesh) c = add(c, mul(P.lit, 0.035f));
          c = add(c, mul(core, co));
          const RGB o = out[Y * W + X];
          out[Y * W + X] = toRGB(mix({(float)o.r, (float)o.g, (float)o.b}, c, in));
        }
      }
      // the warm glow on the base below
      for (int x = 0; x < tw; x++) {
        const float co = 0.5f + 0.5f * fsin((x + 0.5f) / tw * 3.14159f - 1.5708f);
        addPx(out, W, H, x0 + x, ty + th, P.lit, 0.12f * co * co);
      }
    }
    for (int k = 0; k < ncol; k++) {
      const float rr = fmaxf(0.8f, tw * 0.06f), a = colonOn ? 1.f : 0.12f;
      for (int j = 0; j < 2; j++) {
        const float y = ty + th * (j ? 0.66f : 0.38f);
        dot(out, W, H, cx[k], y, rr * 2.5f, P.lit, 0.18f * a, true);
        dot(out, W, H, cx[k], y, rr, core, a, true);
      }
    }
  }

  void drawFlip(RGB* out, const Pal& P, bool colonOn) {
    const int mid = th / 2;
    const Col top = mul(P.card, 1.1f), bot = mul(P.card, 0.94f), hinge = mul(P.card, 0.25f);
    for (int i = 0; i < nd; i++) {
      const float ph = clampf(since[i] / 0.6f, 0.f, 1.f);
      const float cs = fcos(ph * 3.14159f);
      const uint8_t *cur = mp(i, 0), *was = mp(i, 2);
      const int x0 = dx[i];
      for (int y = 0; y < th; y++) {
        const int Y = ty + y;
        if (Y < 0 || Y >= H) continue;
        const uint8_t* m = cur;
        int sy = y;
        float shade = 1.f;
        if (y < mid) {
          if (ph < 0.5f) {  // the old top half folding down towards us
            const float s = cs;
            if (y >= mid - mid * s) { m = was; sy = mid - (int)((mid - y) / fmaxf(s, 0.02f)); shade = 0.6f + 0.4f * s; }
            else shade = 0.8f + 0.2f * (1.f - s);  // the new card behind, in its shadow
          }
        } else {
          if (ph < 0.5f) m = was;
          else {  // the new bottom half coming down over the old one
            const float s = -cs;
            if (y < mid + (th - mid) * s) { sy = mid + (int)((y - mid) / fmaxf(s, 0.02f)); shade = 0.6f + 0.4f * s; }
            else m = was;
          }
        }
        sy = sy < 0 ? 0 : (sy >= th ? th - 1 : sy);
        for (int x = 0; x < tw; x++) {
          const int X = x0 + x;
          if (X < 0 || X >= W) continue;
          const bool corner = (x == 0 || x == tw - 1) && (y == 0 || y == th - 1);
          Col c;
          if (y == mid) c = hinge;
          else c = mul(mix(sy < mid ? top : bot, P.ink, m[sy * tw + x] * (1.f / 255.f)), shade);
          if (corner) blendPx(out, W, H, X, Y, c, 0.4f);
          else out[Y * W + X] = toRGB(c);
        }
      }
    }
    for (int k = 0; k < ncol; k++) {
      const float rr = fmaxf(0.8f, tw * 0.07f);
      for (int j = 0; j < 2; j++) dot(out, W, H, cx[k], ty + th * (j ? 0.66f : 0.34f), rr, P.ink, colonOn ? 0.9f : 0.15f, false);
    }
  }

  void drawSeg(RGB* out, const Pal& P, bool colonOn) {
    static const uint8_t BITS[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    const float t = fmaxf(1.6f, tw * 0.17f), gap = fmaxf(0.5f, t * 0.14f), k = 0.11f;
    const float mx = th * 0.5f * k + 0.5f;
    const Col off = mul(P.lit, 0.07f);
    for (int i = 0; i < nd; i++) {
      const float x0 = dx[i], L = x0 + mx + t * 0.5f, R = x0 + tw - mx - t * 0.5f;
      const float T0 = ty + t * 0.5f, B = ty + th - t * 0.5f, M = ty + th * 0.5f;
      const int bits = dig[i] >= 0 ? BITS[dig[i] % 10] : 0;
      auto put = [&](float* px, float* py, bool on) {
        for (int j = 0; j < 6; j++) px[j] += (M - py[j]) * k;  // slant
        if (on) fillConvex(out, W, H, px, py, 6, P.lit, 1.f);
        else fillConvex(out, W, H, px, py, 6, off, 1.f);
      };
      auto hor = [&](float yc, bool on) {
        const float a = L + gap, b = R - gap, h = t * 0.5f;
        float px[6] = {a, a + h, b - h, b, b - h, a + h}, py[6] = {yc, yc - h, yc - h, yc, yc + h, yc + h};
        put(px, py, on);
      };
      auto ver = [&](float xc, float y0, float y1, bool on) {
        const float a = y0 + gap, b = y1 - gap, h = t * 0.5f;
        float px[6] = {xc, xc + h, xc + h, xc, xc - h, xc - h}, py[6] = {a, a + h, b - h, b, b - h, a + h};
        put(px, py, on);
      };
      // segments a (top) to g (middle)
      hor(T0, bits & 1); ver(R, T0, M, bits & 2); ver(R, M, B, bits & 4); hor(B, bits & 8);
      ver(L, M, B, bits & 16); ver(L, T0, M, bits & 32); hor(M, bits & 64);
    }
    for (int c = 0; c < ncol; c++)
      for (int j = 0; j < 2; j++) {
        const float y = ty + th * (j ? 0.7f : 0.3f);
        dot(out, W, H, cx[c] + (ty + th * 0.5f - y) * k, y, t * 0.5f, colonOn ? P.lit : off, 1.f, false);
      }
  }

 public:
  ~DigitalClock() { release(); }
  void release() override { free(maps); maps = nullptr; style = -1; }
  void reset(int w, int h) override {
    release();
    W = w; H = h; T = 0;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    const int st = optIndex(p.amount, NSTYLES);
    const bool fresh = st != style || p.flag != secs;
    if (fresh) layout(st, p.flag);
    if (!maps) return;
    const bool known = p.epoch != 0;
    const int hh = known ? p.hour : 10, mm = known ? p.minute : 10, ss = known ? p.second : 0;
    int hd = hh;
    bool blank = false;
    if (!p.h24) { hd = hh % 12; if (hd == 0) hd = 12; blank = hd < 10; }
    const int v[6] = {blank ? -1 : hd / 10, hd % 10, mm / 10, mm % 10, ss / 10, ss % 10};
    for (int i = 0; i < nd; i++) {
      since[i] += dt;
      if (v[i] != dig[i]) setDigit(i, v[i], dig[i] != -2);
    }
  }
  void draw(RGB* out, const Params& p) override {
    for (int i = 0; i < W * H; i++) out[i] = {0, 0, 0};
    if (!maps) return;
    const Pal& P = pal(p.palette);
    const bool colonOn = !p.flag2 || p.epoch == 0 || p.secFrac < 0.5f;
    if (style == NIXIE) drawNixie(out, P, colonOn);
    else if (style == FLIP) drawFlip(out, P, colonOn);
    else drawSeg(out, P, colonOn);
  }
};

}  // namespace fx

FX_REGISTER(digiclock, fx::effect<fx::DigitalClock>("digiclock", "Digital clock")
    .group("clocks", 7)
    .amount(0)
    .fixedSpeed()
    .card(R"card(clock:1,noSpeed:1,tog2:'Seconds',tog3:'Blinking colon',amt:'Style',amtOpts:['Nixie tubes','Flip cards','7-segment'],pals:[['Neon orange','#ff6e19','#26262a'],['Red','#ff1e16','#961616'],['Green','#3cff5a','#163420'],['Cyan','#3cf0dc','#102a38'],['Blue','#3278ff','#162048'],['Amber','#ffaa1e','#3e2a10'],['White','#ebf0ff','#e1e1da'],['Pink','#ff3caa','#481634']])card"));
