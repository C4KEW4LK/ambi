#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Waterfall
// A waterfall pouring down a cliff (from the top of the panel) into a pool, round rocks: streaky falling water that speeds up as it
// drops, churning foam at the base, mist drifting up, spray and ripples. Amount = width,
// amount2 = mist.
class Waterfall : public Effect {
  static const int MAXS = 70;
  uint8_t* rock = nullptr;  // rock texture, 0..255
  struct Sp { float x, y, vx, vy, life; };
  Sp sp[MAXS];
  static const int NR = 7;
  struct Rock { float u, k, s; };  // across the fall (-1..1 of its half-width), down it (0 lip .. 1 pool), size
  Rock rocks[NR];
  struct Pal { Col sky0, sky1, rock0, rock1, moss, water, fall, foam, mist; bool glow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{110, 160, 225}, {200, 225, 245}, {40, 36, 34}, {120, 112, 100}, {60, 120, 40}, {20, 70, 105}, {215, 235, 250}, {250, 252, 255}, {230, 240, 250}, false},  // day
        {{2, 4, 14}, {16, 26, 52}, {8, 10, 16}, {40, 46, 62}, {20, 40, 40}, {6, 18, 40}, {120, 150, 200}, {170, 195, 230}, {110, 130, 170}, false},               // moonlit
        {{150, 200, 170}, {210, 235, 210}, {20, 34, 28}, {70, 90, 70}, {60, 170, 60}, {10, 90, 80}, {200, 245, 230}, {240, 255, 250}, {210, 240, 225}, false},      // jungle
        {{30, 4, 2}, {80, 20, 8}, {14, 8, 8}, {50, 34, 30}, {255, 90, 10}, {180, 40, 0}, {255, 190, 60}, {255, 240, 160}, {90, 40, 30}, true},                    // lava
        {{60, 40, 100}, {240, 150, 110}, {30, 20, 22}, {90, 70, 60}, {60, 90, 40}, {40, 40, 80}, {230, 180, 170}, {255, 230, 210}, {220, 170, 160}, false},       // sunset
        {{120, 160, 210}, {210, 220, 230}, {40, 32, 28}, {120, 100, 85}, {190, 90, 30}, {20, 60, 80}, {210, 225, 235}, {250, 250, 255}, {225, 230, 235}, false}, // autumn
        {{150, 190, 230}, {225, 240, 250}, {70, 80, 95}, {170, 180, 195}, {120, 140, 150}, {30, 110, 140}, {220, 245, 255}, {255, 255, 255}, {230, 245, 250}, false}, // glacier
        {{1, 2, 8}, {6, 10, 24}, {6, 8, 12}, {24, 30, 40}, {20, 60, 60}, {0, 60, 80}, {40, 220, 255}, {180, 255, 255}, {20, 90, 120}, true},                     // glowing
    };
    return P[i % NUM_PALETTES];
  }
  // the fall pours from the top edge of the panel (no sky or river above it)
  float lipY() const { return 0.f; }
  float poolY() const { return H * (W > H ? 0.76f : 0.8f); }
  float topY() const { return 0.f; }
 public:
  ~Waterfall() { free(rock); }
  void release() override { free(rock); rock = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    free(rock);
    rock = (uint8_t*)malloc(w * h);
    for (int y = 0; y < h; y++)
      for (int x = 0; x < w; x++) {
        // blocky strata: stretched noise plus cracks
        float n = fbm2(x * 0.09f, y * 0.22f, 3) * 0.7f + noise2(x * 0.35f, y * 0.35f) * 0.3f;
        float crack = fabsf(noise2(x * 0.12f + 7.f, y * 0.12f) - 0.5f);
        n = n * (0.6f + 0.4f * smoothstepf(0.f, 0.06f, crack));
        rock[y * w + x] = (uint8_t)(clampf(n, 0.f, 1.f) * 255.f);
      }
    for (auto& s : sp) s.life = 0;
    for (int i = 0; i < NR; i++)  // rocks spread across and down the fall; the last two sit where it lands
      rocks[i] = {(i % 2 ? 1.f : -1.f) * (0.15f + 0.7f * rng.f()), i < NR - 2 ? 0.18f + 0.65f * rng.f() : 0.97f, 0.7f + 0.6f * rng.f()};
  }
  // half-width of the fall at the lip: a narrow ribbon .. the whole panel (default about as before)
  float baseHW(float amount) const { return W * (0.07f + 0.06f * amount + 0.43f * amount * amount * amount); }
  float halfW(float y, float amount) const {
    float hw = baseHW(amount);
    float k = (y - lipY()) / (poolY() - lipY());
    return hw * (1.f + 0.18f * clampf(k, 0.f, 1.f)) + 1.2f * (noise1(y * 0.2f - T * 3.f) - 0.5f);
  }
  void step(float dt, const Params& p) override {
    T += dt;
    const float cx = W * 0.5f, hw = baseHW(p.amount);
    for (auto& s : sp) {
      if (s.life > 0) {
        s.life -= dt; s.vy += H * 1.2f * dt; s.x += s.vx * dt; s.y += s.vy * dt;
        if (s.y > poolY() + 2.f && s.vy > 0) s.life = 0;
      } else if (rng.f() < dt * 6.f) {
        s.x = cx + (rng.f() * 2.f - 1.f) * hw; s.y = poolY();
        s.vx = (s.x - cx) / hw * W * 0.12f + (rng.f() - 0.5f) * W * 0.05f;
        s.vy = -H * (0.25f + 0.35f * rng.f()); s.life = 0.4f + rng.f() * 0.5f;
      }
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    const float cx = W * 0.5f, ly = lipY(), py = poolY(), ty = topY();
    const float mistAmt = p.amount2;
    for (int y = 0; y < H; y++) {
      const float hwY = halfW(y, p.amount);
      // river above the lip narrows into the distance
      const float rw = baseHW(p.amount) * (0.35f + 0.65f * clampf((y - ty) / (ly - ty), 0.f, 1.f));
      for (int x = 0; x < W; x++) {
        Col c;
        const float dx = x + 0.5f - cx;
        const float r = rock[y * W + x] / 255.f;
        Col rk = mix(P.rock0, P.rock1, r);
        if (y < ty) {
          c = mix(P.sky0, P.sky1, (float)y / ty);
        } else if (y < ly) {  // ground above the lip: mossy top with the river in it
          if (fabsf(dx) < rw) {
            float fl = noise2(dx * 0.4f, (y - T * 6.f) * 0.5f);
            c = mix(P.water, P.fall, 0.25f + 0.4f * fl * ((y - ty) / (ly - ty)));
          } else {
            c = mix(rk, P.moss, 0.55f * smoothstepf(0.3f, 0.7f, noise2(x * 0.2f, y * 0.3f)));
            if (P.glow) c = add(mul(rk, 0.6f), mul(P.moss, 0.6f * smoothstepf(0.62f, 0.75f, r)));  // glowing cracks
          }
          if (y < ty + 1.5f) c = mix(c, P.sky1, 0.4f);
        } else if (y < py + 2) {  // cliff face and the falling water
          float edge = hwY - fabsf(dx);
          if (edge > -0.5f) {
            float k = (y - ly) / (py - ly);                // 0 at the lip .. 1 at the pool
            float tof = sqrtf(fmaxf(0.f, k));              // time of flight: water speeds up as it falls
            float st = noise2(dx * 0.75f + 13.f, (tof * 6.f - T * 2.2f) * 4.f);
            float st2 = noise2(dx * 1.6f, (tof * 6.f - T * 2.2f) * 7.f);
            float bright = 0.45f + 0.4f * st + 0.2f * st2 + 0.25f * k;
            c = mix(P.water, P.fall, clampf(bright, 0.f, 1.f));
            if (k < 0.08f) c = mix(c, P.water, 0.5f * (1.f - k / 0.08f));  // glassy lip
            c = mix(c, P.foam, clampf((0.5f - edge) * 0.4f + 0.15f, 0.f, 0.5f) * (edge < 1.5f));
            c = mix(rk, c, clampf(edge + 0.5f, 0.f, 1.f));
          } else {
            // wet, darker rock beside the fall
            float wetK = expf(edge / (W * 0.05f));
            c = mul(rk, 1.f - 0.4f * wetK);
            if (P.glow) c = add(c, mul(P.moss, 0.5f * smoothstepf(0.66f, 0.8f, r)));
            c = add(c, mul(P.fall, 0.12f * wetK));
          }
        } else {  // pool
          float d = (y - py) / (H - py + 1.f);
          c = mix(P.water, mul(P.water, 0.55f), d);
          float rip = fsin(fabsf(dx) * 0.55f - T * 4.f + noise1(y * 0.7f) * 3.f) * 0.5f + 0.5f;
          c = add(c, mul(P.fall, 0.18f * rip * expf(-fabsf(dx) / (W * 0.3f)) * (1.f - d)));
          if (fabsf(dx) < hwY + 2.f) c = mix(c, P.fall, 0.5f * (1.f - d) * clampf(hwY + 2.f - fabsf(dx), 0.f, 1.f));  // reflection
        }
        // churning foam where it lands
        float fy = fabsf(y - py);
        if (fy < 5.f) {
          float fw = hwY * 1.35f + 2.f;
          if (fabsf(dx) < fw) {
            float f = noise2(dx * 0.35f + T * 1.3f, y * 0.6f - T * 3.f) * (1.f - fy / 5.f) * clampf(fw - fabsf(dx), 0.f, 1.f);
            c = mix(c, P.foam, clampf(f * 1.4f, 0.f, 1.f));
          }
        }
        // rocks in the fall: water piles up white on their tops, a darker parted wake below them
        if (y > ly) {
          const float rs = fminf(H * 0.055f, baseHW(p.amount) * 0.45f + 1.5f);
          for (int ri = 0; ri < NR; ri++) {
            const Rock& rk_ = rocks[ri];
            const float ry = ly + rk_.k * (py - ly), rx = cx + rk_.u * halfW(ry, p.amount) * 0.85f;
            const float ax = rs * rk_.s * 1.7f, ay = rs * rk_.s * 0.8f;  // wide, flattish ledges
            const float ex0 = (x + 0.5f - rx) / ax, ey0 = (y + 0.5f - ry) / ay;
            if (ex0 * ex0 + ey0 * ey0 > 3.5f) continue;
            // a broken outline: the radius wanders with the angle, flatter on top
            const float ang = atan2f(ey0, ex0);
            const float rr = (1.f + 0.45f * (noise1(ang * 1.7f + ri * 9.3f) - 0.5f)) * (ey0 < 0.f ? 0.85f : 1.f);
            const float ex = ex0 / rr, ey = ey0 / rr, d2 = ex * ex + ey * ey;
            if (d2 < 1.f) {  // the rock (the cliff's own stone), lit from above, wet and dark underneath
              const float sh = clampf(0.75f - 0.5f * ey + 0.2f * (r - 0.5f), 0.25f, 1.15f);
              Col rc = mul(mix(rk, P.rock1, 0.25f), sh);
              const float cov = clampf((1.f - sqrtf(d2)) * ay * rr + 0.5f, 0.f, 1.f);
              c = mix(c, rc, cov);
              if (ey < -0.4f) c = mix(c, P.foam, 0.45f * smoothstepf(-0.4f, -0.95f, ey) * (0.6f + 0.4f * noise2(x * 0.5f, T * 4.f)));  // spray on top
            } else if (fabsf(ex) < 1.1f && ey < -0.7f && ey > -1.6f) {  // white water piling onto it
              c = mix(c, P.foam, 0.6f * (1.f - fabsf(ex) / 1.1f) * (0.5f + 0.5f * noise2(x * 0.6f, (y - T * 20.f) * 0.5f)));
            } else if (fabsf(ex) < 1.f && ey > 0.f && ey < 4.f && y < py) {  // wake: water parted round it, foamy edges
              const float wk = (1.f - ey / 4.f);
              c = mix(c, mul(P.water, 0.8f), 0.45f * wk * (1.f - ex * ex));
              c = mix(c, P.foam, 0.35f * wk * smoothstepf(0.6f, 0.95f, fabsf(ex)));
            }
          }
        }
        // mist rising from the base
        if (mistAmt > 0.f && y < py + 4 && y > ly) {
          float up = (py - y) / (py - ly);
          float m = fbm2(dx * 0.07f, y * 0.1f + T * 0.7f, 2) * expf(-up * 2.5f) * expf(-fabsf(dx) / (hwY * 2.5f + 4.f));
          c = mix(c, P.mist, clampf(m * mistAmt * 1.6f, 0.f, 0.8f));
        }
        out[y * W + x] = toRGB(c);
      }
    }
    for (const auto& s : sp) if (s.life > 0) splat4(out, W, H, s.x, s.y, P.foam, clampf(s.life * 2.f, 0.f, 0.8f));
  }
};

}  // namespace fx

FX_REGISTER(waterfall, fx::effect<fx::Waterfall>("waterfall", "Waterfall")
    .group("water", 50)
    .amount2(50)
    .card(R"card(cl:['Rock','Water','Foam and mist'],amt:'Width',amt2:'Mist',pals:[['Day','#145a8c','#d7ebfa'],['Moonlit','#061228','#7896c8'],['Jungle','#0a5a50','#3caa3c'],['Lava','#b42800','#ffbe3c'],['Sunset','#3c2864','#f0966e'],['Autumn','#be5a1e','#d2e1eb'],['Glacier','#466e8c','#dcf5ff'],['Glowing','#003c50','#28dcff']])card"));
