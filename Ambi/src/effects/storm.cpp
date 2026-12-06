#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Lightning storm
// Dark clouds rolling over, rain streaks, and now and then a branching bolt that flickers and lights
// up the clouds. Between strikes, lightning inside the clouds: flickering glows that light them from
// within, some with a crawler (a faint branching streak running sideways through the cloud deck).
// Amount = rain, amount2 = how often lightning strikes (and flickers in the clouds). amount3 = extra
// brightness (off, or how and how long): as a bolt strikes, the panel lights its main trunk (the bolt
// drawn straighter) several times brighter for a moment, while the storm is drawn as usual.
class Storm : public Effect {
  static const int MAXR = 160, MAXP = 96, MAXF = 4, MAXC = 28;
  // in-cloud flash: glow centre / radius, age / duration, flicker seed; optional crawler points
  struct CFlash { float x, y, r, age, dur, seed; int nc; float cx[MAXC], cy[MAXC]; int8_t cp[MAXC]; bool on; };
  CFlash cf[MAXF];
  float nextCf = 1.f;
  struct Drop { float x, y, v; };
  Drop rain[MAXR];
  float bx[MAXP], by[MAXP]; int bparent[MAXP]; bool btrunk[MAXP]; int nb = 0;  // bolt points (a tree: each joins its parent)
  float flash = 0, boltT = -1, nextBolt = 3.f, cloudBase = 0;
  // the clouds are a noise pattern sliding sideways: kept as a texture of columns (a ring), so only the
  // column sliding in is worked out each frame, not the whole cloud deck
  float* tex = nullptr;
  int texW = 0, texH = 0, texLo = 1, texHi = 0;  // world columns texLo..texHi are in the ring
  static constexpr float CLOUD_FX = 0.06f, CLOUD_FY = 0.11f, CLOUD_SPEED = 0.25f;
  int flickers = 0;
  // the rain further off: a faint sheet behind the drops, slanted as they are and falling a little slower,
  // made of a tiling texture of streaks and a softer one of blotches (denser and thinner patches)
  static const int SHW = 64, SHH = 64, MOT = 32;
  uint8_t sheet[SHW * SHH], mottle[MOT * MOT];
  float sheetS = 0.f;  // how far the sheet has fallen (texture rows, wrapped)
  void makeSheet() {
    static float acc[SHW * SHH];
    for (auto& a : acc) a = 0.f;
    for (int i = 0; i < 260; i++) {  // streaks, wrapping round the edges so the texture tiles
      const int x0 = (int)(rng.f() * SHW), y0 = (int)(rng.f() * SHH), len = 6 + (int)(rng.f() * 18);
      const float b = 0.3f + 0.7f * rng.f();
      for (int k = 0; k < len; k++) {
        const float v = b * sinf(3.14159f * (k + 0.5f) / len);
        const int y = (y0 + k) % SHH;
        acc[y * SHW + x0] += v;
        acc[y * SHW + (x0 + 1) % SHW] += 0.3f * v;
        acc[y * SHW + (x0 + SHW - 1) % SHW] += 0.3f * v;
      }
    }
    float mx = 0.f;
    for (float a : acc) mx = fmaxf(mx, a);
    for (int i = 0; i < SHW * SHH; i++) sheet[i] = (uint8_t)(255.f * fminf(1.f, acc[i] / (mx * 0.6f)));
    float g[4][4];  // blotches: smooth noise on a 4 x 4 grid, wrapping
    for (auto& r : g) for (auto& v : r) v = rng.f();
    for (int y = 0; y < MOT; y++)
      for (int x = 0; x < MOT; x++) {
        const float fx = x * 4.f / MOT, fy = y * 4.f / MOT;
        const int ix = (int)fx, iy = (int)fy;
        const float tx = smoothstepf(0.f, 1.f, fx - ix), ty = smoothstepf(0.f, 1.f, fy - iy);
        const float a = lerpf(g[iy][ix], g[iy][(ix + 1) % 4], tx), b = lerpf(g[(iy + 1) % 4][ix], g[(iy + 1) % 4][(ix + 1) % 4], tx);
        mottle[y * MOT + x] = (uint8_t)(255.f * (0.15f + 0.85f * lerpf(a, b, ty)));
      }
  }
  int boostLeft = 0;  // extra brightness: frames left of the bolt's flash (the strike's first; the panel times the rest)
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
    float c = fbm2(x * CLOUD_FX + T * CLOUD_SPEED, y * CLOUD_FY, 2);
    return clampf((c - 0.38f) * 2.2f, 0.f, 1.f) * smoothstepf(0.f, 0.5f, d);
  }
  // make sure world columns u0..u0+W are in the ring (normally just the one sliding in)
  void fillTex(int u0) {
    const int u1 = u0 + W;
    if (u0 > texHi || u1 < texLo || u0 < texLo) { texLo = u0; texHi = u0 - 1; }  // first time, or a jump
    for (int u = texHi + 1; u <= u1; u++) {
      float* col = tex + ((u % texW + texW) % texW) * texH;
      for (int y = 0; y < texH; y++) col[y] = fbm2(u * CLOUD_FX, y * CLOUD_FY, 2);
    }
    texHi = u1; texLo = u0;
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
  void makeBolt(float wander) {
    // midpoint-style random walk down from the cloud base, with a few side branches. wander: how far it
    // zigzags sideways each step (straighter with extra brightness: fewer panel rows, so a bigger boost)
    nb = 0;
    float x = W * (0.15f + 0.7f * rng.f()), y = cloudBase;
    bx[0] = x; by[0] = y; bparent[0] = -1; btrunk[0] = true; nb = 1;
    int cur = 0;
    while (by[cur] < H && nb < MAXP - 1) {
      float nx = bx[cur] + (rng.f() - 0.5f) * wander, ny = by[cur] + 2.f + rng.f() * 3.f;
      bx[nb] = nx; by[nb] = ny; bparent[nb] = cur; btrunk[nb] = true; int me = nb++;
      if (rng.f() < 0.12f && nb < MAXP - 8) {  // a branch that fizzles out
        int b = me; float dir = rng.f() < 0.5f ? -1.f : 1.f;
        for (int k = 0; k < 4 + (int)(rng.f() * 5) && nb < MAXP - 1; k++) {
          bx[nb] = bx[b] + dir * (1.f + rng.f() * 3.f); by[nb] = by[b] + 1.f + rng.f() * 3.f; bparent[nb] = b; btrunk[nb] = false; b = nb++;
        }
      }
      cur = me;
    }
  }
 public:
  ~Storm() { free(tex); }
  void release() override { free(tex); tex = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; flash = 0; boltT = -1; nextBolt = 2.f; nb = 0; nextCf = 1.f; boostLeft = 0;
    for (auto& f : cf) f.on = false;
    cloudBase = H * 0.32f;
    free(tex);
    texW = W + 2; texH = (int)(cloudBase + 10.f) + 1; texLo = 1; texHi = 0;
    tex = (float*)malloc(sizeof(float) * texW * texH);
    for (auto& d : rain) newDrop(d, true);
    makeSheet(); sheetS = 0.f;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (boostLeft > 0) boostLeft--;
    int n = (int)(p.amount * MAXR);
    for (int i = 0; i < n; i++) {
      Drop& d = rain[i];
      d.y += d.v * dt; d.x += d.v * 0.18f * dt;
      if (d.x > W + 5) d.x -= W + 10;  // the slant carries drops off the right: in again on the left, so
                                       // the rain stays even (new drops start across the width only)
      if (d.y > H + 2) newDrop(d, false);
    }
    sheetS = fmodf(sheetS + dt * H * 0.9f, (float)(SHH * MOT));  // (wraps where both textures repeat)
    flash *= expf(-dt * 9.f);
    nextBolt -= dt;
    if (nextBolt <= 0 && boltT < 0) {
      makeBolt(flashOn(clampf(p.amount3, 0.f, 1.f)) ? 2.f : 6.f); boltT = 0; boostLeft = 1; flickers = 1 + (int)(rng.f() * 3); flash = 1.f;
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
      // a strike: 1 to 3 quick re-strokes, then gone (about 0.2 to 0.3 s in all)
      if (flickers > 0 && boltT > 0.06f) { flickers--; boltT = 0.001f; flash = 0.7f + 0.3f * rng.f(); }
      if (boltT > 0.12f && flickers <= 0) boltT = -1;
    }
  }
  // extra brightness: the strike's main trunk alone, a sharp 1-pixel line (no branches, no glow), so it
  // covers as few panel rows as it can; trunkPixels visits its pixels
  template <typename F> void trunkPixels(F&& put) const {
    for (int i = 1; i < nb; i++) {
      if (!btrunk[i]) continue;
      const int j = bparent[i];
      const int ya = (int)floorf(by[j] + 0.5f), yb = (int)floorf(by[i] + 0.5f);
      for (int y = ya; y <= yb; y++) {
        if (y < 0 || y >= H) continue;
        const float t = yb > ya ? (float)(y - ya) / (yb - ya) : 1.f;
        const int x = (int)floorf(bx[j] + (bx[i] - bx[j]) * t + 0.5f);
        if (x >= 0 && x < W) put(x, y);
      }
    }
  }
  bool boostMask(const Params& p, uint8_t* cols, uint8_t* rows) const override {
    if (!flashOn(clampf(p.amount3, 0.f, 1.f)) || boostLeft <= 0 || boltT < 0 || nb < 2) return false;
    trunkPixels([&](int x, int y) { cols[x] = 1; rows[y] = 1; });
    return true;
  }
  // the picture stays: the panel lights the trunk on its own or on top (amount3, the Extra brightness
  // dropdown)
  bool boostKeepsPicture() const override { return true; }
  bool boostOnTop(const Params& p) const override { return flashOnTop(clampf(p.amount3, 0.f, 1.f)); }
  int boostFrames(const Params& p) const override { return flashFrames(clampf(p.amount3, 0.f, 1.f)); }
  bool boostFlash(const Params& p, RGB* out) const override {
    if (!flashOn(clampf(p.amount3, 0.f, 1.f)) || boostLeft <= 0 || boltT < 0 || nb < 2) return false;
    const RGB c = toRGB(pal(p.palette).bolt);
    trunkPixels([&](int x, int y) { out[y * W + x] = c; });
    return true;
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    float lv[MAXF];
    for (int k = 0; k < MAXF; k++) lv[k] = cf[k].on ? cfLevel(cf[k]) : 0.f;
    // the bolt's light on the clouds depends only on the column: worked out once a frame
    float nearX[256];
    for (int x = 0; x < W && x < 256; x++) nearX[x] = nb ? expf(-fabsf(x - bx[0]) / (W * 0.25f)) : 0.f;
    // the cloud texture's columns for this frame, and how far between two columns the picture sits
    const float sc = T * (CLOUD_SPEED / CLOUD_FX);
    const int u0 = (int)floorf(sc);
    const float fu = sc - u0;
    if (tex) fillTex(u0);
    for (int y = 0; y < H; y++) {
      Col sky = mix(P.sky0, P.sky1, (float)y / H);
      // rolling clouds in the top part, thinning towards the base: below it (most of the picture) there
      // are none, so the cloud noise is only worked out where it shows (or lights an in-cloud flash)
      const float d = clampf((cloudBase + 6.f - y) / (cloudBase + 6.f), 0.f, 1.f);
      const float fade = smoothstepf(0.f, 0.5f, d);
      const bool inGlow = y < cloudBase + 10.f;
      // the rain sheet, over the whole height; its texture row for this picture row (sheared so
      // the streaks slant with the drops: a column u = x - 0.18 y)
      const float sheetA = p.amount * 0.2f * (1.f + 2.f * flash);
      const float wv = y - sheetS;
      const int w0 = (int)floorf(wv);
      const float fw = wv - w0;
      const int r0 = ((w0 % SHH) + SHH) % SHH, r1 = (r0 + 1) % SHH;
      const float mv = wv * 0.5f;
      const int mw0 = (int)floorf(mv);
      const float fm = mv - mw0;
      const int m0 = ((mw0 % MOT) + MOT) % MOT, m1 = (m0 + 1) % MOT;
      for (int x = 0; x < W; x++) {
        float c = 0.f, dens = 0.f;
        Col col = sky;
        if ((fade > 0.f || inGlow) && y < texH) {
          if (tex) {
            const int s0 = (u0 + x) % texW, s1 = (u0 + x + 1) % texW;
            c = tex[s0 * texH + y] + (tex[s1 * texH + y] - tex[s0 * texH + y]) * fu;
          } else c = fbm2(x * CLOUD_FX + T * CLOUD_SPEED, y * CLOUD_FY, 2);
        }
        if (fade > 0.f) {
          dens = clampf((c - 0.38f) * 2.2f, 0.f, 1.f) * fade;
          col = mix(sky, mul(P.cloud, 0.35f + 0.65f * c), dens);
        }
        // lightning lights the clouds from inside (strongest near the bolt) and the whole sky a little
        const float near = nearX[x < 256 ? x : 255];
        col = add(col, mul(P.bolt, flash * (0.10f + 0.55f * dens * (0.4f + 0.6f * near))));
        // in-cloud flashes: light scattered inside the cloud, barely any on the clear sky
        if (inGlow) {
          float glow = 0.f;
          for (int k = 0; k < MAXF; k++) {
            if (lv[k] <= 0.f) continue;
            float dx = (x - cf[k].x) / cf[k].r, dy = (y - cf[k].y) / (cf[k].r * 0.6f), q = 1.f - (dx * dx + dy * dy);
            if (q > 0.f) glow += lv[k] * q * q;
          }
          if (glow > 0.f) col = add(col, mul(P.bolt, glow * (0.04f + 0.6f * dens) * (0.5f + 0.5f * c)));
        }
        if (sheetA > 0.004f) {  // both textures sampled between pixels, so the sheet glides rather than steps
          const float uf = x - 0.18f * y;
          const int u0 = (int)floorf(uf);
          const float fu = uf - u0;
          const int c0 = ((u0 % SHW) + SHW) % SHW, c1 = (c0 + 1) % SHW;
          const float t0 = sheet[r0 * SHW + c0] + (sheet[r0 * SHW + c1] - sheet[r0 * SHW + c0]) * fu;
          const float t1 = sheet[r1 * SHW + c0] + (sheet[r1 * SHW + c1] - sheet[r1 * SHW + c0]) * fu;
          const float v = t0 + (t1 - t0) * fw;
          const float mf = uf * 0.5f;
          const int n0 = (int)floorf(mf);
          const float fn = mf - n0;
          const int k0 = ((n0 % MOT) + MOT) % MOT, k1 = (k0 + 1) % MOT;
          const float q0 = mottle[m0 * MOT + k0] + (mottle[m0 * MOT + k1] - mottle[m0 * MOT + k0]) * fn;
          const float q1 = mottle[m1 * MOT + k0] + (mottle[m1 * MOT + k1] - mottle[m1 * MOT + k0]) * fn;
          const float m = q0 + (q1 - q0) * fm;
          col = add(col, mul(P.rain, sheetA * v * m * (1.f / 65025.f)));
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
    .amount3(0)  // extra brightness off
    .card(R"card(amt3:'Extra brightness (the bolt flashes at its brightest as it strikes)',amt3Opts:['Off','On top of the picture, 1 frame (8 ms)','On top of the picture, 2 frames (17 ms)','On top of the picture, 3 frames (25 ms)','On top of the picture, 4 frames (33 ms)','On top of the picture, 6 frames (50 ms)','On top of the picture, 8 frames (67 ms)','On its own, 1 frame (8 ms)','On its own, 2 frames (17 ms)','On its own, 3 frames (25 ms)','On its own, 4 frames (33 ms)','On its own, 6 frames (50 ms)','On its own, 8 frames (67 ms)'],cl:['Sky','Clouds and rain','Lightning'],amt:'Rain',amt2:'Lightning',pals:[['Night','#282e46','#dce6ff'],['Violet','#3c245a','#e6c8ff'],['Sodium','#503728','#ffe6be'],['Eerie','#24463c','#d2ffe6'],['Grey day','#6e737d','#ffffff'],['Red','#501e1e','#ffd2c8'],['Electric','#1e3264','#96dcff'],['Gold','#463c28','#fff096']])card"));
