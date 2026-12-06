#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Spectrum ring
// The spectrum as spokes round a circle that swells with the bass and flashes on the beat,
// slowly turning; sparks fly off on beats. Amount = spoke length, amount2 = turning speed,
// flag = sparks.
class SpectrumRing : public Effect {
  static const int MAXP = 120;
  struct Sp { float x, y, vx, vy, life; Col c; };
  Sp sp[MAXP];
  float val[64], bass = 0, rot = 0, flash = 0;
  uint32_t lastBeats = 0;
  struct Pal { Col bg, a, b; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{2, 1, 6}, {0, 0, 0}, {0, 0, 0}, true},             // rainbow
        {{0, 2, 8}, {30, 90, 255}, {120, 255, 240}, false},  // ocean
        {{6, 1, 0}, {200, 30, 0}, {255, 220, 90}, false},    // ember
        {{4, 0, 8}, {255, 0, 160}, {0, 230, 255}, false},    // neon
        {{0, 3, 0}, {30, 160, 40}, {220, 255, 100}, false},  // forest
        {{3, 2, 0}, {190, 110, 0}, {255, 245, 170}, false},  // gold
        {{3, 0, 6}, {110, 30, 230}, {255, 150, 240}, false}, // violet
        {{0, 1, 5}, {120, 170, 255}, {240, 250, 255}, false},// ice
    };
    return P[i % NUM_PALETTES];
  }
 public:
  void reset(int w, int h) override { W = w; H = h; T = 0; for (auto& s : sp) s.life = 0; for (int i = 0; i < 64; i++) val[i] = 0; }
  int customBase() const override { return 1; }  // custom colours recolour the Ocean palette (dark to bright)
  void step(float dt, const Params& p) override {
    T += dt;
    const AudioFrame* A = heard(p);
    float src[64];
    for (int i = 0; i < 64; i++) src[i] = A ? A->bands[i] : 0.f;
    follow(val, src, 64, dt, 0.08f);
    bass += ((A ? A->bass : 0.f) - bass) * fminf(1.f, dt * 12.f);
    rot += dt * (0.05f + 1.2f * p.amount2);
    flash *= expf(-dt / 0.1f);
    const Pal& P = pal(p.palette);
    if (A && A->beats != lastBeats) {
      lastBeats = A->beats; flash = 1.f;
      if (p.flag) {
        const float r = fminf(W, H) * 0.25f;
        for (int k = 0; k < 18; k++)
          for (auto& s : sp)
            if (s.life <= 0) {
              float a = rng.f() * 6.2832f, v = fminf(W, H) * (0.6f + 0.8f * rng.f());
              s = {W * 0.5f + cosf(a) * r, H * 0.5f + sinf(a) * r, cosf(a) * v, sinf(a) * v, 1.f,
                   P.rainbow ? hueCol(rng.f()) : mix(P.a, P.b, rng.f())};
              break;
            }
      }
    }
    for (auto& s : sp)
      if (s.life > 0) { s.x += s.vx * dt; s.y += s.vy * dt; s.vx *= expf(-dt * 1.5f); s.vy *= expf(-dt * 1.5f); s.life -= dt * 1.2f; }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    const float S = fminf(W, H), cx = W * 0.5f, cy = H * 0.5f;
    const float r0 = S * (0.16f + 0.08f * bass + 0.04f * flash);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        float d = sqrtf((x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - cy) * (y + 0.5f - cy));
        Col c = P.bg;
        // the disc: glows with the bass, flashes on the beat
        Col core = P.rainbow ? hueCol(T * 0.03f) : P.b;
        float in = clampf(r0 - d + 0.5f, 0.f, 1.f), rim = expf(-(d - r0 + 0.5f) * (d - r0 + 0.5f) * 1.5f);
        c = add(c, mul(core, in * (0.04f + 0.12f * bass + 0.25f * flash) + rim * (0.35f + 0.6f * flash) +
                                 0.2f * flash * expf(-fmaxf(0.f, d - r0) / (S * 0.1f))));
        out[y * W + x] = toRGB(c);
      }
    if (!heard(p)) { noMic(out, W, H, p); return; }
    const float len = S * (0.12f + 0.3f * p.amount);
    for (int j = 0; j < 128; j++) {
      int bi = j < 64 ? j : 127 - j;  // mirrored, so the ring is symmetric
      float a = rot + j / 128.f * 6.2832f, v = val[bi];
      float c = cosf(a), s = sinf(a);
      Col col = P.rainbow ? hueCol(bi / 64.f * 0.8f + T * 0.02f) : mix(P.a, P.b, v);
      softLine(out, W, H, cx + c * r0, cy + s * r0, cx + c * (r0 + 0.5f + v * len), cy + s * (r0 + 0.5f + v * len), col, 0.9f);
    }
    for (const auto& s : sp) if (s.life > 0) dot(out, W, H, s.x, s.y, 0.6f, s.c, s.life, true);
  }
};

}  // namespace fx

FX_REGISTER(specring, fx::effect<fx::SpectrumRing>("specring", "Spectrum ring")
    .group("sound", 40)
    .amount2(20)
    .flag(1)
    .fixedSpeed()
    .card(R"card(sound:1,noSpeed:1,tog2:'Sparks on the beat',cl:['Background','Spokes','Bright spokes'],amt:'Spoke length',amt2:'Turning speed',pals:[['Rainbow','#ff3c3c','#3cc8ff'],['Ocean','#1e5aff','#78fff0'],['Ember','#c81e00','#ffdc5a'],['Neon','#ff00a0','#00e6ff'],['Forest','#1ea028','#dcff64'],['Gold','#be6e00','#fff5aa'],['Violet','#6e1ee6','#ff96f0'],['Ice','#78aaff','#f0faff']])card"));
