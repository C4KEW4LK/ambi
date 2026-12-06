#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Fire
class Fire : public Effect {
  float* heat = nullptr;  // (H + 1) rows, last row is the hidden fuel row
  float* prev = nullptr;  // the previous step, so frames between steps can be blended (smooth when slowed down)
  float* coolMap = nullptr;  // precomputed cooling factor, CM rows that tile seamlessly (scrolls up)
  static const int CM = 256;
  float rnd[1024];           // random factors 0.5..1.5 (cheaper than a random number per pixel)
  RGB lut[256];              // palette gradient, rebuilt when the palette changes
  int lutPal = -1;
  float acc = 0;

  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][6] = {
        {{0, 0, 0}, {110, 8, 0}, {215, 45, 0}, {255, 125, 0}, {255, 205, 60}, {255, 250, 200}},   // wood fire
        {{0, 0, 0}, {0, 0, 70}, {15, 40, 200}, {60, 140, 255}, {170, 220, 255}, {255, 255, 255}}, // gas
        {{0, 0, 0}, {0, 40, 0}, {15, 140, 10}, {110, 225, 40}, {210, 255, 140}, {250, 255, 230}}, // copper green
        {{0, 0, 0}, {40, 0, 60}, {130, 0, 170}, {225, 50, 215}, {255, 160, 240}, {255, 240, 255}}, // purple
        {{0, 0, 0}, {80, 40, 0}, {190, 110, 0}, {255, 190, 20}, {255, 235, 120}, {255, 255, 230}},  // gold
        {{0, 0, 0}, {70, 0, 25}, {190, 20, 80}, {255, 80, 140}, {255, 170, 210}, {255, 240, 250}},  // rose
        {{0, 0, 0}, {0, 40, 40}, {0, 130, 130}, {30, 210, 200}, {150, 255, 240}, {240, 255, 255}},  // teal
        {{0, 0, 0}, {40, 40, 50}, {110, 110, 130}, {180, 185, 210}, {230, 235, 250}, {255, 255, 255}}, // white
    };
    return P[i % NUM_PALETTES];
  }

  float scroll = 0;
  void update(const Params& p) {
    // fuel row: bright with slowly moving hot spots so flames form tongues
    for (int x = 0; x < W; x++) {
      float base = 0.75f + 0.25f * noise2(x * 0.13f, T * 0.6f);
      heat[H * W + x] = clampf(base * (0.85f + 0.15f * rng.f()), 0.f, 1.f);
    }
    float hf = 0.30f + 0.65f * p.amount;     // flame height as fraction of panel
    float avgDecay = 1.1f / (hf * H);
    const int ro = (int)(rng.next() & 511);   // a new random offset each step
    scroll += 1.f;                            // cooling map moves up with the flames
    if (scroll >= CM) scroll -= CM;
    for (int y = 0; y < H; y++) {
      float* dst = heat + y * W;
      const float* src = heat + (y + 1) * W;
      const float* src2 = heat + (y + 2 <= H ? y + 2 : H) * W;
      const float* cm = coolMap + (((int)scroll + y) % CM) * W;
      const float* rr = rnd + ((ro + y * 37) & 511);  // 512 window into the 1024 table
      for (int x = 0; x < W; x++) {
        int xl = x > 0 ? x - 1 : 0, xr = x < W - 1 ? x + 1 : W - 1;
        float v = (src[xl] + 5.f * src[x] + src[xr] + 2.f * src2[x]) * 0.111f;
        // Hugo Elias style cooling map: patchy cooling carves the flame tongues
        v -= avgDecay * cm[x] * rr[x & 511];
        dst[x] = v > 0 ? v : 0;
      }
    }
  }

 public:
  void react(Params& p, float level, float bass, float beat) const override {  // flames leap
    (void)level; p.amount = fminf(1.f, p.amount * (0.5f + 0.6f * bass) + 0.3f * beat);
  }
  ~Fire() { free(heat); free(prev); free(coolMap); }
  void release() override { free(heat); free(prev); free(coolMap); heat = prev = coolMap = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; acc = 0; scroll = 0;
    free(heat); free(prev); free(coolMap);
    heat = (float*)calloc((h + 1) * w, sizeof(float));
    prev = (float*)calloc((h + 1) * w, sizeof(float));
    // cooling noise computed once (it used to be 8k noise lookups per step), blended across the
    // seam so it tiles vertically
    coolMap = (float*)malloc(sizeof(float) * CM * w);
    for (int r = 0; r < CM; r++)
      for (int x = 0; x < w; x++) {
        float t = (float)r / CM;
        float n = noise2(x * 0.30f, r * 0.045f) * (1.f - t) + noise2(x * 0.30f, (r - CM) * 0.045f) * t;
        coolMap[r * w + x] = 0.35f + 2.6f * n * n;
      }
    for (int i = 0; i < 1024; i++) rnd[i] = 0.5f + rng.f();
    lutPal = -1;
  }
  static constexpr float TICK = 1.f / 60.f;
  void step(float dt, const Params& p) override {
    acc += dt;
    // at most 2 steps per frame: at high speed the fire runs slower than asked rather than
    // dragging the frame rate down (each step is a full pass over the panel)
    if (acc > 2.f * TICK) acc = 2.f * TICK;
    while (acc >= TICK) {
      acc -= TICK; T += TICK;
      memcpy(prev, heat, sizeof(float) * W * H);
      update(p);
    }
  }
  void draw(RGB* out, const Params& p) override {
    if (lutPal != p.palette) {  // colour table: one gradient lookup per level instead of per pixel
      const Col* P = pal(p.palette);
      for (int i = 0; i < 256; i++) lut[i] = toRGB(gradient(P, 6, i / 255.f));
      lutPal = p.palette;
    }
    static const uint8_t BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    const float f = acc / TICK;  // 0..1 of the way to the next step
    const float k = 1.08f * 255.f * 16.f;
    for (int y = 0; y < H; y++) {
      const uint8_t* bay = BAYER + (y & 3) * 4;
      for (int x = 0; x < W; x++) {
        int i = y * W + x;
        float v = prev[i] + (heat[i] - prev[i]) * f;
        int q = ((int)(v * k) + bay[x & 3]) >> 4;  // ordered dither between table levels
        out[i] = lut[q > 255 ? 255 : (q < 0 ? 0 : q)];
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(fire, fx::effect<fx::Fire>("fire", "Fire")
    .group("glow", 20)
    .amount(55)
    .psram()
    .card(R"card(cl:['Flame tips','Flames','Flame core'],amt:'Flame height',pals:[['Wood','#d22d00','#ffd040'],['Gas','#0c28c8','#aee0ff'],['Copper','#0c8c0a','#c8ff8c'],['Mystic','#8200aa','#ffa0f0'],['Gold','#be6e00','#ffeb78'],['Rose','#be1450','#ffaad2'],['Teal','#008282','#96fff0'],['White','#6e6e82','#ffffff']])card"));
