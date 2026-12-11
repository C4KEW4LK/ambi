#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Campfire
// A campfire at night on a hillside: flames rising from crossed logs, smoke drifting up lit orange from
// below, embers swirling up and fading, the ground glowing round the fire, stars twinkling overhead, a
// comet with a long tail and now and then a shooting star. Amount = fire size, amount2 = embers,
// flag = comet, flag2 = shooting stars.
class Campfire : public Effect {
  float* heat = nullptr;  // W x (H + 3): the flames, 0..1+
  float* hill = nullptr;  // per column: top of the ground
  float simT = 0;
  struct Ember { float x, y, vx, vy, life; };
  struct Puff { float x, y, r, age; };
  struct Star { int16_t x, y; float b, ph; };
  static const int NEMBER = 90, NPUFF = 40, NSTAR = 110;
  Ember em[NEMBER];
  Puff pf[NPUFF];
  Star st[NSTAR];
  int nst = 0;
  float cometX = 0, cometY = 0;
  float shoot[5] = {0, 0, 0, 0, -1};  // x, y, vx, vy, age (< 0: none)
  float flick = 1, wind = 0;
  float fx0 = 0, base = 0;  // fire centre, top of the logs

  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][5] = {
        {{0, 0, 0}, {110, 10, 0}, {240, 70, 0}, {255, 170, 30}, {255, 245, 190}},    // wood fire
        {{0, 0, 0}, {140, 20, 0}, {255, 110, 0}, {255, 210, 60}, {255, 255, 230}},   // bonfire
        {{0, 0, 0}, {0, 20, 110}, {20, 90, 255}, {90, 200, 255}, {230, 250, 255}},   // blue flame
        {{0, 0, 0}, {0, 70, 10}, {20, 200, 40}, {150, 255, 90}, {240, 255, 220}},    // green (copper)
        {{0, 0, 0}, {60, 0, 90}, {170, 40, 230}, {255, 120, 255}, {255, 230, 255}},  // purple
        {{0, 0, 0}, {90, 0, 0}, {200, 20, 0}, {255, 70, 10}, {255, 170, 90}},        // red embers
        {{0, 0, 0}, {120, 40, 10}, {255, 160, 80}, {255, 235, 200}, {255, 255, 255}}, // white hot
        {{0, 0, 0}, {100, 50, 0}, {230, 150, 0}, {255, 220, 60}, {255, 250, 200}},   // gold
    };
    return P[i % NUM_PALETTES];
  }
  void stepFire(const Params& p) {
    const float k = H / 64.f, fw = (11.f + 9.f * p.amount) * k;
    const int top = H + 3;
    const int xa = (int)fmaxf(1.f, fx0 - fw * 2.5f), xb = (int)fminf(W - 2.f, fx0 + fw * 2.5f);
    const int b = (int)base;
    for (int x = xa; x <= xb; x++) {
      const float d = (x - fx0) / fw;
      const float src = fmaxf(0.f, 1.f - d * d) * (0.75f + 0.5f * rng.f()) * (0.85f + 0.15f * fsin(simT * 7.f + x));
      if (b + 1 < top) heat[(b + 1) * W + x] = src * 1.25f;
      if (b + 2 < top) heat[(b + 2) * W + x] = src * 1.25f;
    }
    const float cool0 = (0.025f - 0.01f * p.amount) / k, coolR = 0.04f / k, coolX = 0.0025f / (k * k);
    for (int y = 0; y <= b && y + 2 < top; y++)
      for (int x = xa; x <= xb; x++) {
        const float r = rng.f();
        int xs = x + (r < 0.18f + wind * 0.2f ? 1 : 0) - (r > 0.82f + wind * 0.2f ? 1 : 0);
        xs = xs < 1 ? 1 : xs > W - 2 ? W - 2 : xs;
        const float a = heat[(y + 1) * W + xs - 1] + heat[(y + 1) * W + xs] * 2 + heat[(y + 1) * W + xs + 1] + heat[(y + 2) * W + xs] * 2;
        const float cool = cool0 + coolR * rng.f() + coolX * fabsf(x - fx0);
        heat[y * W + x] = fmaxf(0.f, a * (1.f / 6.f) - cool);
      }
  }

 public:
  ~Campfire() { release(); }
  void release() override { free(heat); free(hill); heat = hill = nullptr; }
  void reset(int w, int h) override {
    release();
    W = w; H = h; T = 0; simT = 0;
    heat = (float*)FX_FAST_CALLOC(W * (H + 3), sizeof(float));
    hill = (float*)malloc(sizeof(float) * W);
    if (!heat || !hill) return;
    const float k = H / 64.f, off = rng.f() * 100.f;
    fx0 = W * 0.5f; base = H - 9.f * k;
    for (int x = 0; x < W; x++) {
      float hh = H - 6.f * k - 4.f * k * fbm2(x / (20.f * k) + off, 3.3f, 3);
      const float l = x / (float)W;
      if (l < 0.25f) hh -= 10.f * k * sqrtf(fmaxf(0.f, 1.f - fabsf(l - 0.1f) / 0.15f));  // a knoll at each side
      if (l > 0.72f) hh -= 13.f * k * powf(fmaxf(0.f, 1.f - fabsf(l - 0.88f) / 0.16f), 0.6f);
      hill[x] = hh;
    }
    nst = (int)fminf(NSTAR, W * H / 110);
    for (int i = 0; i < nst; i++) st[i] = {(int16_t)(rng.f() * W), (int16_t)(rng.f() * H * 0.7f), 0.2f + 0.8f * rng.f(), rng.f() * 6.28f};
    for (Ember& e : em) e.life = 0;
    for (Puff& q : pf) q.age = 1e9f;
    cometX = W * (0.1f + 0.3f * rng.f()); cometY = H * (0.1f + 0.1f * rng.f());
    shoot[4] = -1;
  }
  void step(float dt, const Params& p) override {
    if (!heat || !hill) return;
    T += dt;
    wind = 0.3f * fsin(T * 0.7f);
    flick = 0.85f + 0.15f * fsin(T * 9.f) * fsin(T * 5.3f);
    simT += dt;
    static const float RATE = 1.f / 30.f;
    for (int n = 0; n < 3 && simT >= RATE; n++) { simT -= RATE; stepFire(p); }
    if (simT > RATE) simT = 0;
    const float k = H / 64.f, fw = (11.f + 9.f * p.amount) * k;
    // embers
    const float want = (5.f + 40.f * p.amount2) * dt;
    for (int n = 0; n < NEMBER && rng.f() < want; n++)
      for (Ember& e : em)
        if (e.life <= 0) { e = {fx0 + (rng.f() * 2 - 1) * fw * 0.6f, base - rng.f() * 6 * k, (rng.f() - 0.5f) * 0.6f, -(0.4f + 0.5f * rng.f()) * k, 1.f}; break; }
    for (Ember& e : em) {
      if (e.life <= 0) continue;
      const float s = dt * 25.f;
      e.x += (e.vx + 0.25f * fsin(T * 3.f + e.y * 0.3f) + wind * 0.3f) * s; e.y += e.vy * s;
      e.vy *= 1.f - 0.01f * s; e.life -= (0.008f + 0.017f * rng.f()) * s;
      if (e.y < -2) e.life = 0;
    }
    // smoke
    if (rng.f() < dt * 12.f)
      for (Puff& q : pf)
        if (q.age > 140) { q = {fx0 + (rng.f() * 2 - 1) * 3 * k, base - (12.f + 10.f * p.amount) * k, (2.f + rng.f()) * k, 0}; break; }
    for (Puff& q : pf) {
      if (q.age > 140) continue;
      const float s = dt * 25.f;
      q.x += (0.15f + wind * 0.4f + 0.15f * fsin(q.y * 0.2f + T)) * s * k; q.y -= 0.35f * s * k; q.r += 0.06f * s * k; q.age += s;
      if (q.y < -q.r) q.age = 1e9f;
    }
    // sky
    cometX += dt * 0.25f * k;
    if (cometX > W + 30 * k) cometX = -5;
    if (p.flag2) {
      if (shoot[4] < 0 && rng.f() < dt * 0.4f) {
        const float dir = rng.f() < 0.5f ? -1.f : 1.f;
        shoot[0] = W * (0.15f + 0.7f * rng.f()); shoot[1] = H * (0.03f + 0.25f * rng.f());
        shoot[2] = dir * 55.f * k; shoot[3] = 22.f * k; shoot[4] = 0;
      }
      if (shoot[4] >= 0) {
        shoot[0] += shoot[2] * dt; shoot[1] += shoot[3] * dt; shoot[4] += dt;
        if (shoot[4] > 0.6f) shoot[4] = -1;
      }
    } else shoot[4] = -1;
  }
  void draw(RGB* out, const Params& p) override {
    if (!heat || !hill) return;
    const float k = H / 64.f;
    for (int y = 0; y < H; y++) {
      const Col c = mix({3, 4, 18}, {22, 14, 40}, (float)y / H);
      for (int x = 0; x < W; x++) out[y * W + x] = toRGB(c);
    }
    for (int i = 0; i < nst; i++) {
      const Star& s = st[i];
      addPx(out, W, H, s.x, s.y, {200, 200, 220}, s.b * (0.6f + 0.4f * fsin(T * 2.f + s.ph)));
    }
    if (p.flag) {  // the comet: a bright head, a long fading tail pointing away from the sun (up and left)
      const int n = (int)(30 * k);
      for (int i = 0; i < n; i++) {
        const float f = (float)i / n, a = powf(1.f - f, 1.5f) * 0.5f;
        const float x = cometX - i * 0.9f, y = cometY - i * 0.35f;
        splat4(out, W, H, x, y, {140, 190, 255}, a);
        splat4(out, W, H, x - 0.3f, y - 0.6f - f * 2.f, {140, 190, 255}, a * 0.5f);
      }
      splat4(out, W, H, cometX + 0.5f, cometY + 0.5f, {230, 240, 255}, 1.f);
    }
    if (shoot[4] >= 0) {
      const float fade = 1.f - shoot[4] / 0.6f;
      for (int i = 0; i < 10; i++) {
        const float f = i / 10.f;
        splat4(out, W, H, shoot[0] - shoot[2] * f * 0.08f, shoot[1] - shoot[3] * f * 0.08f, {255, 245, 220}, (1.f - f) * fade);
      }
    }
    // smoke, lit orange from below near the fire
    for (const Puff& q : pf) {
      if (q.age > 140) continue;
      const float a0 = 0.16f * fminf(1.f, q.age / 10.f) * (1.f - q.age / 140.f);
      const float lit = fmaxf(0.f, 1.f - (base - q.y) / (40.f * k));
      const Col sc = mix({70, 70, 80}, {190, 110, 60}, lit * flick);
      const float ir = 1.f / q.r;
      for (int y = (int)(q.y - q.r); y <= (int)(q.y + q.r) + 1; y++)
        for (int x = (int)(q.x - q.r); x <= (int)(q.x + q.r) + 1; x++) {
          const float dx = (x + 0.5f - q.x) * ir, dy = (y + 0.5f - q.y) * ir, d2 = dx * dx + dy * dy;
          if (d2 < 1.f) blendPx(out, W, H, x, y, sc, a0 * (1.f - d2));
        }
    }
    // the ground, glowing round the fire
    const float glowR = 55.f * k * (0.8f + 0.4f * p.amount);
    for (int x = 0; x < W; x++)
      for (int y = (int)hill[x]; y < H; y++) {
        if (y < 0) continue;
        const float dx = x - fx0, dy = (y - base) * 2.2f, d = sqrtf(dx * dx + dy * dy);
        float g = fmaxf(0.f, 1.f - d / glowR); g = g * g * flick;
        const float e = clampf(hill[x] + 1.f - y, 0.f, 1.f);  // soft top edge
        const RGB o = out[y * W + x];
        const Col gc = {6 + 150 * g, 5 + 60 * g, 8 + 15 * g};
        out[y * W + x] = toRGB(mix(gc, {(float)o.r, (float)o.g, (float)o.b}, e));
      }
    // crossed logs, their middles glowing
    const float lw = 14.f * k;
    for (int y = (int)(base - 1); y < H - 2; y++)
      for (int x = (int)(fx0 - lw); x <= (int)(fx0 + lw); x++) {
        const float u = (x + 0.5f - fx0) / lw, v = (y + 0.5f - (base + 2.f * k)) / k;
        const float d1 = fabsf(v - u * 2.5f), d2 = fabsf(v + u * 2.5f), d = fminf(d1, d2);
        if (d > 2.f) continue;
        const float glow = (1.f - fabsf(u)) * (1.f - fabsf(u)) * flick;
        const float bark = 0.8f + 0.2f * hash2f(x, y, 7);
        blendPx(out, W, H, x, y, {(70 + 200 * glow) * bark, (38 + 70 * glow) * bark, (20 + 5 * glow) * bark}, clampf(1.6f - d + 0.5f, 0.f, 1.f));
      }
    // the flames, added on top
    const Col* P = pal(p.palette);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        const float hv = heat[y * W + x];
        if (hv > 0.02f) addPx(out, W, H, x, y, gradient(P, 5, hv), 1.f);
      }
    for (const Ember& e : em) {
      if (e.life <= 0) continue;
      const Col c = gradient(P, 5, 0.55f + 0.4f * e.life);
      splat4(out, W, H, e.x, e.y, c, e.life);
    }
  }
};

}  // namespace fx

FX_REGISTER(campfire, fx::effect<fx::Campfire>("campfire", "Campfire")
    .group("glow", 25)
    .amount(50)
    .amount2(50)
    .flag(1)
    .flag2(1)
    .card(R"card(tog2:'Comet',tog3:'Shooting stars',cl:['Dark','Flame','Hot'],amt:'Fire size',amt2:'Embers',pals:[['Wood fire','#f04600','#ffaa1e'],['Bonfire','#ff6e00','#ffd23c'],['Blue flame','#145aff','#5ac8ff'],['Green flame','#14c828','#96ff5a'],['Purple','#aa28e6','#ff78ff'],['Red embers','#c81400','#ff460a'],['White hot','#ffa050','#ffebc8'],['Gold','#e69600','#ffdc3c']])card"));
