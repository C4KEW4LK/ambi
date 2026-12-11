#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Jellyfish
// Glowing jellyfish drifting up through dark water. Each bell pulses (squeezing narrower and taller,
// which pushes it up), its tentacles and frilly arms trailing and swaying below. Every one is different:
// size, bell shape, how many tentacles and how long, how fast it pulses, how bright; distant ones are
// smaller, dimmer and slower. Specks of marine snow sink past. Amount = how many, amount2 = size.
class Jellyfish : public Effect {
  struct Jelly {
    float x, y, s;        // bell centre (bottom of the dome), radius
    float aspect;         // dome height / radius
    float rate, ph;       // pulses a second, phase
    float rise, sway;     // speed, side to side drift
    float depth;          // 0.35 (far) .. 1 (near)
    float tlen, alen;     // tentacle and arm length, in radii
    int nt;               // tentacles
    Col c;
    float c0;             // the last contraction (0..1)
  };
  static const int MAXJ = 12, NSNOW = 45;
  Jelly js[MAXJ];
  int nj = 0;
  struct Snow { float x, y, b; };
  Snow snow[NSNOW];

  static Col palCol(int pal, Rng& r) {
    static const Col MIXED[5] = {{255, 95, 185}, {90, 215, 255}, {175, 120, 255}, {255, 170, 90}, {110, 255, 160}};
    static const Col ONE[8] = {{0, 0, 0}, {170, 210, 255}, {255, 90, 180}, {70, 220, 255}, {255, 160, 60}, {170, 100, 255}, {100, 255, 150}, {0, 0, 0}};
    const int k = pal % NUM_PALETTES;
    Col c;
    if (k == 0) c = MIXED[r.next() % 5];
    else if (k == 7) c = hueCol(r.f());
    else c = ONE[k];
    // each one a little different
    const float v = 0.8f + 0.4f * r.f();
    return {clampf(c.r * v + (r.f() - 0.5f) * 40, 0, 255), clampf(c.g * v + (r.f() - 0.5f) * 40, 0, 255), clampf(c.b * v + (r.f() - 0.5f) * 40, 0, 255)};
  }
  void spawn(Jelly& j, int pal, float size, bool anywhere) {
    const float k = H / 64.f;
    j.depth = 0.35f + 0.65f * rng.f();
    const float r = rng.f();
    j.s = (2.5f + 11.f * r * sqrtf(r)) * k * (0.4f + 0.6f * j.depth) * (0.5f + size);
    if (j.s < 1.5f) j.s = 1.5f;
    j.aspect = 0.55f + 0.5f * rng.f();
    j.rate = 0.25f + 0.45f * rng.f();
    j.ph = rng.f();
    j.rise = (0.6f + 0.8f * rng.f()) * j.depth;
    j.sway = rng.f() * 6.28f;
    j.tlen = 1.2f + 2.4f * rng.f();
    j.alen = 0.6f + 1.4f * rng.f();
    j.nt = 3 + (int)(rng.f() * 7);
    j.c = palCol(pal, rng);
    j.c0 = 0;
    j.x = W * (0.05f + 0.9f * rng.f());
    j.y = anywhere ? H * (0.1f + 1.f * rng.f()) : H + j.s * (1.f + j.tlen) * 0.3f + rng.f() * H * 0.3f;
  }
  int count(const Params& p) const { static const int N[8] = {1, 2, 3, 4, 5, 6, 8, 10}; return N[optIndex(p.amount, 8)]; }
  int lastPal = -1;

 public:
  void reset(int w, int h) override {
    W = w; H = h; T = 0; nj = 0; lastPal = -1;
    for (Snow& s : snow) s = {rng.f() * W, rng.f() * H, 0.15f + 0.35f * rng.f()};
  }
  void step(float dt, const Params& p) override {
    T += dt;
    const int want = count(p), pal = p.palette;
    if (pal != lastPal && lastPal >= 0) for (int i = 0; i < nj; i++) js[i].c = palCol(pal, rng);
    lastPal = pal;
    while (nj < want) { spawn(js[nj], pal, p.amount2, T < 0.5f); nj++; }
    if (nj > want) nj = want;
    const float k = H / 64.f;
    for (int i = 0; i < nj; i++) {
      Jelly& j = js[i];
      const float ph = fmodf(T * j.rate + j.ph, 1.f);
      const float c = powf(fmaxf(0.f, fsin(6.2831853f * ph)), 1.5f);
      j.c0 = c;
      j.y -= (0.15f + 1.4f * c) * j.rise * k * dt * 12.5f * 0.5f;
      j.x += 0.12f * fsin(T * 0.4f + j.sway) * dt * 12.5f * j.depth;
      if (j.y + j.s * (1.f + j.tlen) < -2) spawn(j, pal, p.amount2, false);
    }
    // far ones first, so near ones glow over them
    for (int i = 1; i < nj; i++)
      for (int m = i; m > 0 && js[m].depth < js[m - 1].depth; m--) { Jelly t = js[m]; js[m] = js[m - 1]; js[m - 1] = t; }
    for (Snow& s : snow) {
      s.y += dt * 0.4f * k; s.x += 0.25f * dt * fsin(T + s.y);
      if (s.y > H) { s.y = 0; s.x = rng.f() * W; }
    }
  }
  void draw(RGB* out, const Params& p) override {
    for (int y = 0; y < H; y++) {
      const Col c = mix({6, 20, 48}, {1, 4, 14}, (float)y / H);
      for (int x = 0; x < W; x++) out[y * W + x] = toRGB(c);
    }
    for (const Snow& s : snow) splat4(out, W, H, s.x, s.y, {120, 150, 170}, s.b);
    for (int n = 0; n < nj; n++) {
      const Jelly& j = js[n];
      const float c = j.c0, s = j.s, bright = 0.45f + 0.55f * j.depth;
      const float w = s * (1.f - 0.22f * c), hh = s * j.aspect * (1.f + 0.3f * c);
      const Col col = mul(j.c, bright);
      // tentacles, trailing from the rim, longer while the bell squeezes
      const int segs = 6 + (int)(s * j.tlen * 0.9f);
      for (int k = 0; k < j.nt; k++) {
        const float ax = j.x + w * (j.nt > 1 ? -0.85f + 1.7f * k / (j.nt - 1) : 0.f);
        for (int i = 0; i < segs; i++) {
          const float f = (float)i / segs;
          const float tx = ax + fsin(T * 1.8f - i * 0.45f + k * 1.3f + j.sway) * f * s * 0.45f;
          const float ty = j.y + 0.6f + f * s * j.tlen * (1.f + 0.35f * c);
          splat4(out, W, H, tx, ty, col, 0.45f * (1.f - f));
        }
      }
      // frilly oral arms down the middle
      const int as = 4 + (int)(s * j.alen * 0.8f);
      for (int k = -1; k <= 1; k += 2)
        for (int i = 0; i < as; i++) {
          const float f = (float)i / as;
          const float tx = j.x + k * s * 0.15f + fsin(T * 1.3f - i * 0.6f + k + j.sway) * f * s * 0.3f;
          const float ty = j.y + 0.5f + f * s * j.alen;
          splat4(out, W, H, tx - 0.4f, ty, col, 0.4f * (1.f - f * 0.8f));
          splat4(out, W, H, tx + 0.4f, ty, col, 0.4f * (1.f - f * 0.8f));
        }
      // the bell: a dome, brighter towards its rim, glowing a little outside
      const int x0 = (int)(j.x - w - 3), x1 = (int)(j.x + w + 4), y0 = (int)(j.y - hh - 3), y1 = (int)(j.y + 3);
      const float iw = 1.f / w, ih = 1.f / hh;
      for (int y = y0 < 0 ? 0 : y0; y < y1 && y < H; y++)
        for (int x = x0 < 0 ? 0 : x0; x < x1 && x < W; x++) {
          const float dx = (x + 0.5f - j.x) * iw, dy = (y + 0.5f - j.y) * ih;
          if (dy > 0.15f) continue;
          const float e = dx * dx + dy * dy;
          float a;
          if (e < 1.f) {
            a = 0.16f + 0.75f * e * e;
            const float hx = dx + 0.35f, hy = dy + 0.6f;
            a += 0.25f * fmaxf(0.f, 1.f - (hx * hx + hy * hy) * 6.f);
          } else {
            const float d = sqrtf(e) - 1.f;
            if (d > 0.6f) continue;
            a = 0.4f * (1.f - d / 0.6f) * (1.f - d / 0.6f);
          }
          addPx(out, W, H, x, y, col, a);
        }
      // four brighter rings inside (the gonads)
      const Col light = mix(col, {255, 255, 255}, 0.5f);
      splat4(out, W, H, j.x - 0.35f * w, j.y - 0.42f * hh, light, 0.35f);
      splat4(out, W, H, j.x + 0.35f * w, j.y - 0.42f * hh, light, 0.35f);
      splat4(out, W, H, j.x - 0.12f * w, j.y - 0.6f * hh, light, 0.35f);
      splat4(out, W, H, j.x + 0.12f * w, j.y - 0.6f * hh, light, 0.35f);
    }
  }
};

}  // namespace fx

FX_REGISTER(jellyfish, fx::effect<fx::Jellyfish>("jellyfish", "Jellyfish")
    .group("water", 50)
    .amount(57)
    .amount2(50)
    .card(R"card(cl:['Water','Glow','Bright'],amt:'Jellyfish',amtOpts:['1','2','3','4','5','6','8','10'],amt2:'Size',pals:[['Mixed','#ff5fb9','#5ad7ff'],['Moon jellies','#5a78a0','#aad2ff'],['Pink','#a03c78','#ff5ab4'],['Cyan','#1e7896','#46dcff'],['Amber','#965a1e','#ffa03c'],['Violet','#5a3296','#aa64ff'],['Green glow','#1e7846','#64ff96'],['Rainbow','#ff3c3c','#3cc8ff']])card"));
