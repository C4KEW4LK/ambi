#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Beat ripples
// Rings spread out across dark water on every beat, coloured by the pitch of the moment; treble
// scatters small sparkles and the bass makes the whole surface glow. Amount = ring size,
// amount2 = sparkles.
class BeatRipples : public Effect {
  static const int MAXR = 24, MAXS = 60;
  struct Rg { float x, y, r, life, speed; Col c; };
  struct Sk { float x, y, life; Col c; };
  Rg rg[MAXR];
  Sk sk[MAXS];
  float bass = 0, skAcc = 0;
  uint32_t lastBeats = 0;
  struct Pal { Col bg, a, b; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{1, 2, 8}, {0, 0, 0}, {0, 0, 0}, true},              // rainbow
        {{0, 4, 12}, {20, 120, 255}, {150, 255, 230}, false}, // ocean
        {{6, 1, 0}, {220, 40, 0}, {255, 210, 90}, false},     // ember
        {{4, 0, 10}, {255, 0, 170}, {0, 230, 255}, false},    // neon
        {{0, 4, 1}, {20, 140, 40}, {200, 255, 120}, false},   // forest
        {{4, 2, 0}, {180, 100, 10}, {255, 240, 170}, false},  // gold
        {{0, 2, 8}, {120, 160, 255}, {240, 250, 255}, false}, // ice
        {{6, 0, 6}, {200, 30, 120}, {255, 170, 60}, false},   // sunset
    };
    return P[i % NUM_PALETTES];
  }
  Col pitchCol(const Pal& P, const AudioFrame* A) {
    // the "centre" of the spectrum: low = one end of the colours, high = the other
    float s = 0, w = 0;
    for (int i = 0; i < 64; i++) { s += A->bands[i] * i; w += A->bands[i]; }
    float t = w > 0 ? s / w / 63.f : 0.5f;
    return P.rainbow ? hueCol(t * 0.85f) : mix(P.a, P.b, t);
  }
 public:
  void reset(int w, int h) override { W = w; H = h; T = 0; for (auto& r : rg) r.life = 0; for (auto& s : sk) s.life = 0; }
  int customBase() const override { return 1; }  // custom colours recolour the Ocean palette (dark to bright)
  void step(float dt, const Params& p) override {
    T += dt;
    const AudioFrame* A = heard(p);
    const Pal& P = pal(p.palette);
    bass += ((A ? A->bass : 0.f) - bass) * fminf(1.f, dt * 10.f);
    if (A && A->beats != lastBeats) {
      lastBeats = A->beats;
      for (auto& r : rg)
        if (r.life <= 0) {
          r = {W * (0.15f + 0.7f * rng.f()), H * (0.15f + 0.7f * rng.f()), 0.f, 1.f, fminf(W, H) * (0.5f + 0.9f * p.amount), pitchCol(P, A)};
          break;
        }
    }
    for (auto& r : rg) if (r.life > 0) { r.r += r.speed * dt * 2.f; r.life -= dt * 2.f / (1.2f + 1.5f * p.amount); }
    skAcc += dt * 2.f * (A ? A->treble : 0.f) * 120.f * p.amount2;
    while (skAcc >= 1.f) {
      skAcc -= 1.f;
      for (auto& s : sk) if (s.life <= 0) { s = {rng.f() * W, rng.f() * H, 1.f, A ? pitchCol(P, A) : P.b}; break; }
    }
    for (auto& s : sk) if (s.life > 0) s.life -= dt * 2.f * 2.5f;
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    const Col glow = P.rainbow ? hueCol(T * 0.02f) : P.a;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        Col c = add(P.bg, mul(glow, 0.06f * bass * (0.7f + 0.3f * noise2(x * 0.08f + T * 0.3f, y * 0.08f))));
        for (const auto& r : rg) {
          if (r.life <= 0) continue;
          float d = sqrtf((x + 0.5f - r.x) * (x + 0.5f - r.x) + (y + 0.5f - r.y) * (y + 0.5f - r.y));
          // a bright crest with a softer one inside it
          float e = d - r.r, a = expf(-e * e * 0.6f) + 0.35f * expf(-(e + 3.f) * (e + 3.f) * 0.4f);
          c = add(c, mul(r.c, a * r.life * r.life * 0.9f));
        }
        out[y * W + x] = toRGB(c);
      }
    for (const auto& s : sk) if (s.life > 0) dot(out, W, H, s.x, s.y, 0.6f, s.c, s.life, true);
    if (!heard(p)) noMic(out, W, H, p);
  }
};

}  // namespace fx

FX_REGISTER(beatripples, fx::effect<fx::BeatRipples>("beatripples", "Beat ripples")
    .smoothSmall()
    .group("sound", 70)
    .amount2(50)
    .fixedSpeed()
    .card(R"card(sound:1,noSpeed:1,cl:['Water','Ripples','Bright ripples'],amt:'Ring size',amt2:'Sparkle (treble)',pals:[['Rainbow','#ff3c3c','#3cc8ff'],['Ocean','#1478ff','#96ffe6'],['Ember','#dc2800','#ffd25a'],['Neon','#ff00aa','#00e6ff'],['Forest','#148c28','#c8ff78'],['Gold','#b4640a','#fff0aa'],['Ice','#78a0ff','#f0faff'],['Sunset','#c81e78','#ffaa3c']])card"));
