#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Falling leaves
// Leaves drift down swinging like pendulums (falling fastest at the bottom of each swing), rocking
// and tumbling (edge-on they look thin and darker). Amount = number of leaves, amount2 = wind,
// flag = leaves settle into a pile at the bottom; when it gets high a gust sweeps across, lifting
// the settled leaves one by one and blowing them off the panel.
class Leaves : public Effect {
  static const int MAXL = 60;
  struct Leaf {
    float x0, y, ph, sw, amp, vy, tumble, spin, len, wid, tint; uint8_t col;
    // landing: glides from where it touched the pile (s*) to its resting spot (column tb) over ~0.5 s
    bool landing; float lt, sx, sy, sa, swid, sbr, tx, ta; int tb;
  };
  Leaf* lv = nullptr;        // MAXL leaves, allocated while shown
  float drift = 0;
  RGB* ground = nullptr;     // settled leaves, drawn over the background
  uint8_t* gmask = nullptr;  // coverage of the settled leaves
  float* pileTop = nullptr;  // y of the pile surface per column
  float gust = -1;           // > = 0 while a gust is blowing the pile away
  // every settled leaf is remembered so the gust can lift them individually
  static const int MAXP = 500;
  struct Settled {
    float x, y, a, len, wid, tint;  // resting place
    float vx, vy, ph, tum, spd, delay; uint8_t col; bool fly, gone;
  };
  Settled* pile = nullptr;
  int np = 0;
  float gdir = 1, genv = 0;  // gust direction and strength (0..1, also pushes falling leaves)
  struct Pal { Col sky0, sky1; Col c[4]; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{10, 6, 4}, {40, 22, 14}, {{200, 50, 20}, {235, 120, 20}, {240, 190, 50}, {120, 60, 25}}},    // autumn
        {{14, 8, 18}, {50, 30, 50}, {{255, 170, 200}, {255, 220, 230}, {240, 120, 170}, {255, 245, 250}}}, // blossom
        {{8, 6, 2}, {38, 28, 8}, {{250, 200, 40}, {230, 160, 20}, {255, 230, 120}, {190, 120, 20}}},   // golden
        {{2, 8, 6}, {12, 32, 22}, {{60, 160, 50}, {120, 200, 60}, {30, 110, 50}, {170, 210, 90}}},     // forest
        {{10, 3, 3}, {40, 12, 10}, {{220, 30, 20}, {180, 20, 30}, {250, 80, 40}, {140, 10, 20}}},       // red maple
        {{6, 10, 6}, {30, 44, 30}, {{150, 230, 80}, {110, 200, 60}, {190, 250, 120}, {80, 170, 60}}},    // spring
        {{4, 6, 12}, {24, 32, 48}, {{200, 220, 240}, {160, 190, 220}, {240, 250, 255}, {130, 160, 200}}},// frost
        {{8, 4, 10}, {30, 16, 36}, {{150, 60, 180}, {200, 100, 220}, {110, 40, 140}, {230, 160, 240}}},  // purple
    };
    return P[i % NUM_PALETTES];
  }
  void spawn(Leaf& l, bool anywhere) {
    l.x0 = rng.f() * W; l.y = anywhere ? rng.f() * H : -6.f - rng.f() * 10.f;
    l.ph = rng.f() * 6.28f; l.sw = 1.2f + rng.f() * 1.0f; l.amp = 3.f + rng.f() * 6.f;
    l.vy = H * (0.05f + 0.05f * rng.f()); l.tumble = rng.f() * 6.28f; l.spin = 1.5f + rng.f() * 3.f;
    l.len = 2.0f + rng.f() * 1.2f; l.wid = 1.4f + rng.f() * 0.7f; l.tint = 0.8f + rng.f() * 0.3f;
    l.col = rng.next() % 4;
    l.landing = false;
  }
  static float ease(float t) { t = clampf(t, 0.f, 1.f); return t * t * (3.f - 2.f * t); }
  float restY(const Leaf& l) const { return pileTop[l.tb] - l.wid * 0.6f; }
  float px(const Leaf& l, float windAmp) const { return l.x0 + drift + l.amp * windAmp * fsin(l.ph); }
  // soft leaf shape: an ellipse along angle a, half-length len, half-width wid (narrow when edge-on)
  template <class F> void shape(float cx, float cy, float a, float len, float wid, F plot) const {
    float ca = fcos(a), sa = fsin(a);
    int r = (int)ceilf(len) + 1;
    for (int y = (int)cy - r; y <= (int)cy + r; y++)
      for (int x = (int)cx - r; x <= (int)cx + r; x++) {
        int hits = 0;
        for (int sy = 0; sy < 2; sy++)
          for (int sx = 0; sx < 2; sx++) {
            float dx = x + 0.25f + 0.5f * sx - cx, dy = y + 0.25f + 0.5f * sy - cy;
            float u = (dx * ca + dy * sa) / len, v = (-dx * sa + dy * ca) / wid;
            hits += u * u + v * v <= 1.f;
          }
        if (hits) plot(x, y, hits * 0.25f);
      }
  }
 public:
  ~Leaves() { free(ground); free(gmask); free(pileTop); free(lv); free(pile); }
  void release() override { free(ground); free(gmask); free(pileTop); free(lv); free(pile); ground = nullptr; gmask = nullptr; pileTop = nullptr; lv = nullptr; pile = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; drift = 0; gust = -1; np = 0; genv = 0;
    free(ground); free(gmask); free(pileTop); free(pile);
    pile = (Settled*)malloc(sizeof(Settled) * MAXP);
    ground = (RGB*)calloc(w * h, sizeof(RGB)); gmask = (uint8_t*)calloc(w * h, 1);
    pileTop = (float*)malloc(sizeof(float) * w);
    for (int x = 0; x < w; x++) pileTop[x] = (float)h;
    free(lv);
    lv = (Leaf*)malloc(sizeof(Leaf) * MAXL);
    for (int i = 0; i < MAXL; i++) spawn(lv[i], true);
  }
  void step(float dt, const Params& p) override {
    T += dt;
    const int n = 10 + (int)(p.amount * (MAXL - 10));
    const float wind = p.amount2;
    drift += (wind - 0.3f) * 4.f * dt;  // steady breeze one way when the wind is up
    // the gust swells while it is clearing the pile and dies away after
    genv += ((gust >= 0 && gust < 9.f ? 1.f : 0.f) - genv) * fminf(1.f, dt * (gust >= 0 ? 2.5f : 0.8f));
    drift += gdir * 55.f * genv * dt;
    const float windAmp = 0.4f + 1.6f * wind;
    for (int i = 0; i < n; i++) {
      Leaf& l = lv[i];
      l.ph += l.sw * dt;
      l.tumble += l.spin * dt;
      // pendulum fall: fastest at the bottom of the swing (cos of the phase near +-1)
      l.y += l.vy * (0.45f + 0.75f * fabsf(fcos(l.ph))) * dt;
      float x = px(l, windAmp);
      float xw = fmodf(fmodf(x, (float)W) + W, (float)W);
      int cx = (int)xw;
      if (cx >= W) cx = W - 1;
      if (l.landing) {
        if (!p.flag) { l.landing = false; continue; }  // pile switched off mid-glide: just fall on
        l.lt += dt / 0.5f;
        if (l.lt < 1.f) continue;
        // settled: stamp it into the pile where the glide ended
        float xr = fmodf(fmodf(l.tx, (float)W) + W, (float)W);
        Col c = mul(lerpColLeaf(l), 0.85f);
        const float ry = restY(l);
        if (gust >= 0) {
          // touched down just as the gust arrived: it is caught by the wind straight away
          if (np < MAXP) {
            Settled& s = pile[np++];
            s.x = xr; s.y = ry; s.a = l.ta; s.len = l.len; s.wid = l.wid; s.tint = l.tint; s.col = l.col;
            s.fly = s.gone = false; s.delay = gust; s.spd = 55.f + 55.f * rng.f();
          }
          spawn(l, false);
          continue;
        }
        if (np < MAXP) {
          Settled& s = pile[np++];
          s.x = xr; s.y = ry; s.a = l.ta; s.len = l.len; s.wid = l.wid; s.tint = l.tint; s.col = l.col;
          s.fly = s.gone = false;
        }
        shape(xr, ry, l.ta, l.len, l.wid, [&](int x, int y, float cov) {
          x = (x % W + W) % W;
          if (y < 0 || y >= H) return;
          int k = y * W + x;
          RGB& g = ground[k];
          g = toRGB(mix({(float)g.r, (float)g.g, (float)g.b}, c, cov));
          gmask[k] = (uint8_t)fminf(255.f, gmask[k] + cov * 255.f);
          if (y < pileTop[x]) pileTop[x] = (float)y + 0.5f;
        });
        spawn(l, false);
        continue;
      }
      if (p.flag && gust < 0 && l.y + l.wid >= pileTop[cx]) {
        // touched the pile: pick the lowest spot nearby (so the pile spreads into a mound instead
        // of stacking into towers) and glide there, turning to lie almost flat
        int best = cx, bd = 0;
        for (int d = -5; d <= 5; d++) {
          int x = (cx + d + W) % W;
          if (pileTop[x] - 0.3f * abs(d) > pileTop[best] - 0.3f * abs(bd)) { best = x; bd = d; }
        }
        float flip = fabsf(fcos(l.tumble));
        l.landing = true; l.lt = 0;
        l.sx = xw; l.sy = l.y; l.sa = 0.6f * fsin(l.ph) + 0.4f;
        l.swid = l.wid * (0.35f + 0.65f * flip); l.sbr = 0.55f + 0.45f * flip;
        l.tx = cx + bd + 0.5f;  // unwrapped (may be off the edge): it never glides across the panel
        l.ta = 0.25f * fsin(l.ph); l.tb = best;
        continue;
      }
      if (l.y > H + 8) spawn(l, false);
    }
    if (p.flag) {
      float top = (float)H;
      for (int x = 0; x < W; x++) if (pileTop[x] < top) top = pileTop[x];
      if (gust < 0 && (top < H * 0.62f || np >= MAXP)) startGust(wind, top);  // pile getting high
      if (gust >= 0) stepGust(dt);
    } else if (pileTop[0] < H || gust >= 0 || np) {
      memset(gmask, 0, W * H);
      for (int x = 0; x < W; x++) pileTop[x] = (float)H;
      gust = -1; np = 0;
    }
  }
  // the gust front crosses the panel from the upwind side; each leaf lifts as it passes (the top of
  // the pile first), then tumbles away on the wind
  void startGust(float wind, float top) {
    gust = 0;
    gdir = wind >= 0.3f ? 1.f : -1.f;
    if (fabsf(wind - 0.3f) < 0.05f) gdir = (rng.next() & 1) ? 1.f : -1.f;
    memset(gmask, 0, W * H);  // the pile is drawn leaf by leaf from now on
    const float frontSpeed = W / 1.4f, depthSpan = fmaxf(2.f, H - top);
    for (int i = 0; i < np; i++) {
      Settled& s = pile[i];
      float dist = gdir > 0 ? s.x : W - s.x;
      s.delay = 0.35f + dist / frontSpeed + 0.6f * (s.y - top) / depthSpan + 0.3f * rng.f();
      s.fly = s.gone = false;
      s.spd = 55.f + 55.f * rng.f();
    }
  }
  void stepGust(float dt) {
    gust += dt;
    bool any = false;
    for (int i = 0; i < np; i++) {
      Settled& s = pile[i];
      if (s.gone) continue;
      any = true;
      if (!s.fly) {
        if (gust < s.delay) continue;
        s.fly = true;
        s.vx = gdir * (8.f + 12.f * rng.f()); s.vy = -(20.f + 34.f * rng.f());
        s.ph = rng.f() * 6.28f; s.tum = 0;
      }
      const float target = gdir * s.spd * (0.4f + 0.6f * genv);
      s.vx += (target - s.vx) * fminf(1.f, dt * 2.2f);
      s.vy += 22.f * dt;            // light leaves: gravity barely wins against the lift
      s.vy *= 1.f - fminf(1.f, dt * 0.8f);
      s.ph += 7.f * dt;
      s.tum += (5.f + s.spd * 0.06f) * dt;
      s.x += s.vx * dt;
      s.y += (s.vy + 10.f * fsin(s.ph)) * dt;  // fluttering
      if (s.y > H - 1.f) { s.y = H - 1.f; s.vy = -fabsf(s.vy) * 0.4f - 6.f; }  // skitters along the ground
      if (s.y < -4.f) s.vy = fabsf(s.vy) * 0.3f;
      if (s.x < -6.f || s.x > W + 6.f) s.gone = true;
    }
    if (!any) { gust = -1; np = 0; memset(gmask, 0, W * H); for (int x = 0; x < W; x++) pileTop[x] = (float)H; }
  }
  float gustT() const { return gust; }
  Col lerpColLeaf(const Settled& s) const { return mul(pal(palIdx).c[s.col], s.tint); }
  Col lerpColLeaf(const Leaf& l) const { return mul(pal(palIdx).c[l.col], l.tint); }
  int palIdx = 0;
  void draw(RGB* out, const Params& p) override {
    if (!p.secondary) palIdx = p.palette;
    const Pal& P = pal(p.palette);
    for (int y = 0; y < H; y++) {
      Col c = mix(P.sky0, P.sky1, (float)y / H);
      for (int x = 0; x < W; x++) out[y * W + x] = toRGB(c);
    }
    if (p.flag)
      for (int k = 0; k < W * H; k++)
        if (gmask[k]) {
          RGB& o = out[k]; const RGB& g = ground[k]; int a = gmask[k];
          o.r = (uint8_t)((o.r * (255 - a) + g.r * a) / 255); o.g = (uint8_t)((o.g * (255 - a) + g.g * a) / 255); o.b = (uint8_t)((o.b * (255 - a) + g.b * a) / 255);
        }
    if (p.flag && gust >= 0) {
      for (int pass = 0; pass < 2; pass++)  // resting leaves first, the airborne ones on top
        for (int i = 0; i < np; i++) {
          const Settled& s = pile[i];
          if (s.gone || s.fly != (pass == 1)) continue;
          if (!s.fly) {
            Col c = mul(lerpColLeaf(s), 0.85f);
            shape(s.x, s.y, s.a, s.len, s.wid, [&](int x, int y, float cov) { blendPx(out, W, H, (x % W + W) % W, y, c, cov); });
          } else {
            float flip = fabsf(fcos(s.tum));
            Col c = mul(lerpColLeaf(s), 0.55f + 0.45f * flip);
            shape(s.x, s.y, s.a + 0.5f * fsin(s.ph) + s.tum * 0.3f, s.len, s.wid * (0.35f + 0.65f * flip),
                  [&](int x, int y, float cov) { blendPx(out, W, H, x, y, c, cov); });
          }
        }
    }
    const int n = 10 + (int)(p.amount * (MAXL - 10));
    const float windAmp = 0.4f + 1.6f * p.amount2;
    for (int i = 0; i < n; i++) {
      const Leaf& l = lv[i];
      if (l.landing) {
        const float e = ease(l.lt);
        float x = fmodf(fmodf(lerpf(l.sx, l.tx, e), (float)W) + W, (float)W);
        Col c = mul(lerpColLeaf(l), lerpf(l.sbr, 0.85f, e));
        shape(x, lerpf(l.sy, restY(l), e), lerpf(l.sa, l.ta, e), l.len, lerpf(l.swid, l.wid, e),
              [&](int px_, int py, float cov) { blendPx(out, W, H, (px_ % W + W) % W, py, c, cov); });
        continue;
      }
      float x = px(l, windAmp);
      x = fmodf(fmodf(x, (float)W) + W, (float)W);
      float a = 0.6f * fsin(l.ph) + 0.4f;               // rocks with the swing
      float flip = fabsf(fcos(l.tumble));               // tumbling: edge-on = thin
      float wid = l.wid * (0.35f + 0.65f * flip);
      Col c = mul(lerpColLeaf(l), 0.55f + 0.45f * flip);  // darker edge-on
      shape(x, l.y, a, l.len, wid, [&](int px_, int py, float cov) { blendPx(out, W, H, px_, py, c, cov); });
    }
  }
};

}  // namespace fx

FX_REGISTER(leaves, fx::effect<fx::Leaves>("leaves", "Falling leaves")
    .group("nature", 40)
    .flag(1)
    .card(R"card(tog2:'Leaf pile',cl:['Sky','Shaded leaves','Bright leaves'],amt:'Leaves',amt2:'Wind',pals:[['Autumn','#c83214','#f0be32'],['Blossom','#ffaac8','#fff5fa'],['Golden','#e6a014','#ffe678'],['Forest','#3ca032','#aad25a'],['Red maple','#dc1e14','#fa5028'],['Spring','#6ec83c','#bef078'],['Frost','#a0bedc','#f0faff'],['Purple','#963cb4','#e6a0f0']])card"));
