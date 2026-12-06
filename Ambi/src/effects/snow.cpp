#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Snowfall
class Snow : public Effect {
  static const int MAXF = 220;
  struct Flake { float x, y, z, ph; };
  Flake fl[MAXF];
  // settled snow (flag): height per column; builds up, drifts smooth, melts away when deep
  float* pile = nullptr;
  bool melting = false;
  struct Pal { Col top, bottom, flake; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 2, 10}, {10, 22, 50}, {230, 240, 255}},   // night
        {{6, 2, 18}, {40, 18, 60}, {240, 230, 255}},   // twilight
        {{20, 6, 20}, {80, 30, 50}, {255, 235, 240}},  // dawn
        {{0, 6, 6}, {6, 30, 24}, {230, 255, 245}},     // forest
        {{30, 34, 40}, {80, 86, 95}, {255, 255, 255}},  // grey day
        {{6, 2, 0}, {50, 20, 6}, {255, 240, 215}},      // warm glow
        {{0, 0, 0}, {0, 6, 14}, {150, 210, 255}},       // blue flakes
        {{2, 0, 6}, {16, 4, 24}, {255, 220, 140}},      // gold
    };
    return P[i % NUM_PALETTES];
  }
  void spawn(Flake& f, bool anywhere) {
    f.x = rng.f() * W; f.y = anywhere ? rng.f() * H : -2.f; f.z = rng.f(); f.ph = rng.f() * 6.28f;
  }
 public:
  ~Snow() { free(pile); }
  void release() override { free(pile); pile = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; melting = false;
    free(pile); pile = (float*)calloc(w, sizeof(float));
    for (auto& f : fl) spawn(f, true);
  }
  void step(float dt, const Params& p) override {
    T += dt;
    int n = 40 + (int)(p.amount * (MAXF - 40));
    for (int i = 0; i < n; i++) {
      Flake& f = fl[i];
      float sp = H * (0.04f + 0.10f * f.z);
      f.y += sp * dt;
      // side-to-side sway (amount2): 0 = straight down, 0.3 = the original gentle drift, 1 = big swings
      const float sway = p.amount2 / 0.3f;
      f.x += fsin(T * (0.6f + f.z) + f.ph) * (2.f + 4.f * f.z) * sway * dt;
      if (f.x < 0) f.x += W;
      if (f.x >= W) f.x -= W;
      int cx = (int)f.x;
      if (cx >= W) cx = W - 1;
      // settled snow: near flakes land on the layer and add to it (spread over neighbouring columns)
      if (p.flag && !melting && f.z > 0.35f && f.y >= H - pile[cx]) {
        float add = 0.5f + 1.0f * f.z;  // builds a visible layer in a minute or two
        for (int d = -2; d <= 2; d++) {
          int x = (cx + d + W) % W;
          pile[x] += add * (d == 0 ? 0.4f : (d == 1 || d == -1 ? 0.2f : 0.1f));
        }
        spawn(f, false);
        continue;
      }
      if (f.y > H + 2) spawn(f, false);
    }
    if (p.flag) {
      // settle into soft drifts: a little smoothing between neighbouring columns
      float maxH = 0;
      for (int x = 0; x < W; x++) {
        float l = pile[(x + W - 1) % W], r = pile[(x + 1) % W];
        pile[x] += ((l + r) * 0.5f - pile[x]) * fminf(1.f, dt * 0.8f);
        if (pile[x] > maxH) maxH = pile[x];
      }
      // when it gets deep it melts away, then builds up again
      if (!melting && maxH > H * 0.28f) melting = true;
      if (melting) {
        for (int x = 0; x < W; x++) pile[x] = fmaxf(0.f, pile[x] - dt * H * 0.012f);
        if (maxH < 0.3f) melting = false;
      }
    } else {
      for (int x = 0; x < W; x++) pile[x] = 0;
      melting = false;
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int y = 0; y < H; y++) {
      Col c = mix(P.top, P.bottom, (float)y / H);
      for (int x = 0; x < W; x++) out[y * W + x] = toRGB(c);
    }
    int n = 40 + (int)(p.amount * (MAXF - 40));
    for (int i = 0; i < n; i++) {
      const Flake& f = fl[i];
      float r = 0.2f + 0.7f * f.z * f.z;
      dot(out, W, H, f.x, f.y, r, P.flake, 0.25f + 0.75f * f.z, false);
    }
    if (p.flag) {
      // the settled layer: bright soft top edge, a little bluer and darker deeper down
      for (int x = 0; x < W; x++) {
        float top = H - pile[x];
        for (int y = (int)top; y < H; y++) {
          if (y < 0) continue;
          float cover = clampf(y + 1.f - top, 0.f, 1.f);
          float depth = (y + 0.5f) - top;
          Col c = mix(P.flake, mix(P.flake, P.bottom, 0.35f), clampf(depth / 10.f, 0.f, 1.f));
          c = mul(c, 0.82f + 0.18f * expf(-depth * 0.6f));
          blendPx(out, W, H, x, y, c, cover);
        }
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(snow, fx::effect<fx::Snow>("snow", "Snowfall")
    .group("nature", 10)
    .flag(1)
    .psram()
    .card(R"card(tog2:'Settled snow',cl:['Sky','Distant snow','Snowflakes'],amt:'Snowfall',amt2:'Sway',pals:[['Night','#00020a','#aabee6'],['Twilight','#060212','#b4a0dc'],['Dawn','#140614','#e6bec8'],['Forest','#000606','#aad2c8'],['Grey day','#505660','#ffffff'],['Warm glow','#321406','#fff0d7'],['Blue flakes','#00060e','#96d2ff'],['Gold','#100418','#ffdc8c']])card"));
