#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Candles
// A row of candles; each flame sways and flickers on its own and lights the wax and the wall. They
// burn down: wax drips run down the sides and gather in a pile at the foot; a burnt-out candle
// smokes, then a new one fades in. Amount = number of candles (1..7), amount2 = draught (how much
// the flames dance), amount3 = burn speed (0 = they don't burn down).
class Candles : public Effect {
  static const int MAXC = 7, MAXD = 8;
  struct Drip { float u, y0, y, v, len; bool on, done; };  // u: across the front (-1..1); y0 where it started, y its head
  struct Candle { float h0, h, pile, out, relight; Drip d[MAXD]; float nextDrip; };
  Candle cd[MAXC];
  int nLaid = 0;
  struct Pal { Col flameIn, flameOut, wax, wall; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{255, 240, 190}, {255, 130, 20}, {235, 215, 180}, {28, 12, 4}},   // warm
        {{255, 230, 220}, {255, 90, 110}, {240, 200, 210}, {26, 6, 14}},   // rose
        {{220, 240, 255}, {60, 120, 255}, {210, 220, 235}, {4, 8, 22}},    // blue flame
        {{255, 250, 235}, {255, 190, 90}, {250, 250, 245}, {14, 12, 10}},  // white
        {{230, 255, 200}, {60, 220, 60}, {220, 235, 210}, {4, 16, 6}},     // green flame
        {{245, 225, 255}, {170, 60, 255}, {225, 210, 240}, {14, 4, 24}},   // violet flame
        {{255, 240, 190}, {255, 120, 20}, {170, 20, 30}, {24, 8, 6}},      // red wax
        {{255, 240, 190}, {255, 130, 20}, {60, 150, 160}, {6, 14, 18}},    // teal wax
    };
    return P[i % NUM_PALETTES];
  }
  void newCandle(Candle& c, int i, bool keepPile) {
    c.h0 = H * (0.30f + 0.22f * hash1(i * 7 + 3 + (int)(T * 10.f)));  // height above the bottom, px
    c.h = c.h0; c.out = 0; c.relight = keepPile ? 0.f : 1.f;
    if (!keepPile) c.pile = 0; else c.pile *= 0.6f;
    for (auto& d : c.d) d.on = d.done = false;
    c.nextDrip = 2.f + rng.f() * 6.f;
  }
  float candleW(int n) const { return fminf(W / (float)n * 0.42f, H * 0.16f); }
 public:
  void reset(int w, int h) override {
    W = w; H = h; T = 0; nLaid = 0;
    for (int i = 0; i < MAXC; i++) newCandle(cd[i], i, false);
    for (int i = 0; i < MAXC; i++) cd[i].h = cd[i].h0 * (0.55f + 0.45f * hash1(i * 13 + 1));  // not all new
  }
  void step(float dt, const Params& p) override {
    T += dt;
    const int n = 1 + (int)(p.amount * 6.f + 0.5f);
    // burn speed (amount3): off, or a full candle in about 18 min .. 4 min (at 1x)
    const float burnT = p.amount3 < 0.02f ? 0.f : 60.f * (16.f - 14.f * p.amount3);
    for (int i = 0; i < n; i++) {
      Candle& c = cd[i];
      const float w = candleW(n);
      if (c.relight > 0) { c.relight = fmaxf(0.f, c.relight - dt * 0.5f); }
      if (c.out > 0) {  // burnt out: the flame has gone; after a while a new candle fades in
        c.out += dt;
        if (c.out > 6.f) { newCandle(c, i + (int)T, true); c.relight = 1.f; }
        continue;
      }
      if (burnT > 0) {
        const float dh = c.h0 * dt / burnT;
        c.h -= dh;
        c.pile += dh * w * 0.25f;  // some of the wax runs down and gathers at the foot
        if (c.h < H * 0.05f) { c.h = H * 0.05f; c.out = 0.001f; }
        // drips: start at the rim, crawl down the side (slowing as they cool), then join the pile
        c.nextDrip -= dt * (0.5f + 2.f * p.amount3);
        if (c.nextDrip < 0) {
          c.nextDrip = 4.f + rng.f() * 8.f;
          for (auto& d : c.d)
            if (!d.on) { d = {(rng.f() * 2.f - 1.f) * 0.85f, H - c.h, H - c.h, H * (0.05f + 0.06f * rng.f()), 0, true, false}; break; }
        }
      }
      for (auto& d : c.d) {
        if (!d.on || d.done) continue;
        d.y += d.v * dt; d.v *= expf(-dt * 0.35f);
        const float floorY = H - 1.f - sqrtf(fmaxf(0.f, c.pile)) * 0.9f;
        if (d.y >= floorY) { d.y = floorY; d.done = true; c.pile += w * 0.6f; }
        else if (d.v < H * 0.004f) d.done = true;  // set hard on the way down
      }
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    const int n = 1 + (int)(p.amount * 6.f + 0.5f);
    const float draught = 0.3f + 1.7f * p.amount2;
    const float w = candleW(n);
    float cx[MAXC], top[MAXC], fl[MAXC], sway[MAXC], lit[MAXC];
    for (int i = 0; i < n; i++) {
      const Candle& c = cd[i];
      cx[i] = W * (i + 0.5f) / n;
      top[i] = H - c.h;
      float f = noise1(T * 3.1f * draught + i * 13.f), g = noise1(T * 11.f * draught + i * 5.f);
      fl[i] = 0.75f + 0.25f * f + 0.08f * (g - 0.5f) * draught;  // flicker
      sway[i] = (noise1(T * 0.9f * draught + i * 31.f) - 0.5f) * 2.2f * draught;
      lit[i] = c.out > 0 ? fmaxf(0.f, 1.f - c.out * 3.f) : 1.f - c.relight;  // flame strength (out: dies away)
    }
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        Col c = P.wall;  // the wall, lit by every flame
        for (int i = 0; i < n; i++) {
          if (lit[i] <= 0.f) continue;
          float fx = cx[i] + sway[i] * 0.5f, fy = top[i] - w * 1.4f;
          float dx = (x + 0.5f - fx) / W, dy = (y + 0.5f - fy) / H;
          c = add(c, mul(P.flameOut, 0.22f * fl[i] * lit[i] / (1.f + 60.f * (dx * dx + dy * dy))));
        }
        out[y * W + x] = toRGB(c);
      }
    for (int i = 0; i < n; i++) {
      const Candle& cn = cd[i];
      const float t = top[i], glow = 0.35f + 0.65f * lit[i];
      const float fade = cn.out > 4.f ? 1.f - (cn.out - 4.f) / 2.f : 1.f - cn.relight;  // old one fades out, new one in
      // the pile of melted wax at the foot: a low mound, wider than the candle
      const float ph = sqrtf(fmaxf(0.f, cn.pile)) * 0.9f, pw = w * 1.15f + ph * 1.6f;
      if (ph > 0.3f)
        for (int y = (int)(H - ph - 1); y < H; y++)
          for (int x = (int)(cx[i] - pw - 1); x <= (int)(cx[i] + pw + 1); x++) {
            const float u = (x + 0.5f - cx[i]) / pw, hgt = ph * (1.f - u * u) * (1.f - u * u);
            const float a = clampf(hgt - (H - (y + 0.5f)) + 0.5f, 0.f, 1.f);
            if (a <= 0) continue;
            const float sh = (0.45f + 0.35f * (1.f - fabsf(u))) * glow;
            blendPx(out, W, H, x, y, mul(P.wax, sh), a);
          }
      // wax body: lit from the flame above, darker at the sides; a soft dip at the top round the wick
      for (int y = (int)t; y < H; y++)
        for (int x = (int)(cx[i] - w); x <= (int)(cx[i] + w); x++) {
          float u = (x + 0.5f - cx[i]) / w;
          if (fabsf(u) > 1.f) continue;
          if (y + 0.5f < t + 1.2f * (1.f - u * u) * fminf(1.f, w * 0.25f) && fabsf(u) < 0.8f) continue;  // the melt pool
          float l = (1.f - 0.55f * u * u) * (0.55f + 0.45f * expf(-(y - t) / (H * 0.25f))) * (0.8f + 0.2f * fl[i] * lit[i]) * glow;
          blendPx(out, W, H, x, y, mul(P.wax, l), clampf((1.f - fabsf(u)) * 3.f, 0.f, 1.f) * fade);
        }
      // drips: raised streaks down the side, brighter on their lit edge, a bead at the end
      for (const auto& d : cn.d) {
        if (!d.on) continue;
        const float x = cx[i] + d.u * w, y0 = fmaxf(d.y0, t);
        if (d.y <= y0) continue;
        for (int y = (int)y0; y <= (int)d.y; y++) {
          const float k = (y - y0) / fmaxf(1.f, d.y - y0);
          const float l = (1.f - 0.5f * d.u * d.u) * (0.75f + 0.35f * expf(-(y - t) / (H * 0.25f))) * glow;
          blendPx(out, W, H, (int)x, y, mul(P.wax, fminf(1.2f, l * 1.15f)), (0.55f + 0.3f * k) * fade);
        }
        dot(out, W, H, x, d.y, 0.8f, mul(P.wax, 0.95f * glow), 0.8f * fade, false);
      }
      // wick
      blendPx(out, W, H, (int)cx[i], (int)t - 1, {30, 20, 15}, fade);
      if (cn.out > 0 && cn.out < 3.f)  // a thread of smoke when it goes out
        for (int k = 0; k < 10; k++) {
          const float sy = t - 2.f - k * 1.2f, sx = cx[i] + fsin(k * 0.7f + T * 3.f) * 0.6f * k * 0.2f;
          addPx(out, W, H, (int)sx, (int)sy, {90, 90, 100}, 0.25f * (1.f - k / 10.f) * (1.f - cn.out / 3.f));
        }
      if (lit[i] <= 0.f) continue;
      // flame: a smooth teardrop (round at the bottom, drawn out to a soft point), leaning with the
      // draught and stretching with the flicker; a bright core and a softer glowing edge
      const float fh = w * 2.6f * fl[i] * lit[i], fw = w * 0.6f;
      const float bx0 = cx[i], by0 = t - 1.f;
      const int yy0 = (int)(by0 - fh - 3), yy1 = (int)(by0 + 3);
      for (int y = yy0; y <= yy1; y++)
        for (int x = (int)(bx0 - fw * 2 - 3); x <= (int)(bx0 + fw * 2 + 3); x++) {
          const float v = (by0 - (y + 0.5f)) / fh;  // 0 at the base, 1 at the tip
          if (v < -0.25f || v > 1.15f) continue;
          const float vv = clampf((v + 0.2f) / 1.2f, 0.f, 1.f);
          const float half = fw * 2.9f * sqrtf(vv) * powf(1.f - vv, 1.5f) + 0.15f;  // teardrop profile, no corners
          const float lean = sway[i] * v * v;
          const float d = (x + 0.5f - bx0 - lean) / (half + 0.45f);
          float a = expf(-d * d * 2.2f) * smoothstepf(1.12f, 0.85f, v) * smoothstepf(-0.25f, -0.05f, v);
          if (a < 0.01f) continue;
          Col c = mix(P.flameIn, P.flameOut, clampf(v * 1.2f + fabsf(d) * 0.45f, 0.f, 1.f));
          if (v < 0.15f) c = mix(c, {60, 80, 255}, 0.35f * (1.f - v / 0.15f) * smoothstepf(0.2f, 0.8f, fabsf(d)));  // blue base
          addPx(out, W, H, x, y, c, a * (0.8f + 0.3f * fl[i]) * lit[i]);
        }
    }
  }
};

}  // namespace fx

FX_REGISTER(candles, fx::effect<fx::Candles>("candles", "Candles")
    .group("glow", 30)
    .psram()
    .card(R"card(cl:['Wall','Wax and glow','Flames'],amt:'Candles',amtOpts:['1','2','3','4','5','6','7'],amt2:'Draught',amt3:'Burn speed',pals:[['Warm','#ff8214','#fff0be'],['Rose','#ff5a6e','#ffe6dc'],['Blue flame','#3c78ff','#dcf0ff'],['White','#ffbe5a','#fffaeb'],['Green flame','#3cdc3c','#e6ffc8'],['Violet flame','#aa3cff','#f5e1ff'],['Red wax','#aa141e','#ff7814'],['Teal wax','#3c96a0','#ff8214']])card"));
