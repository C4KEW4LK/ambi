#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Bouncing logo
// The old screensaver: a logo drifting diagonally, bouncing off the edges and changing colour at
// each bounce; hitting a corner exactly sets off a burst. Amount = logo, amount2 = size,
// flag = trail.
static const uint8_t LOGO_LETTERS[4][7] = {  // D, V, L, A (5 x 7)
    {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}, {0x11, 0x11, 0x11, 0x11, 0x0A, 0x0A, 0x04},
    {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}, {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},
};
class Logo : public Effect {
  static const int MAXM = 64 * 40, MAXSP = 40, NH = 6;
  uint8_t* mask = nullptr;  // MAXM bytes, allocated while shown
  int mw = 0, mh = 0, kind = -1, sizeK = -1;
  float x = 0, y = 0, vx = 1, vy = 1, lastBx = -9, lastBy = -9, flash = 0, histT = 0;
  int col = 0;
  float hx[NH], hy[NH]; int nh = 0;
  struct Sp { float x, y, vx, vy, life; uint8_t c; };
  Sp sp[MAXSP];
  struct Pal { Col bg; Col c[6]; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 0, 0}, {{255, 60, 60}, {255, 200, 0}, {60, 230, 80}, {40, 160, 255}, {200, 70, 255}, {255, 255, 255}}},          // classic
        {{6, 4, 12}, {{255, 170, 200}, {255, 220, 160}, {170, 240, 200}, {170, 210, 255}, {220, 190, 255}, {255, 250, 220}}}, // pastel
        {{0, 0, 0}, {{255, 0, 140}, {0, 255, 220}, {255, 240, 0}, {120, 70, 255}, {0, 140, 255}, {255, 80, 0}}},              // neon
        {{4, 4, 6}, {{230, 230, 235}, {180, 190, 210}, {255, 255, 255}, {200, 200, 190}, {160, 170, 190}, {240, 235, 220}}},   // mono
        {{4, 0, 4}, {{255, 90, 60}, {255, 160, 40}, {255, 60, 130}, {255, 210, 90}, {220, 70, 200}, {255, 120, 80}}},    // sunset
        {{0, 2, 6}, {{40, 150, 255}, {30, 220, 210}, {120, 200, 255}, {80, 255, 190}, {60, 100, 255}, {200, 240, 255}}},  // ocean
        {{2, 1, 0}, {{255, 170, 30}, {255, 130, 0}, {255, 210, 100}, {255, 150, 50}, {230, 110, 10}, {255, 230, 160}}},   // amber
        {{0, 3, 0}, {{80, 220, 80}, {180, 240, 90}, {40, 170, 110}, {240, 220, 80}, {120, 255, 160}, {200, 255, 200}}},   // forest
    };
    return P[i % NUM_PALETTES];
  }
  // logo masks: 0 "DVD", 1 "LAVA", 2 heart, 3 star, 4 smiley
  void build(int k, int sk) {
    kind = k; sizeK = sk;
    const float frac = 0.16f + 0.08f * sk;  // share of the shorter side
    const float target = fminf(W, H) * frac * (W > H ? 2.f : 1.6f);
    memset(mask, 0, MAXM);
    if (k <= 1) {
      static const int8_t TXT[2][5] = {{0, 1, 0, -1}, {2, 3, 1, 3, -1}};
      int nl = 0; while (TXT[k][nl] >= 0) nl++;
      int sc = (int)(target / 7.f); if (sc < 1) sc = 1;
      while (sc > 1 && (nl * 6 - 1) * sc > W - 6) sc--;
      mw = (nl * 6 - 1) * sc; mh = 7 * sc;
      if (mw * mh > MAXM) { mw = mh = 0; return; }
      for (int i = 0; i < nl; i++)
        for (int ry = 0; ry < 7; ry++)
          for (int rx = 0; rx < 5; rx++)
            if ((LOGO_LETTERS[TXT[k][i]][ry] >> (4 - rx)) & 1)
              for (int yy = 0; yy < sc; yy++)
                for (int xx = 0; xx < sc; xx++) mask[(ry * sc + yy) * mw + i * 6 * sc + rx * sc + xx] = 255;
      return;
    }
    int sz = (int)(target * 1.1f);
    if (sz > 40) sz = 40;
    if (sz < 9) sz = 9;
    mw = mh = sz;
    for (int py = 0; py < sz; py++)
      for (int px = 0; px < sz; px++) {
        int hits = 0;
        for (int s = 0; s < 16; s++) {
          float u = ((px + (s % 4 + 0.5f) / 4.f) / sz) * 2.f - 1.f, v = ((py + (s / 4 + 0.5f) / 4.f) / sz) * 2.f - 1.f;
          bool in = false;
          if (k == 2) {  // heart
            float X = u * 1.25f, Y = -v * 1.25f + 0.15f, a = X * X + Y * Y - 1.f;
            in = a * a * a - X * X * Y * Y * Y <= 0.f;
          } else if (k == 3) {  // star
            float r = sqrtf(u * u + v * v), a = atan2f(u, -v);
            float seg = 6.2832f / 5.f, t = fabsf(fmodf(a + 6.2832f + seg * 0.5f, seg) - seg * 0.5f) / (seg * 0.5f);
            in = r <= 0.42f + 0.56f * (1.f - t);
          } else {  // smiley
            float r = sqrtf(u * u + v * v);
            in = r <= 0.98f;
            float e1 = (u + 0.35f) * (u + 0.35f) + (v + 0.28f) * (v + 0.28f), e2 = (u - 0.35f) * (u - 0.35f) + (v + 0.28f) * (v + 0.28f);
            if (e1 < 0.022f || e2 < 0.022f) in = false;
            float rm = sqrtf(u * u + (v + 0.05f) * (v + 0.05f));
            if (v > 0.2f && rm > 0.5f && rm < 0.66f) in = false;
          }
          hits += in;
        }
        mask[py * mw + px] = (uint8_t)(hits * 255 / 16);
      }
  }
  float sampleMask(float u, float v) const {  // bilinear, u v in mask pixels (centres at +0.5)
    u -= 0.5f; v -= 0.5f;
    int x0 = (int)floorf(u), y0 = (int)floorf(v);
    float fx = u - x0, fy = v - y0;
    auto at = [&](int xx, int yy) -> float { return (xx < 0 || yy < 0 || xx >= mw || yy >= mh) ? 0.f : mask[yy * mw + xx] / 255.f; };
    return lerpf(lerpf(at(x0, y0), at(x0 + 1, y0), fx), lerpf(at(x0, y0 + 1), at(x0 + 1, y0 + 1), fx), fy);
  }
  void drawMask(RGB* out, float ox, float oy, Col c, float a) const {
    for (int py = (int)floorf(oy); py <= (int)ceilf(oy + mh); py++)
      for (int px = (int)floorf(ox); px <= (int)ceilf(ox + mw); px++) {
        float m = sampleMask(px + 0.5f - ox, py + 0.5f - oy);
        if (m > 0.01f) blendPx(out, W, H, px, py, c, m * a);
      }
  }
 public:
  ~Logo() { free(mask); }
  void release() override { free(mask); mask = nullptr; kind = -1; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; kind = -1; nh = 0; flash = 0; mw = mh = 0;
    free(mask);
    mask = (uint8_t*)malloc(MAXM);
    x = W * 0.2f; y = H * 0.3f;
    float a = 0.55f + rng.f() * 0.3f;
    vx = cosf(a); vy = sinf(a);
    for (auto& s : sp) s.life = 0;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!mask) return;
    int k = (int)(p.amount * 4.f + 0.5f), sk = (int)(p.amount2 * 4.f + 0.5f);
    if (k != kind || sk != sizeK) {
      build(k, sk);
      x = clampf(x, 0.f, fmaxf(0.f, W - mw)); y = clampf(y, 0.f, fmaxf(0.f, H - mh));
    }
    const float spd = fminf(W, H) * 1.3f;
    x += vx * spd * dt; y += vy * spd * dt;
    bool bx = false, by = false;
    if (x < 0) { x = -x; vx = fabsf(vx); bx = true; }
    if (x > W - mw) { x = 2.f * (W - mw) - x; vx = -fabsf(vx); bx = true; }
    if (y < 0) { y = -y; vy = fabsf(vy); by = true; }
    if (y > H - mh) { y = 2.f * (H - mh) - y; vy = -fabsf(vy); by = true; }
    if (bx) lastBx = T;
    if (by) lastBy = T;
    if (bx || by) {
      col = (col + 1 + (int)(rng.f() * 4)) % 6;
      if (fabsf(lastBx - lastBy) < 0.12f) {  // corner!
        flash = 1.f;
        float cx = x + (vx < 0 ? mw : 0), cy = y + (vy < 0 ? mh : 0);
        for (auto& s : sp) {
          float a = rng.f() * 6.2832f, v = fminf(W, H) * (0.4f + rng.f());
          s = {cx, cy, cosf(a) * v, sinf(a) * v, 0.8f + rng.f() * 0.8f, (uint8_t)(rng.next() % 6)};
        }
        lastBx = lastBy = -9;
      }
    }
    flash = fmaxf(0.f, flash - dt * 1.2f);
    histT += dt;
    if (histT > 0.07f) {
      histT = 0;
      for (int i = NH - 1; i > 0; i--) { hx[i] = hx[i - 1]; hy[i] = hy[i - 1]; }
      hx[0] = x; hy[0] = y;
      if (nh < NH) nh++;
    }
    for (auto& s : sp) if (s.life > 0) { s.life -= dt; s.vy += H * 0.8f * dt; s.x += s.vx * dt; s.y += s.vy * dt; }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    Col bg = add(P.bg, mul(P.c[col], flash * 0.25f));
    for (int i = 0; i < W * H; i++) out[i] = toRGB(bg);
    if (mw <= 0) return;
    const Col c = mix(P.c[col], {255, 255, 255}, flash * 0.6f);
    if (p.flag)
      for (int i = nh - 1; i >= 1; i--) drawMask(out, hx[i], hy[i], c, 0.32f * (1.f - (float)i / NH));
    drawMask(out, x, y, c, 1.f);
    for (const auto& s : sp) if (s.life > 0) splat4(out, W, H, s.x, s.y, P.c[s.c], clampf(s.life, 0.f, 1.f));
  }
};

}  // namespace fx

FX_REGISTER(logo, fx::effect<fx::Logo>("logo", "Bouncing logo")
    .group("physics", 100)
    .amount(0)
    .psram()
    .card(R"card(tog2:'Trail',cl:['Background','Faint','Logo'],amt:'Logo',amtOpts:['DVD','LAVA','Heart','Star','Smiley'],amt2:'Size',amt2Opts:['Small','Medium','Large','Larger','Largest'],pals:[['Classic','#ff3c3c','#28a0ff'],['Pastel','#ffaac8','#aad2ff'],['Neon','#ff008c','#00ffdc'],['Mono','#b4bed2','#ffffff'],['Sunset','#ff5a3c','#ffd25a'],['Ocean','#2896ff','#1edcd2'],['Amber','#ff8200','#ffd264'],['Forest','#50dc50','#b4f05a']])card"));
