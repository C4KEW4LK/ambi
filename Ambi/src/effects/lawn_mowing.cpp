#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Lawn mowing
// A mower works across a long, dark, ragged lawn, leaving it short in light and dark stripes: grass
// bent away from you looks lighter, towards you darker, so each pass shows which way the mower went,
// blending softly where passes meet and turning smoothly at corners. Patterns: stripes, a checkerboard
// (stripes one way, then the other), diagonal stripes, a spiral in to the middle. When done it rests a
// while, the grass grows back, and it starts again.
// Or snow: a snow blower clears paths through deep snow, throwing a plume of it off to the side; when
// it has cleared the lot, fresh snow falls and covers it again.
// Amount = pattern, amount2 = stripe width, amount3 = lawn or snow, flag = flowers in the long grass.
class LawnMowing : public Effect {
  enum { STRIPES, CHECKER, DIAGONAL, SPIRAL, NPAT };
  static const int8_t UNCUT = 127;
  int8_t* cut[2] = {nullptr, nullptr};  // per pixel and pass: how the cut grass lies (-100..100), UNCUT
  uint8_t* hi = nullptr;                // fixed texture
  float* tw = nullptr;                  // drawing: tone x weight, then weight (blurred)
  struct Leg { float x0, y0, x1, y1; uint8_t layer; };
  static const int MAXLEG = 160;
  Leg legs[MAXLEG];
  int nleg = 0, leg = 0, pat = 0, phase = 0, surface = 0;  // phase: 0 mowing, 1 resting, 2 growing back
  float along = 0, ph = 0, S = 8, k = 1, grow = 0;
  float mx = 0, my = 0, mdx = 1, mdy = 0;     // the mower
  float pdx = 1, pdy = 0;                     // its direction at the end of the last leg
  float pex = 0, pey = 0;                     // where the last leg ended
  bool joined = false;                        // this leg starts where the last ended: turn smoothly
  struct Bit { float x, y, z, vx, vy, vz, life; };  // clippings, thrown snow, falling snow
  static const int NBIT = 120;
  Bit bit[NBIT];

  void addLeg(float x0, float y0, float x1, float y1, int layer) {
    if (nleg < MAXLEG) legs[nleg++] = {x0, y0, x1, y1, (uint8_t)layer};
  }
  void plan(const Params& p) {
    pat = optIndex(p.amount, NPAT);
    surface = optIndex(p.amount3, 2);
    static const float SW[3] = {6, 8, 10};
    S = SW[optIndex(p.amount2, 3)] * k;
    nleg = 0; leg = 0; along = 0; joined = false;
    // run out past the edges far enough that the whole machine (handle 8/7 S behind, deck S/2 ahead) is
    // out of sight while it turns round
    const float m = S * 1.5f + 2.f;
    if (pat == STRIPES || pat == CHECKER) {
      int n = 0;
      for (float y = S * 0.5f; y < H + S * 0.5f; y += S, n++)
        n % 2 ? addLeg(W + m, y, -m, y, 0) : addLeg(-m, y, W + m, y, 0);
      if (pat == CHECKER) {
        n = 0;
        for (float x = S * 0.5f; x < W + S * 0.5f; x += S, n++)
          n % 2 ? addLeg(x, H + m, x, -m, 1) : addLeg(x, -m, x, H + m, 1);
      }
    } else if (pat == DIAGONAL) {  // lines x - y = c, S apart across them
      const float step = S * 1.41421356f;
      int n = 0;
      for (float c = -H - S; c < W + S; c += step, n++) {
        const float xa = fmaxf(-m, c - m), xb = fminf(W + m, c + H + m);
        if (xb <= xa) continue;
        n % 2 ? addLeg(xb, xb - c, xa, xa - c, 0) : addLeg(xa, xa - c, xb, xb - c, 0);
      }
    } else {  // a spiral of rectangles inwards
      for (int i = 0;; i++) {
        const float x0 = i * S + S * 0.5f, y0 = i * S + S * 0.5f, x1 = W - i * S - S * 0.5f, y1 = H - i * S - S * 0.5f;
        if (x0 > x1 || y0 > y1) break;
        addLeg(i ? x0 : -m, y0, x1, y0, 0);
        addLeg(x1, y0, x1, y1, 0);
        addLeg(x1, y1, x0, y1, 0);
        addLeg(x0, y1, x0, y0 + S, 0);
      }
    }
    if (nleg) { mx = legs[0].x0; my = legs[0].y0; }
  }
  // the machine is drawn as wide as the stripe it cuts (its deck is S across): this is its scale
  float ms() const { return S / 7.f; }
  // cut the grass under the mower, facing (dx, dy): S across, from behind it up to the front of its deck
  // (never ahead of it or out to its sides)
  void stamp(float cx, float cy, float dx, float dy, int layer) {
    const float h = S * 0.5f, front = (surface == 1 ? 3.4f : 3.f) * ms();
    const int8_t tone = (int8_t)clampf(100.f * (dx * 0.9f + dy * 0.55f), -100.f, 100.f);
    for (int y = (int)(cy - h - 1); y <= (int)(cy + h + 1); y++)
      for (int x = (int)(cx - h - 1); x <= (int)(cx + h + 1); x++) {
        if (x < 0 || y < 0 || x >= W || y >= H) continue;
        const float px = x + 0.5f - cx, py = y + 0.5f - cy;
        const float u = px * dx + py * dy;
        if (u < -h || u > front || fabsf(-px * dy + py * dx) > h) continue;
        cut[layer][y * W + x] = tone == UNCUT ? UNCUT - 1 : tone;
      }
  }
  void clearLawn() { memset(cut[0], UNCUT, W * H); memset(cut[1], UNCUT, W * H); }
  Bit* freeBit() { for (Bit& b : bit) if (b.life <= 0) return &b; return nullptr; }
  struct Pal { Col longG, shortG; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{40, 100, 28}, {92, 150, 55}},   // summer
        {{50, 120, 35}, {120, 185, 70}},  // spring
        {{95, 100, 40}, {160, 165, 85}},  // dry summer
        {{20, 85, 25}, {60, 140, 50}},    // lush
        {{30, 70, 40}, {70, 110, 70}},    // evening
        {{60, 95, 85}, {165, 200, 190}},  // frosty morning
        {{20, 90, 70}, {60, 160, 120}},   // blue-green
        {{90, 80, 30}, {150, 130, 60}},   // autumn
    };
    return P[i % NUM_PALETTES];
  }
  // a box blur of radius r along rows (step 1) or columns (step W), in place, using a line buffer
  void blur(float* a, int n, int len, int step, int stride, int r, float* line) {
    for (int l = 0; l < n; l++) {
      float* p = a + l * stride;
      for (int i = 0; i < len; i++) line[i] = p[i * step];
      float s = 0; int c = 0;
      for (int i = 0; i < r && i < len; i++) { s += line[i]; c++; }
      for (int i = 0; i < len; i++) {
        if (i + r < len) { s += line[i + r]; c++; }
        if (i - r - 1 >= 0) { s -= line[i - r - 1]; c--; }
        p[i * step] = s / c;
      }
    }
  }
  float* line = nullptr;

 public:
  ~LawnMowing() { release(); }
  void release() override {
    free(cut[0]); free(cut[1]); free(hi); free(tw); free(line);
    cut[0] = cut[1] = nullptr; hi = nullptr; tw = nullptr; line = nullptr;
  }
  bool atBreak() const override { return phase == 1; }
  void reset(int w, int h) override {
    release();
    W = w; H = h; T = 0; k = H / 64.f;
    cut[0] = (int8_t*)malloc(W * H); cut[1] = (int8_t*)malloc(W * H); hi = (uint8_t*)malloc(W * H);
    tw = (float*)malloc(sizeof(float) * 2 * W * H); line = (float*)malloc(sizeof(float) * (W > H ? W : H));
    if (!cut[0] || !cut[1] || !hi || !tw || !line) { release(); return; }
    const float off = rng.f() * 100;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++)
        hi[y * W + x] = (uint8_t)(255.f * clampf(0.55f * rng.f() + 0.45f * fbm2(x / (12.f * k) + off, y / (12.f * k), 2), 0.f, 1.f));
    clearLawn();
    for (Bit& b : bit) b.life = 0;
    phase = -1;
  }
  void step(float dt, const Params& p) override {
    if (!hi) return;
    T += dt;
    if (phase < 0 || (phase == 0 && (optIndex(p.amount, NPAT) != pat || optIndex(p.amount3, 2) != surface))) { clearLawn(); plan(p); phase = 0; }
    const bool snow = surface == 1;
    if (phase == 0) {
      float dist = (snow ? 20.f : 28.f) * k * dt;
      while (dist > 0 && leg < nleg) {
        const Leg& L = legs[leg];
        const float lx = L.x1 - L.x0, ly = L.y1 - L.y0, len = sqrtf(lx * lx + ly * ly);
        const float dx = lx / len, dy = ly / len;
        const float d = fminf(dist, len - along);
        for (float s = 0; s < d; s += 0.5f) {
          float ex = dx, ey = dy;
          const float a = along + s;
          if (joined && a < S) {  // turning: swing round from the last leg's direction
            // through the angle between them; a U-turn swings round towards where the new leg starts
            // (blending the two directions would leave it facing backwards, handle first, then flip it)
            const float a0 = atan2f(pdy, pdx);
            float da = atan2f(dy, dx) - a0;
            while (da > 3.14159265f) da -= 6.2831853f;
            while (da < -3.14159265f) da += 6.2831853f;
            if (fabsf(da) > 3.f) {
              const float ox = L.x0 - pex, oy = L.y0 - pey;
              da = pdx * oy - pdy * ox >= 0.f ? 3.14159265f : -3.14159265f;
            }
            const float an = a0 + da * smoothstepf(0.f, 1.f, a / S);
            ex = fcos(an); ey = fsin(an);
          }
          stamp(L.x0 + dx * a, L.y0 + dy * a, ex, ey, L.layer);
          mdx = ex; mdy = ey;
        }
        along += d; dist -= d;
        mx = L.x0 + dx * along; my = L.y0 + dy * along;
        if (along >= len - 1e-3f) {
          pdx = dx; pdy = dy; pex = L.x1; pey = L.y1;
          leg++; along = 0;
          joined = leg < nleg && fabsf(legs[leg].x0 - L.x1) + fabsf(legs[leg].y0 - L.y1) < S * 1.5f && legs[leg].layer == L.layer;
        }
      }
      const bool inside = mx > 0 && mx < W && my > 0 && my < H;
      if (inside) {
        if (snow) {  // a plume of snow thrown out to the right, arcing up and down
          for (int n = 0; n < 3 && rng.f() < dt * 90.f; n++)
            if (Bit* b = freeBit()) {
              const float sp = (10.f + 6.f * rng.f()) * k;
              *b = {mx - mdy * S * 0.3f, my + mdx * S * 0.3f, 3.f * k, -mdy * sp + mdx * (rng.f() - 0.5f) * 4 * k,
                    mdx * sp + mdy * (rng.f() - 0.5f) * 4 * k, (14.f + 6.f * rng.f()) * k, 1.f};
            }
        } else if (rng.f() < dt * 25.f) {  // clippings
          if (Bit* b = freeBit()) {
            const float side = S * 0.5f + 1;
            *b = {mx - mdy * side, my + mdx * side, 0, (-mdy * 6 + (rng.f() - 0.5f) * 4) * k, (mdx * 6 + (rng.f() - 0.5f) * 4) * k, 0, 1.f};
          }
        }
      }
      if (leg >= nleg) { phase = 1; ph = 0; }
    } else if (phase == 1) {
      ph += dt;
      if (ph > 15.f) { phase = 2; ph = 0; grow = 0; }
    } else {
      ph += dt; grow = fminf(1.f, ph / (snow ? 6.f : 4.f));
      if (snow && rng.f() < dt * 60.f)  // fresh snow falling
        if (Bit* b = freeBit()) *b = {rng.f() * W, -1.f, 0, (rng.f() - 0.5f) * 3 * k, (5.f + 4.f * rng.f()) * k, 0, 2.f};
      if (ph > (snow ? 7.f : 4.5f)) { clearLawn(); plan(p); phase = 0; grow = 0; }
    }
    for (Bit& b : bit) {
      if (b.life <= 0) continue;
      b.x += b.vx * dt; b.y += b.vy * dt;
      if (b.life > 1.5f) { if (b.y > H) b.life = 0; continue; }  // falling snow
      if (snow) {
        b.z += b.vz * dt; b.vz -= 40.f * k * dt;
        if (b.z <= 0) b.life = 0;  // landed
      } else {
        b.vx *= 1.f - 3.f * dt; b.vy *= 1.f - 3.f * dt; b.life -= dt * 1.5f;
      }
    }
  }
  void draw(RGB* out, const Params& p) override {
    if (!hi) return;
    const Pal& P = pal(p.palette);
    const bool snow = surface == 1;
    // the lie of the cut grass, blurred a little among cut pixels, so passes blend where they meet
    float* tn = tw;
    float* wt = tw + W * H;
    for (int i = 0; i < W * H; i++) {
      const int8_t a = cut[0][i], b = cut[1][i];
      float t = 0; int n = 0;
      if (a != UNCUT) { t += a; n++; }
      if (b != UNCUT) { t += b; n++; }
      wt[i] = n ? 1.f : 0.f; tn[i] = n ? t / n * 0.01f : 0.f;
    }
    const int r = k > 1.4f ? 3 : 2;
    blur(tn, H, W, 1, W, r, line); blur(tn, W, H, W, 1, r, line);
    blur(wt, H, W, 1, W, r, line); blur(wt, W, H, W, 1, r, line);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        const int i = y * W + x;
        const float t = hi[i] * (1.f / 255.f);
        const bool isCut = cut[0][i] != UNCUT || cut[1][i] != UNCUT;
        Col un, c;
        if (snow) {
          const float sp = hash2f(x, y, (int)(T * 3.f)) > 0.996f ? 40.f : 0.f;  // sparkles
          un = {222 + 18 * t + sp, 230 + 15 * t + sp, 242 + 10 * t + sp};
          // a little shadow on the bank where it drops to a cleared path
          if (!isCut && ((y + 1 < H && (cut[0][i + W] != UNCUT || cut[1][i + W] != UNCUT)) || (x + 1 < W && (cut[0][i + 1] != UNCUT || cut[1][i + 1] != UNCUT))))
            un = mul(un, 0.82f);
        } else {
          const float wind = 1.f + 0.07f * fsin(x * 0.2f / k + y * 0.1f / k - T * 2.f);
          un = mul(P.longG, (0.55f + 0.85f * t) * wind);
          if (p.flag && hash2f(x, y, 11) > 0.994f && t > 0.3f) un = hash2f(x, y, 12) > 0.5f ? Col{240, 220, 60} : Col{245, 245, 235};
        }
        c = un;
        if (isCut) {
          const float tone = wt[i] > 0.01f ? tn[i] / wt[i] : 0.f;
          Col sc;
          if (snow) {  // the path: dark ground under a thin packed layer, ridged by the blower's passes
            const float f = 1.f + 0.12f * tone, left = hash2f(x, y, 21) > 0.9f ? 60.f : 0.f;
            sc = {(78 + 30 * t) * f + left, (82 + 30 * t) * f + left, (92 + 30 * t) * f + left};
          } else {
            const float f = 1.f + 0.2f * tone, nz = (t - 0.5f) * 14.f;
            sc = {P.shortG.r * f + nz * 0.5f, P.shortG.g * f + nz, P.shortG.b * f + nz * 0.4f};
          }
          c = phase == 2 ? mix(sc, un, grow) : sc;
        }
        out[i] = toRGB(c);
      }
    for (const Bit& b : bit) {
      if (b.life <= 0) continue;
      if (b.life > 1.5f) splat4(out, W, H, b.x, b.y, {120, 120, 130}, 0.9f);  // falling snow
      else if (snow) {
        blendPx(out, W, H, (int)(b.x + 3.f * k), (int)(b.y + 2.f * k), {0, 0, 0}, 0.12f);  // its shadow
        blendPx(out, W, H, (int)b.x, (int)(b.y - b.z), {250, 252, 255}, 0.9f);
      } else blendPx(out, W, H, (int)b.x, (int)b.y, mul(P.shortG, 1.2f), b.life);
    }
    if (phase != 0) return;
    // the machine, seen from above: body, engine (mower) or auger (snow blower), wheels, the handle behind
    const float fx = mdx, fy = mdy, rx = -mdy, ry = mdx, sk = ms();
    const float R = 9.f * sk;
    for (int y = (int)(my - R); y <= (int)(my + R); y++)
      for (int x = (int)(mx - R); x <= (int)(mx + R); x++) {
        if (x < 0 || y < 0 || x >= W || y >= H) continue;
        const float px = (x + 0.5f - mx) / sk, py = (y + 0.5f - my) / sk;
        const float u = px * fx + py * fy, v = px * rx + py * ry;  // forward, across
        const float au = fabsf(u), av = fabsf(v);
        Col c; bool on = false;
        if (snow) {
          if (u > 1.8f && u <= 3.4f && av <= 3.8f) { on = true; c = (int)(v * 2 + 8) % 2 ? Col{60, 60, 66} : Col{90, 90, 96}; }  // auger
          else if (u > -3.f && u <= 1.8f && av <= 3.f) {
            on = true;
            const float e = (u + 0.5f) * (u + 0.5f) + (v - 1.2f) * (v - 1.2f);
            c = e < 1.2f ? Col{40, 40, 44} : (av > 2.5f || u < -2.5f) ? Col{170, 80, 10} : Col{235, 125, 20};  // chute, body
          }
        } else if (au <= 3.f && av <= 3.5f) {
          on = true;
          const bool wheel = au > 1.8f && av > 2.6f;
          const float e = (u - 0.4f) * (u - 0.4f) + v * v;
          c = wheel ? Col{20, 20, 20} : e < 2.6f ? Col{80, 80, 86} : (au > 2.5f || av > 3.f) ? Col{130, 25, 18} : Col{205, 40, 30};
        }
        if (!on && u < -3.f && u > -7.5f && fabsf(av - 2.5f) < 0.55f) { on = true; c = {35, 35, 38}; }
        else if (!on && u <= -7.f && u > -8.f && av < 3.f) { on = true; c = {35, 35, 38}; }
        if (on) out[y * W + x] = toRGB(c);
      }
  }
};

}  // namespace fx

FX_REGISTER(mowing, fx::effect<fx::LawnMowing>("mowing", "Lawn mowing")
    .group("nature", 80)
    .amount(0)
    .amount2(50)
    .amount3(0)
    .flag(1)
    .cycleChoices(120)
    .card(R"card(tog2:'Flowers in the long grass',cl:['Long grass','Grass','Short grass'],amt:'Pattern',amtOpts:['Stripes','Checkerboard','Diagonal stripes','Spiral'],amt2:'Stripe width',amt2Opts:['Narrow','Medium','Wide'],amt3:'Surface',amt3Opts:['Lawn','Snow (a snow blower)'],pals:[['Summer','#28641c','#5c9637'],['Spring','#327823','#78b946'],['Dry summer','#5f6428','#a0a555'],['Lush','#145519','#3c8c32'],['Evening','#1e4628','#466e46'],['Frosty morning','#3c5f55','#a5c8be'],['Blue-green','#145a46','#3ca078'],['Autumn','#5a501e','#96823c']])card"));
