#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Beach
// Looking down at the shore: waves roll in from the top, break into foam, wash up the sand and
// draw back, leaving it darker where it is wet. Amount = wave size, amount2 = how often they come.
class Beach : public Effect {
  static const int NW = 4;
  float ph[NW];          // wave progress 0..1 from the open sea to the shore, then the wash
  float* wet = nullptr;  // wetness of the sand per column
  struct Pal { Col deep, shallow, foam, sand, wetSand; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 50, 110}, {20, 190, 200}, {240, 250, 255}, {235, 210, 160}, {170, 140, 100}},  // tropical
        {{10, 30, 50}, {50, 100, 120}, {220, 230, 235}, {190, 180, 160}, {120, 110, 95}},   // atlantic
        {{40, 20, 70}, {230, 110, 90}, {255, 220, 190}, {240, 170, 110}, {160, 95, 70}},    // sunset
        {{2, 6, 20}, {20, 50, 90}, {170, 190, 230}, {60, 60, 70}, {30, 32, 44}},            // moonlit
        {{0, 30, 90}, {0, 120, 170}, {235, 245, 255}, {225, 215, 190}, {160, 150, 130}},   // mediterranean
        {{0, 40, 70}, {30, 150, 160}, {230, 240, 245}, {50, 48, 50}, {25, 24, 28}},         // black sand
        {{0, 60, 110}, {40, 200, 210}, {255, 245, 250}, {245, 195, 190}, {190, 140, 140}},  // pink sand
        {{10, 40, 60}, {90, 160, 180}, {245, 250, 255}, {200, 210, 220}, {130, 140, 155}},  // arctic
    };
    return P[i % NUM_PALETTES];
  }
  float shoreY(float x) const { return H * (0.62f + 0.05f * (noise1(x * 0.03f + 3.f) - 0.5f)); }
 public:
  ~Beach() { free(wet); }
  void release() override { free(wet); wet = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    free(wet); wet = (float*)calloc(w, sizeof(float));
    for (int i = 0; i < NW; i++) ph[i] = (float)i / NW * 1.4f;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    const float period = 9.f - 6.f * p.amount2;  // seconds per wave
    for (int i = 0; i < NW; i++) {
      ph[i] += dt * 1.4f / (NW * period);  // each wave's full cycle (in, wash) takes NW periods
      if (ph[i] >= 1.4f) ph[i] -= 1.4f;
    }
    for (int x = 0; x < W; x++) wet[x] *= expf(-dt * 0.15f);
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    const float size = 0.4f + 0.6f * p.amount;
    // how far each column is covered by the wash right now, and foam lines of the incoming waves
    for (int x = 0; x < W; x++) {
      float sy = shoreY(x + 0.5f);
      float reach = sy;  // water edge (y): above it is sea
      float crest[NW]; float foam[NW];
      for (int i = 0; i < NW; i++) {
        float q = ph[i];
        crest[i] = -100; foam[i] = 0;
        if (q < 1.f) {   // travelling in: crest line moves from the top towards the shore
          float bend = 3.f * (noise1(x * 0.05f + i * 17.f + T * 0.05f) - 0.5f);
          crest[i] = q * q * sy + bend;
          foam[i] = smoothstepf(0.55f, 0.95f, q) * size;  // breaks into foam near the shore
        } else {         // wash: runs up the sand, then back
          float u = (q - 1.f) / 0.4f;
          float run = sinf(u * 3.14159f) * H * 0.22f * size * (0.8f + 0.4f * noise1(x * 0.08f + i * 9.f));
          float edge = sy + run;
          if (edge > reach) reach = edge;
          if (run > 0.5f) wet[x] = fmaxf(wet[x], clampf((edge - sy) / (H * 0.22f), 0.f, 1.f));
          crest[i] = edge; foam[i] = (1.f - u) * size;
        }
      }
      for (int y = 0; y < H; y++) {
        float yc = y + 0.5f;
        Col c;
        if (yc < reach) {
          // water: deep at the top, shallow and clear near the shore
          float k = clampf(yc / sy, 0.f, 1.f);
          c = mix(P.deep, P.shallow, k * k);
          float ripple = noise2(x * 0.15f + T * 0.2f, yc * 0.3f - T * 0.4f);
          c = mul(c, 0.9f + 0.2f * ripple);
          if (yc > sy) {  // wash over the sand: frothy white water, brightest at the leading edge
            float fr = 0.45f + 0.35f * noise2(x * 0.35f + T * 0.3f, yc * 0.5f);
            float lead = clampf(1.f - (reach - yc) / 3.f, 0.f, 1.f);
            c = mix(mix(P.sand, P.shallow, 0.4f), P.foam, clampf(fr + 0.4f * lead, 0.f, 1.f));
          }
        } else {
          float depth = clampf((yc - sy) / (H * 0.25f), 0.f, 1.f);
          c = mix(P.wetSand, P.sand, clampf(depth * 1.2f + (1.f - wet[x]), 0.f, 1.f));
          c = mul(c, 0.94f + 0.06f * hash1(x * 131 + y * 7));  // grain
        }
        for (int i = 0; i < NW; i++) {
          float d = yc - crest[i];
          if (foam[i] > 0.01f && d > -1.5f && d < 3.5f) {
            float f = foam[i] * expf(-d * d / (d < 0 ? 0.6f : 2.5f)) * (0.6f + 0.4f * noise2(x * 0.4f, i * 3.f + T * 0.5f));
            c = mix(c, P.foam, clampf(f, 0.f, 1.f));
          }
        }
        out[y * W + x] = toRGB(c);
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(beach, fx::effect<fx::Beach>("beach", "Beach")
    .group("water", 20)
    .card(R"card(cl:['Deep water','Sand and shallows','Foam'],amt:'Wave size',amt2:'Wave frequency',pals:[['Tropical','#0032 6e'.replace(' ',''),'#14bec8'],['Atlantic','#0a1e32','#326478'],['Sunset','#281446','#e66e5a'],['Moonlit','#020614','#14325a'],['Mediterranean','#001e5a','#0078aa'],['Black sand','#323032','#1e96a0'],['Pink sand','#f5c3be','#28c8d2'],['Arctic','#5aa0b4','#c8d2dc']])card"));
