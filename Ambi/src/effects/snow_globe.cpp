#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Snow globe
// A little cabin and pines in a glass globe. Shake the panel (or let it shake itself now and then)
// and the snow swirls up, then drifts down and settles on the ground, the roof and the trees.
// Amount = snow, amount2 = how often it shakes itself, flag unused.
class SnowGlobe : public Effect {
  static const int MAXF = 520;
  struct Fl { float x, y, vx, vy, sz, tw; bool rest; };
  Fl* fl = nullptr;
  int n = 0;
  float gcx = 0, gcy = 0, R = 20, baseH = 8, swirl = 0, swirlDir = 1, autoT = 0, lpx = 0, lpy = 1;
  bool lpInit = false;
  // the scene (relative to the globe): cabin and two pines
  float hx = 0, hw = 0, wallTop = 0, roofH = 0, t1x = 0, t1h = 0, t1w = 0, t2x = 0, t2h = 0, t2w = 0;
  struct Pal { Col out, water, snow, base, rim, roof, wall, tree, window; bool glitter; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{2, 3, 8}, {10, 22, 48}, {235, 240, 255}, {90, 50, 25}, {200, 160, 80}, {140, 30, 25}, {120, 80, 50}, {20, 70, 40}, {255, 200, 90}, false},     // classic night
        {{3, 1, 6}, {30, 12, 40}, {255, 210, 110}, {150, 110, 40}, {255, 220, 120}, {100, 20, 50}, {90, 60, 70}, {30, 60, 50}, {255, 230, 150}, true},  // gold glitter
        {{6, 2, 6}, {50, 20, 50}, {255, 225, 240}, {110, 60, 90}, {230, 180, 210}, {200, 70, 120}, {170, 120, 140}, {60, 100, 90}, {255, 220, 160}, false},  // rose
        {{1, 4, 8}, {16, 50, 70}, {230, 250, 255}, {120, 130, 145}, {210, 225, 240}, {60, 90, 130}, {150, 160, 175}, {30, 80, 80}, {255, 240, 200}, false},  // frost
        {{2, 2, 6}, {14, 20, 40}, {230, 235, 255}, {100, 100, 110}, {220, 225, 235}, {60, 70, 100}, {150, 150, 160}, {30, 70, 60}, {255, 240, 200}, true},     // silver glitter
        {{2, 4, 2}, {14, 34, 24}, {240, 245, 240}, {70, 45, 25}, {160, 120, 70}, {90, 40, 20}, {140, 100, 60}, {30, 90, 40}, {255, 190, 80}, false},          // woodland
        {{6, 2, 6}, {40, 10, 40}, {255, 180, 220}, {120, 50, 90}, {240, 170, 210}, {180, 40, 100}, {200, 140, 170}, {50, 100, 80}, {255, 220, 170}, true},    // pink glitter
        {{1, 1, 6}, {6, 10, 30}, {200, 215, 255}, {40, 40, 70}, {120, 130, 180}, {50, 40, 90}, {70, 70, 110}, {20, 50, 50}, {255, 210, 110}, false},          // midnight
    };
    return P[i % NUM_PALETTES];
  }
  float groundY(float x) const { float d = (x - gcx) / R; return gcy + R * (0.42f + 0.05f * fsin(d * 5.f + 1.f)); }
  float treeTop(float x, float tx, float th, float tw, float base) const {
    float d = fabsf(x - tx);
    if (d > tw) return 1e9f;
    return base - th + th * d / tw;
  }
  // top of anything solid at x: ground, roof, trees
  float surface(float x) const {
    float s = groundY(x);
    float d = fabsf(x - hx);
    if (d < hw * 0.62f) s = fminf(s, wallTop - roofH * (1.f - d / (hw * 0.62f)));
    s = fminf(s, treeTop(x, t1x, t1h, t1w, groundY(t1x)));
    s = fminf(s, treeTop(x, t2x, t2h, t2w, groundY(t2x)));
    return s;
  }
  void shake(float k, float dirx, float diry) {
    swirl = fminf(1.6f, swirl + k);
    swirlDir = (rng.next() & 1) ? 1.f : -1.f;
    autoT = 0;
    for (int i = 0; i < n; i++) {
      Fl& f = fl[i];
      if (f.rest) { f.rest = false; f.vy -= R * (0.6f + rng.f()) * k; f.vx += (rng.f() - 0.5f) * R * k; }
      f.vx += dirx * R * 2.f * k; f.vy += diry * R * 2.f * k;
    }
  }
 public:
  ~SnowGlobe() { free(fl); }
  void release() override { free(fl); fl = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; lpInit = false;
    R = fminf(w * 0.46f, h * (w > h ? 0.40f : 0.34f));
    baseH = fmaxf(7.f, R * 0.34f);
    float group = 2.f * R + baseH * 0.75f;
    gcy = (h - group) * 0.5f + R; gcx = w * 0.5f;
    hx = gcx - R * 0.18f; hw = R * 0.40f; wallTop = groundY(hx) - R * 0.22f; roofH = R * 0.2f;
    t1x = gcx + R * 0.38f; t1h = R * 0.58f; t1w = R * 0.17f;
    t2x = gcx - R * 0.6f; t2h = R * 0.36f; t2w = R * 0.12f;
    if (!fl) fl = (Fl*)malloc(sizeof(Fl) * MAXF);
    if (!fl) return;
    for (int i = 0; i < MAXF; i++) {
      Fl& f = fl[i];
      float a = rng.f() * 6.2832f, r = sqrtf(rng.f()) * (R - 2.f);
      f = {gcx + cosf(a) * r, gcy + sinf(a) * r, 0, 0, 0.45f + 0.45f * rng.f(), rng.f() * 6.28f, false};
    }
    n = 0; swirl = 1.f; autoT = 0;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!fl) return;
    n = 60 + (int)(p.amount * (MAXF - 60));
    // shaking: the difference between the raw and the smoothed "down"
    float gx = 0.f, gy = 1.f;
    if (p.imu) {
      if (!lpInit) { lpx = p.gx; lpy = p.gy; lpInit = true; }
      float k = fminf(1.f, dt * 8.f);
      lpx += (p.gx - lpx) * k; lpy += (p.gy - lpy) * k;
      float jx = p.gx - lpx, jy = p.gy - lpy, j = sqrtf(jx * jx + jy * jy);
      if (j > 0.25f) shake(fminf(0.6f, j * 0.8f) * fminf(1.f, dt * 30.f), -jx, -jy);
      float l = sqrtf(lpx * lpx + lpy * lpy);
      if (l > 0.5f) { gx = lpx / l; gy = lpy / l; }
    }
    static const float EVERY[4] = {1e9f, 120.f, 60.f, 30.f};  // real seconds, whatever the speed
    autoT += p.realDt;
    if (autoT > EVERY[optIndex(p.amount2, 4)] && swirl < 0.05f) shake(1.f, 0.f, 0.f);
    swirl *= expf(-dt / 3.f);
    const float fall = R * 0.035f, R2 = (R - 1.5f) * (R - 1.5f);  // flakes sink slowly
    for (int i = 0; i < n; i++) {
      Fl& f = fl[i];
      if (f.rest) continue;
      float dx = f.x - gcx, dy = f.y - gcy;
      // swirling water: a turning flow round the centre plus some turbulence
      // (the turbulence is the curl of a noise field, so it stirs without bunching the snow up)
      const float e = 0.6f, ks = 3.f / R;
      float n0 = noise2(f.x * ks + T * 0.3f, (f.y + e) * ks), n1 = noise2(f.x * ks + T * 0.3f, (f.y - e) * ks);
      float n2 = noise2((f.x + e) * ks + T * 0.3f, f.y * ks), n3 = noise2((f.x - e) * ks + T * 0.3f, f.y * ks);
      float tk = fmaxf(swirl, 0.12f) * R * R * 0.12f / (2.f * e);  // the water never quite stills
      float tu = -dy * swirl * swirlDir * 1.2f + (n0 - n1) * tk;
      float tv = dx * swirl * swirlDir * 1.2f - (n2 - n3) * tk;
      float fs = fall * (0.3f + 1.1f * f.sz);  // big flakes sink faster
      // each flake drifts its own way: side to side and now and then held up or pushed down
      const float wx = (noise1(T * 0.35f + f.tw * 9.f) - 0.5f) * R * 0.16f;
      const float wy = (noise1(T * 0.3f + f.tw * 13.f + 50.f) - 0.5f) * R * 0.09f;
      tu += gx * fs + wx - gy * wy * 0.3f; tv += gy * fs + wy + gx * wx * 0.3f;
      float k = fminf(1.f, dt * 2.5f);
      f.vx += (tu - f.vx) * k; f.vy += (tv - f.vy) * k;
      f.x += f.vx * dt; f.y += f.vy * dt;
      dx = f.x - gcx; dy = f.y - gcy;
      float d2 = dx * dx + dy * dy;
      if (d2 > R2) {  // the glass
        float d = sqrtf(d2), nx = dx / d, ny = dy / d;
        f.x = gcx + nx * (R - 1.5f); f.y = gcy + ny * (R - 1.5f);
        float vn = f.vx * nx + f.vy * ny;
        if (vn > 0) { f.vx -= vn * nx; f.vy -= vn * ny; }
      }
      float s = surface(f.x);
      if (f.y >= s - 0.3f) {
        f.y = s - 0.3f;
        float slope = surface(f.x + 0.5f) - surface(f.x - 0.5f);
        if (fabsf(slope) > 0.9f) f.x += (slope > 0 ? 0.6f : -0.6f);  // too steep to stay: slides off
        else if (swirl < 0.25f) { f.rest = true; f.vx = f.vy = 0; }
        else if (f.vy > 0) f.vy = -f.vy * 0.3f;
      }
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    // outside, the water inside the globe, and the snowy ground
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        float dx = x + 0.5f - gcx, dy = y + 0.5f - gcy, d = sqrtf(dx * dx + dy * dy);
        Col c = P.out;
        float in = clampf(R - d + 0.5f, 0.f, 1.f);
        if (in > 0.f) {
          Col w = mul(P.water, 1.15f - 0.4f * (dy / R + 1.f) * 0.5f);
          float gy = groundY(x + 0.5f);
          if (y + 0.5f > gy) w = mix(w, mul(P.snow, 0.75f - 0.25f * clampf((y + 0.5f - gy) / (R * 0.5f), 0.f, 1.f)), clampf(y + 0.5f - gy, 0.f, 1.f));
          c = mix(c, w, in);
        }
        out[y * W + x] = toRGB(c);
      }
    // pines
    auto pine = [&](float tx, float th, float tw) {
      float b = groundY(tx);
      for (int k = 0; k < 3; k++) {
        float y1 = b - th * (0.15f + 0.28f * k), w = tw * (1.f - 0.25f * k);
        float xs[3] = {tx - w, tx + w, tx}, ys[3] = {y1 + th * 0.12f, y1 + th * 0.12f, y1 - th * 0.42f};
        fillConvex(out, W, H, xs, ys, 3, mul(P.tree, 1.f - 0.12f * k), 1.f);
      }
      float xs[4] = {tx - 0.6f, tx + 0.6f, tx + 0.6f, tx - 0.6f}, ys[4] = {b - th * 0.2f, b - th * 0.2f, b + 0.5f, b + 0.5f};
      fillConvex(out, W, H, xs, ys, 4, mul(P.wall, 0.6f), 1.f);
    };
    pine(t2x, t2h, t2w);
    // cabin: walls, roof, a lit window
    {
      float gb = groundY(hx) + 0.8f, x0 = hx - hw * 0.5f, x1 = hx + hw * 0.5f;
      float wx[4] = {x0, x1, x1, x0}, wy[4] = {wallTop, wallTop, gb, gb};
      fillConvex(out, W, H, wx, wy, 4, P.wall, 1.f);
      float rx[3] = {hx - hw * 0.62f, hx + hw * 0.62f, hx}, ry[3] = {wallTop + 0.3f, wallTop + 0.3f, wallTop - roofH};
      fillConvex(out, W, H, rx, ry, 3, P.roof, 1.f);
      float ws = fmaxf(1.2f, hw * 0.22f), wcx = hx + hw * 0.18f, wcy = wallTop + (gb - wallTop) * 0.42f;
      float flick = 0.85f + 0.15f * noise1(T * 3.f);
      float qx[4] = {wcx - ws, wcx + ws, wcx + ws, wcx - ws}, qy[4] = {wcy - ws, wcy - ws, wcy + ws, wcy + ws};
      fillConvex(out, W, H, qx, qy, 4, mul(P.window, flick), 1.f);
      dot(out, W, H, wcx, wcy, ws * 2.5f, P.window, 0.12f * flick, true);
      float dx0 = hx - hw * 0.3f, dw = fmaxf(0.8f, hw * 0.13f);
      float ex[4] = {dx0 - dw, dx0 + dw, dx0 + dw, dx0 - dw}, ey[4] = {gb - (gb - wallTop) * 0.62f, gb - (gb - wallTop) * 0.62f, gb, gb};
      fillConvex(out, W, H, ex, ey, 4, mul(P.roof, 0.55f), 1.f);
    }
    pine(t1x, t1h, t1w);
    // snow
    if (fl)
      for (int i = 0; i < n; i++) {
        const Fl& f = fl[i];
        float a = 0.9f;
        Col c = P.snow;
        if (P.glitter) { float tw = 0.5f + 0.5f * fsin(T * 7.f + f.tw * 5.f); a = 0.45f + 0.55f * tw; c = mix(P.snow, Col{255, 255, 235}, tw * tw); }
        dot(out, W, H, f.x, f.y, f.sz, c, a, false);
      }
    // base under the globe
    {
      float top = gcy + R * 0.86f, bot = fminf(gcy + R + baseH * 0.75f, H - 0.5f);
      float bw0 = R * 0.62f, bw1 = R * 0.85f;
      float xs[4] = {gcx - bw0, gcx + bw0, gcx + bw1, gcx - bw1}, ys[4] = {top, top, bot, bot};
      fillConvex(out, W, H, xs, ys, 4, P.base, 1.f);
      for (int x = (int)(gcx - bw1); x <= (int)(gcx + bw1); x++) {  // shading and a rim
        float t = (x + 0.5f - gcx) / bw1;
        for (int y = (int)top; y < (int)bot; y++) {
          float wy = (y + 0.5f - top) / (bot - top), half = lerpf(bw0, bw1, wy);
          if (fabsf(x + 0.5f - gcx) > half) continue;
          blendPx(out, W, H, x, y, mul(P.base, 1.25f - 0.6f * fabsf(t) - 0.2f * wy), 1.f);
        }
      }
      blendLine(out, W, H, gcx - bw0, top + 0.5f, gcx + bw0, top + 0.5f, P.rim, 0.8f);
      blendLine(out, W, H, gcx - bw1, bot - 1.f, gcx + bw1, bot - 1.f, mul(P.rim, 0.7f), 0.6f);
    }
    // glass: a faint rim and a highlight
    for (int k = 0; k < 160; k++) {
      float a = k * 6.2832f / 160.f, ca = cosf(a), sa = sinf(a);
      if (gcy + sa * R > gcy + R * 0.86f) continue;
      dot(out, W, H, gcx + ca * (R - 0.3f), gcy + sa * (R - 0.3f), 0.5f, P.rim, 0.25f, false);
      float hl = clampf(cosf(a + 2.3f) * 1.6f - 0.6f, 0.f, 1.f);
      if (hl > 0) dot(out, W, H, gcx + ca * R * 0.8f, gcy + sa * R * 0.8f, 0.7f, {255, 255, 255}, 0.18f * hl, true);
    }
  }
};

}  // namespace fx

FX_REGISTER(snowglobe, fx::effect<fx::SnowGlobe>("snowglobe", "Snow globe")
    .group("nature", 20)
    .amount(60)
    .amount2(67)
    .card(R"card(cl:['Outside','Water','Snow'],amt:'Snow',amt2:'Shakes itself',amt2Opts:['Only when shaken','Every 2 min','Every minute','Every 30 s'],pals:[['Night','#0a1630','#ebf0ff'],['Gold glitter','#1e0c28','#ffd26e'],['Rose','#321432','#ffe1f0'],['Frost','#103246','#e6faff'],['Silver glitter','#0e1428','#ebf0ff'],['Woodland','#0e2218','#a07846'],['Pink glitter','#280a28','#ffb4dc'],['Midnight','#060a1e','#c8d7ff']])card"));
