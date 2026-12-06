#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Lightning storm
// Dark clouds rolling over, rain streaks, and now and then a branching bolt that flickers and lights
// up the clouds. Between strikes, lightning inside the clouds: flickering glows that light them from
// within, some with a crawler (a faint branching streak running sideways through the cloud deck).
// Amount = rain, amount2 = how often lightning strikes (and flickers in the clouds).
class Storm : public Effect {
  static const int MAXR = 160, MAXP = 96, MAXF = 4, MAXC = 28;
  // in-cloud flash: glow centre / radius, age / duration, flicker seed; optional crawler points
  struct CFlash { float x, y, r, age, dur, seed; int nc; float cx[MAXC], cy[MAXC]; int8_t cp[MAXC]; bool on; };
  CFlash cf[MAXF];
  float nextCf = 1.f;
  struct Drop { float x, y, v; };
  Drop rain[MAXR];
  float bx[MAXP], by[MAXP]; int bparent[MAXP]; int nb = 0;  // bolt points (a tree: each joins its parent)
  float flash = 0, boltT = -1, nextBolt = 3.f, cloudBase = 0;
  int flickers = 0;
  struct Pal { Col sky0, sky1, cloud, bolt, rain; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{2, 3, 8}, {8, 10, 20}, {40, 46, 70}, {220, 230, 255}, {90, 110, 150}},   // night storm
        {{4, 1, 8}, {14, 6, 24}, {60, 36, 90}, {230, 200, 255}, {110, 90, 160}},   // violet
        {{6, 3, 1}, {22, 12, 6}, {80, 55, 40}, {255, 230, 190}, {150, 120, 90}},   // sodium orange
        {{1, 5, 4}, {6, 18, 14}, {36, 70, 60}, {210, 255, 230}, {90, 140, 120}},   // eerie green
        {{20, 22, 26}, {50, 54, 60}, {110, 115, 125}, {255, 255, 255}, {150, 160, 175}},   // grey day
        {{6, 1, 1}, {24, 6, 6}, {80, 30, 30}, {255, 210, 200}, {150, 90, 90}},             // red
        {{0, 2, 10}, {4, 10, 30}, {30, 50, 100}, {150, 220, 255}, {60, 120, 200}},         // electric
        {{4, 3, 1}, {20, 14, 6}, {70, 60, 40}, {255, 240, 150}, {140, 125, 90}},           // gold
    };
    return P[i % NUM_PALETTES];
  }
  void newDrop(Drop& d, bool anywhere) { d.x = rng.f() * (W + 10) - 5; d.y = anywhere ? rng.f() * H : -2.f - rng.f() * 6; d.v = H * (1.2f + rng.f() * 0.8f); }
  float cloudDens(float x, float y) const {  // same cloud field as draw(): 0 clear .. 1 thick
    float d = clampf((cloudBase + 6.f - y) / (cloudBase + 6.f), 0.f, 1.f);
    float c = fbm2(x * 0.06f + T * 0.25f, y * 0.11f - T * 0.03f, 2);
    return clampf((c - 0.38f) * 2.2f, 0.f, 1.f) * smoothstepf(0.f, 0.5f, d);
  }
  float cfLevel(const CFlash& f) const {  // flicker: a few quick pulses inside a soft envelope
    float u = f.age / f.dur;
    if (u >= 1.f) return 0.f;
    float env = smoothstepf(0.f, 0.08f, u) * (1.f - smoothstepf(0.5f, 1.f, u));
    float fl = noise1(f.age * 28.f + f.seed);
    return env * clampf((fl - 0.25f) * 1.8f, 0.f, 1.f);
  }
  void makeCloudFlash(CFlash& f) {
    f.on = true; f.age = 0; f.dur = 0.35f + rng.f() * 0.7f; f.seed = rng.f() * 100.f;
    f.x = W * (0.05f + 0.9f * rng.f()); f.y = cloudBase * (0.25f + 0.6f * rng.f());
    f.r = W * (0.10f + 0.12f * rng.f());
    f.nc = 0;
    if (rng.f() < 0.45f) {  // crawler: a random walk sideways, with a short side branch or two
      float dir = rng.f() < 0.5f ? -1.f : 1.f;
      f.cx[0] = f.x; f.cy[0] = f.y; f.cp[0] = -1; f.nc = 1;
      int cur = 0;
      const int len = 10 + (int)(rng.f() * 10);
      for (int k = 0; k < len && f.nc < MAXC - 1; k++) {
        f.cx[f.nc] = f.cx[cur] + dir * (2.f + rng.f() * 3.f);
        f.cy[f.nc] = clampf(f.cy[cur] + (rng.f() - 0.5f) * 3.f, 1.f, cloudBase);
        f.cp[f.nc] = (int8_t)cur; cur = f.nc++;
        if (rng.f() < 0.15f && f.nc < MAXC - 1) {
          f.cx[f.nc] = f.cx[cur] + dir * (1.f + rng.f() * 2.f); f.cy[f.nc] = f.cy[cur] + (rng.f() < 0.5f ? -2.5f : 2.5f);
          f.cp[f.nc] = (int8_t)cur; f.nc++;
        }
      }
    }
  }
  void makeBolt() {
    // midpoint-style random walk down from the cloud base, with a few side branches
    nb = 0;
    float x = W * (0.15f + 0.7f * rng.f()), y = cloudBase;
    bx[0] = x; by[0] = y; bparent[0] = -1; nb = 1;
    int cur = 0;
    while (by[cur] < H && nb < MAXP - 1) {
      float nx = bx[cur] + (rng.f() - 0.5f) * 6.f, ny = by[cur] + 2.f + rng.f() * 3.f;
      bx[nb] = nx; by[nb] = ny; bparent[nb] = cur; int me = nb++;
      if (rng.f() < 0.12f && nb < MAXP - 8) {  // a branch that fizzles out
        int b = me; float dir = rng.f() < 0.5f ? -1.f : 1.f;
        for (int k = 0; k < 4 + (int)(rng.f() * 5) && nb < MAXP - 1; k++) {
          bx[nb] = bx[b] + dir * (1.f + rng.f() * 3.f); by[nb] = by[b] + 1.f + rng.f() * 3.f; bparent[nb] = b; b = nb++;
        }
      }
      cur = me;
    }
  }
 public:
  void reset(int w, int h) override {
    W = w; H = h; T = 0; flash = 0; boltT = -1; nextBolt = 2.f; nb = 0; nextCf = 1.f;
    for (auto& f : cf) f.on = false;
    cloudBase = H * 0.32f;
    for (auto& d : rain) newDrop(d, true);
  }
  void step(float dt, const Params& p) override {
    T += dt;
    int n = (int)(p.amount * MAXR);
    for (int i = 0; i < n; i++) {
      Drop& d = rain[i];
      d.y += d.v * dt; d.x += d.v * 0.18f * dt;
      if (d.y > H + 2) newDrop(d, false);
    }
    flash *= expf(-dt * 9.f);
    nextBolt -= dt;
    if (nextBolt <= 0 && boltT < 0) {
      makeBolt(); boltT = 0; flickers = 1 + (int)(rng.f() * 3); flash = 1.f;
      float rate = 0.05f + 0.6f * p.amount2;  // strikes per second
      nextBolt = (0.5f + rng.f()) / rate;
    }
    // in-cloud lightning: a few times as often as strikes
    for (auto& f : cf) if (f.on && (f.age += dt) > f.dur) f.on = false;
    nextCf -= dt;
    if (nextCf <= 0) {
      for (auto& f : cf) if (!f.on) { makeCloudFlash(f); break; }
      float rate = 0.15f + 1.6f * p.amount2;
      nextCf = (0.2f + rng.f() * 1.6f) / rate;
    }
    if (boltT >= 0) {
      boltT += dt;
      if (flickers > 0 && boltT > 0.09f) { flickers--; boltT = 0.001f; flash = 0.7f + 0.3f * rng.f(); }
      if (boltT > 0.25f && flickers <= 0) boltT = -1;
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    float lv[MAXF];
    for (int k = 0; k < MAXF; k++) lv[k] = cf[k].on ? cfLevel(cf[k]) : 0.f;
    for (int y = 0; y < H; y++) {
      Col sky = mix(P.sky0, P.sky1, (float)y / H);
      for (int x = 0; x < W; x++) {
        // rolling clouds in the top part, thinning towards the base
        float d = clampf((cloudBase + 6.f - y) / (cloudBase + 6.f), 0.f, 1.f);
        float c = fbm2(x * 0.06f + T * 0.25f, y * 0.11f - T * 0.03f, 2);
        float dens = clampf((c - 0.38f) * 2.2f, 0.f, 1.f) * smoothstepf(0.f, 0.5f, d);
        Col cc = mul(P.cloud, 0.35f + 0.65f * c);
        Col col = mix(sky, cc, dens);
        // lightning lights the clouds from inside (strongest near the bolt) and the whole sky a little
        float near = nb ? expf(-fabsf(x - bx[0]) / (W * 0.25f)) : 0.f;
        col = add(col, mul(P.bolt, flash * (0.10f + 0.55f * dens * (0.4f + 0.6f * near))));
        // in-cloud flashes: light scattered inside the cloud, barely any on the clear sky
        if (y < cloudBase + 10.f) {
          float glow = 0.f;
          for (int k = 0; k < MAXF; k++) {
            if (lv[k] <= 0.f) continue;
            float dx = (x - cf[k].x) / cf[k].r, dy = (y - cf[k].y) / (cf[k].r * 0.6f), q = 1.f - (dx * dx + dy * dy);
            if (q > 0.f) glow += lv[k] * q * q;
          }
          if (glow > 0.f) col = add(col, mul(P.bolt, glow * (0.04f + 0.6f * dens) * (0.5f + 0.5f * c)));
        }
        out[y * W + x] = toRGB(col);
      }
    }
    int n = (int)(p.amount * MAXR);
    for (int i = 0; i < n; i++) {
      const Drop& d = rain[i];
      softLine(out, W, H, d.x, d.y, d.x - 0.7f, d.y - 3.5f, mul(P.rain, 0.6f + flash), 0.55f);
    }
    // crawlers glow through the cloud: brightest where it is thin, hidden where it is thick
    for (int k = 0; k < MAXF; k++) {
      const CFlash& f = cf[k];
      if (lv[k] <= 0.05f || f.nc < 2) continue;
      for (int i = 1; i < f.nc; i++) {
        int j = f.cp[i];
        float d = cloudDens((f.cx[i] + f.cx[j]) * 0.5f, (f.cy[i] + f.cy[j]) * 0.5f);
        softLine(out, W, H, f.cx[j], f.cy[j], f.cx[i], f.cy[i], P.bolt, lv[k] * (0.25f + 0.7f * (1.f - d)));
      }
    }
    if (boltT >= 0 && nb > 1) {
      for (int i = 1; i < nb; i++) {
        int j = bparent[i];
        softLine(out, W, H, bx[j], by[j], bx[i], by[i], P.bolt, 1.6f);
        softLine(out, W, H, bx[j] + 1, by[j], bx[i] + 1, by[i], P.bolt, 0.25f);  // glow
        softLine(out, W, H, bx[j] - 1, by[j], bx[i] - 1, by[i], P.bolt, 0.25f);
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(storm, fx::effect<fx::Storm>("storm", "Thunderstorm")
    .group("sky", 90)
    .psram()
    .card(R"card(cl:['Sky','Clouds and rain','Lightning'],amt:'Rain',amt2:'Lightning',pals:[['Night','#282e46','#dce6ff'],['Violet','#3c245a','#e6c8ff'],['Sodium','#503728','#ffe6be'],['Eerie','#24463c','#d2ffe6'],['Grey day','#6e737d','#ffffff'],['Red','#501e1e','#ffd2c8'],['Electric','#1e3264','#96dcff'],['Gold','#463c28','#fff096']])card"));
