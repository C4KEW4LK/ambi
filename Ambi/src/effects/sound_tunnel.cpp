#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Sound tunnel
// Rings fly towards you, each shaped by the spectrum at the moment it was made. Amount = speed,
// amount2 = how much the sound bends them, flag = spin.
class Tunnel : public Effect {
  static const int MAXR = 36, NS = 32;
  struct Ring { float z, rot; float s[NS]; Col c; bool on; };
  Ring* rg = nullptr;  // on the heap (PSRAM)
  float acc = 0, spin = 0, bass = 0;
  Span<Ring> rings() const { return {rg, MAXR}; }
  struct Pal { Col a, b; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {{{0, 0, 0}, {0, 0, 0}, true}, {{0, 80, 255}, {0, 255, 200}, false}, {{255, 40, 0}, {255, 220, 60}, false}, {{255, 0, 180}, {120, 0, 255}, false}, {{20, 160, 40}, {220, 255, 80}, false}, {{200, 110, 0}, {255, 240, 160}, false}, {{120, 180, 255}, {240, 250, 255}, false}, {{230, 40, 100}, {255, 170, 50}, false}};
    return P[i % NUM_PALETTES];
  }
 public:
  ~Tunnel() { free(rg); }
  void release() override { free(rg); rg = nullptr; }
  void reset(int w, int h) override { W = w; H = h; T = 0; if (!rg) rg = (Ring*)malloc(sizeof(Ring) * MAXR); for (auto& r : rings()) r.on = false; }
  int customBase() const override { return 1; }  // custom colours recolour the Ocean palette (dark to bright)
  void step(float dt, const Params& p) override {
    T += dt;
    if (!rg) return;
    const float real = dt * 2.f;
    const AudioFrame* A = heard(p);
    const Pal& P = pal(p.palette);
    bass += ((A ? A->bass : 0.f) - bass) * fminf(1.f, real * 8.f);
    const float speed = (0.25f + 0.6f * p.amount) * (1.f + 1.2f * bass);
    if (p.flag) spin += real * (0.3f + bass);
    acc += real * (6.f + 10.f * p.amount);
    while (acc >= 1.f) {
      acc -= 1.f;
      for (auto& r : rings())
        if (!r.on) {
          r.on = true; r.z = 4.f; r.rot = spin;
          for (int k = 0; k < NS; k++) {
            // mirrored round the ring: low notes at the bottom, high at the top
            float t = fabsf((float)k / NS * 2.f - 1.f);
            r.s[k] = A ? bandAt(A->bands, 1.f - t) : 0.f;
          }
          float lv = A ? A->level : 0.f;
          r.c = P.rainbow ? hueCol(T * 0.05f + lv * 0.3f) : mix(P.a, P.b, lv);
          break;
        }
    }
    for (auto& r : rings()) if (r.on) { r.z -= real * speed; if (r.z < 0.15f) r.on = false; }
  }
  void draw(RGB* out, const Params& p) override {
    for (int i = 0; i < W * H; i++) out[i] = {0, 0, 0};
    const float cx = W * 0.5f, cy = H * 0.5f, R0 = fminf(W, H) * 0.32f;
    // far rings first
    int order[MAXR], n = 0;
    for (int i = 0; rg && i < MAXR; i++) if (rg[i].on) order[n++] = i;
    for (int i = 1; i < n; i++) for (int j = i; j > 0 && rg[order[j]].z > rg[order[j - 1]].z; j--) { int t = order[j]; order[j] = order[j - 1]; order[j - 1] = t; }
    for (int k = 0; k < n; k++) {
      const Ring& r = rg[order[k]];
      const float sc = 1.f / r.z, a = clampf((4.f - r.z) / 1.2f, 0.f, 1.f) * clampf(r.z / 0.4f, 0.f, 1.f);
      float px = 0, py = 0;
      for (int i = 0; i <= NS; i++) {
        int j = i % NS;
        float ang = (float)j / NS * 6.2832f + r.rot + 1.5708f;
        float rad = R0 * sc * (1.f + p.amount2 * 0.9f * r.s[j]);
        float x = cx + cosf(ang) * rad * (W > H ? 1.4f : 1.f), y = cy + sinf(ang) * rad * (W > H ? 1.f : 1.4f);
        if (i) softLine(out, W, H, px, py, x, y, r.c, a * 0.9f);
        px = x; py = y;
      }
    }
    if (!heard(p)) noMic(out, W, H, p);
  }
};

}  // namespace fx

FX_REGISTER(tunnel, fx::effect<fx::Tunnel>("tunnel", "Sound tunnel")
    .smoothSmall()
    .group("sound", 90)
    .amount(40)
    .amount2(50)
    .flag(1)
    .fixedSpeed()
    .card(R"card(sound:1,noSpeed:1,tog2:'Spin',cl:['Background','Rings','Bright rings'],amt:'Speed',amt2:'Shape from the sound',pals:[['Rainbow','#ff3c3c','#3cc8ff'],['Ocean','#0050ff','#00ffc8'],['Fire','#ff2800','#ffdc3c'],['Violet','#ff00b4','#7800ff'],['Forest','#14a028','#dcff50'],['Gold','#c86e00','#fff0a0'],['Ice','#78b4ff','#f0faff'],['Sunset','#e62864','#ffaa32']])card"));
