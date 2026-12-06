#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Particle fountain (sound)
// Jets of sparks thrown up by the music: the louder, the higher; beats fire bursts. Amount = jets,
// amount2 = trails, flag = bursts on the beat.
class Fountain : public Effect {
  static const int MAXP = 700;
  struct Pt { float x, y, vx, vy, life; Col c; };
  Pt* pt = nullptr;  // on the heap (PSRAM)
  float* cv = nullptr;
  float acc = 0;
  uint32_t lastBeats = 0;
  Span<Pt> pts() const { return {pt, MAXP}; }
  struct Pal { Col a, b; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {{{0, 0, 0}, {0, 0, 0}, true}, {{20, 120, 255}, {170, 255, 255}, false}, {{255, 60, 0}, {255, 230, 120}, false}, {{255, 0, 160}, {0, 230, 255}, false}, {{30, 160, 40}, {200, 255, 140}, false}, {{120, 40, 255}, {255, 170, 240}, false}, {{200, 140, 20}, {255, 245, 190}, false}, {{150, 160, 190}, {255, 255, 255}, false}};
    return P[i % NUM_PALETTES];
  }
  // custom colours: left, middle and right of the spray (jets and sparks shade through them)
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override {
    const Pal& P = pal(i);
    for (int k = 0; k < 3; k++) putCol(rgb, k, P.rainbow ? hueCol(k * 0.42f) : mix(P.a, P.b, k * 0.5f));
    putCol(rgb, 3, {0, 0, 0});
  }
  void emit(float x, float speed, float spread, Col c) {
    for (auto& q : pts())
      if (q.life <= 0) {
        float a = -1.5708f + (rng.f() - 0.5f) * spread;
        float v = speed * (0.85f + 0.3f * rng.f());
        q = {x, (float)H, cosf(a) * v, sinf(a) * v, 1.f, c};
        return;
      }
  }
 public:
  ~Fountain() { release(); }
  void release() override { free(cv); free(pt); cv = nullptr; pt = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; release();
    pt = (Pt*)calloc(MAXP, sizeof(Pt));
    cv = (float*)calloc(3 * W * H, sizeof(float));
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!cv || !pt) return;
    const float real = dt * 2.f;
    const AudioFrame* A = heard(p);
    const Pal& P = pal(p.palette);
    static const int NJ[3] = {1, 3, 5};
    const int nj = NJ[optIndex(p.amount, 3)];
    const float g = H * 2.2f;
    auto colour = [&](float t) {
      if (p.direct) { t = clampf(t, 0.f, 1.f); return t < 0.5f ? mix(directCol(p, 0), directCol(p, 1), t * 2.f) : mix(directCol(p, 1), directCol(p, 2), t * 2.f - 1.f); }
      return P.rainbow ? hueCol(t * 0.85f + T * 0.02f) : mix(P.a, P.b, t);
    };
    if (A) {
      // a steady spray from each jet, its height from that part of the spectrum
      acc += real * (40.f + 500.f * A->level);
      while (acc >= 1.f) {
        acc -= 1.f;
        int j = (int)(rng.f() * nj) % nj;
        float lo = (float)j / nj, v = bandAt(A->bands, lo * 0.7f + 0.05f + rng.f() * 0.7f / nj);
        float hgt = H * (0.15f + 0.85f * v);
        emit(W * (j + 0.5f) / nj, sqrtf(2.f * g * hgt), 0.25f, colour(lo + rng.f() * 0.2f));
      }
      if (p.flag && A->beats != lastBeats) {
        lastBeats = A->beats;
        float hgt = H * (0.8f + 0.3f * A->bass);
        for (int k = 0; k < 70; k++) {
          int j = (int)(rng.f() * nj) % nj;
          emit(W * (j + 0.5f) / nj, sqrtf(2.f * g * hgt), 0.7f, colour(rng.f()));
        }
      }
    }
    const float keep = expf(-real / (0.03f + 0.5f * p.amount2 * p.amount2));
    for (int i = 0; i < 3 * W * H; i++) cv[i] *= keep;
    for (auto& q : pts()) {
      if (q.life <= 0) continue;
      q.vy += g * real; q.x += q.vx * real; q.y += q.vy * real;
      q.life -= real * 0.45f;
      if (q.y > H + 1) q.life = 0;
      int xi = (int)q.x, yi = (int)q.y;
      if (xi >= 0 && yi >= 0 && xi < W && yi < H) {
        float* o = cv + 3 * (yi * W + xi);
        float a = q.life;
        o[0] += q.c.r * a; o[1] += q.c.g * a; o[2] += q.c.b * a;
      }
    }
  }
  void draw(RGB* out, const Params& p) override {
    for (int i = 0; i < W * H; i++) {
      if (!cv) { out[i] = {0, 0, 0}; continue; }
      const float* o = cv + 3 * i;
      out[i] = toRGB({255.f * (1.f - expf(-o[0] / 200.f)), 255.f * (1.f - expf(-o[1] / 200.f)), 255.f * (1.f - expf(-o[2] / 200.f))});
    }
    for (const auto& q : pts()) if (q.life > 0) blendPx(out, W, H, (int)q.x, (int)q.y, add(q.c, {60, 60, 60}), q.life);
    if (!heard(p)) noMic(out, W, H, p);
  }
};

}  // namespace fx

FX_REGISTER(fountain, fx::effect<fx::Fountain>("fountain", "Spark fountain")
    .group("sound", 80)
    .amount2(40)
    .flag(1)
    .fixedSpeed()
    .card(R"card(sound:1,noSpeed:1,tog2:'Bursts on the beat',cc:['Left of the spray','Middle','Right of the spray'],cl:['Background','Sparks','Bright sparks'],amt:'Jets',amtOpts:['1','3','5'],amt2:'Trails',pals:[['Rainbow','#ff3c3c','#3cc8ff'],['Water','#1478ff','#aaffff'],['Fire','#ff3c00','#ffe678'],['Neon','#ff00a0','#00e6ff'],['Forest','#1ea028','#c8ff8c'],['Violet','#7828ff','#ffaaf0'],['Gold','#c88c14','#fff5be'],['Silver','#96a0be','#ffffff']])card"));
