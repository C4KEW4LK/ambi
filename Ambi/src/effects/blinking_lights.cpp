#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Blinking lights
// A grid of lights, each blinking on and off at random. Amount = the share of lights on at any moment,
// amount2 = colour variation (0: only the palette's three colours; 100: any hue, and some dimmer),
// amount3 = light size, amount4 = spacing (dark pixels between lights), flag = fade in (off: snap on),
// flag2 = round lights, flag3 = fade out (off: snap off). Fade out alone: bulbs that snap on and ease off.
// Each light stays on, then off, for a random time (exponential), the means in the ratio of the share
// asked for, so that share of the lights is on at any moment and they blink about once a second at 1x.
// A light picks a new colour each time it comes on.
class BlinkingLights : public Effect {
  struct Light { uint8_t on, pick, hs, ss; float level, timer; };  // hs, ss: its hue and saturation draw
  Light* L = nullptr;
  int n = 0;  // lights allocated (one per pixel: enough for any size)
  bool started = false;
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {
        {{255, 190, 110}, {255, 150, 60}, {255, 225, 170}},  // fairy lights (warm white)
        {{255, 30, 20}, {30, 220, 50}, {255, 180, 30}},      // Christmas
        {{255, 40, 40}, {40, 255, 60}, {50, 90, 255}},       // red, green, blue
        {{200, 235, 255}, {60, 170, 255}, {150, 110, 255}},  // ice
        {{255, 80, 170}, {255, 200, 220}, {190, 60, 255}},   // candy
        {{255, 0, 200}, {0, 230, 255}, {170, 255, 0}},       // neon
        {{255, 40, 0}, {255, 130, 0}, {255, 220, 40}},       // fire
        {{235, 240, 255}, {235, 240, 255}, {235, 240, 255}}, // white
    };
    return P[i % NUM_PALETTES];
  }
  // rgb 0..255 <-> hue, saturation 0..1, value 0..255
  static void toHsv(Col c, float& h, float& s, float& v) {
    const float mx = fmaxf(c.r, fmaxf(c.g, c.b)), mn = fminf(c.r, fminf(c.g, c.b)), d = mx - mn;
    v = mx; s = mx > 0 ? d / mx : 0; h = 0;
    if (d <= 0) return;
    if (mx == c.r) h = (c.g - c.b) / d;
    else if (mx == c.g) h = 2.f + (c.b - c.r) / d;
    else h = 4.f + (c.r - c.g) / d;
    h /= 6.f;
    if (h < 0) h += 1.f;
  }
  static Col fromHsv(float h, float s, float v) {
    const Col k = hueCol(h);  // full hue, 0..255
    const float w = (1.f - s) * 255.f;
    return mul({k.r * s + w, k.g * s + w, k.b * s + w}, v * (1.f / 255.f));
  }
  void pickColour(Light& l) { l.pick = (uint8_t)(rng.next() % 3); l.hs = (uint8_t)(rng.next() >> 24); l.ss = (uint8_t)(rng.next() >> 24); }
  static float duration(float mean, float u) {  // exponential, capped at four times the mean
    return mean * fminf(-logf(fmaxf(u, 0.0001f)), 4.f);
  }

 public:
  ~BlinkingLights() { release(); }
  void release() override { free(L); L = nullptr; n = 0; }
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override {
    release();
    W = w; H = h; T = 0; started = false;
    n = W * H;
    L = (Light*)calloc(n, sizeof(Light));
    if (!L) n = 0;
  }
  void step(float dt, const Params& p) override {
    if (!L) return;
    T += dt;
    const float share = clampf(p.amount, 0.f, 1.f);
    const float cycle = 1.2f;  // seconds for an on and an off, on average, at 1x
    const float onMean = cycle * share, offMean = cycle * (1.f - share);
    if (!started) {  // the share asked for, already on
      for (int i = 0; i < n; i++) {
        Light& l = L[i];
        l.on = rng.f() < share;
        l.level = l.on ? 1.f : 0.f;
        l.timer = duration(l.on ? onMean : offMean, rng.f());
        pickColour(l);
      }
      started = true;
    }
    const float up = p.flag ? fminf(1.f, dt * 14.f) : 1.f, down = p.flag3 ? fminf(1.f, dt * 5.f) : 1.f;  // fading: in fast, out slower
    for (int i = 0; i < n; i++) {
      Light& l = L[i];
      if (share <= 0.002f) l.on = 0;
      else if (share >= 0.998f) l.on = 1;
      else {
        l.timer -= dt;
        while (l.timer <= 0) {  // a long frame can toggle twice
          l.on = !l.on;
          if (l.on) pickColour(l);
          l.timer += duration(l.on ? onMean : offMean, rng.f()) + 0.001f;
        }
      }
      if (l.on) l.level += (1.f - l.level) * up;
      else l.level -= l.level * down;
    }
  }
  void draw(RGB* out, const Params& p) override {
    memset(out, 0, sizeof(RGB) * W * H);
    if (!L) return;
    static const int SIZES[6] = {1, 2, 3, 4, 6, 8};
    const int d = SIZES[optIndex(p.amount3, 6)];  // the light
    static const int GAPS[7] = {0, 1, 2, 3, 4, 6, 8};
    const int s = d + GAPS[optIndex(p.amount4, 7)];  // its cell: the light and the dark spacing after it
    // whole lights only, centred: the last one needs no spacing after it
    const int nx = (W + s - d) / s, ny = (H + s - d) / s, ox = (W - (nx * s - (s - d))) / 2, oy = (H - (ny * s - (s - d))) / 2;
    // the shape of a light, d x d: a square, or a disc with a soft edge
    float mask[64];
    const bool round = p.flag2 && d >= 3;
    for (int y = 0; y < d; y++)
      for (int x = 0; x < d; x++) {
        const float dx = x + 0.5f - d * 0.5f, dy = y + 0.5f - d * 0.5f;
        mask[y * d + x] = round ? clampf(d * 0.5f + 0.5f - sqrtf(dx * dx + dy * dy), 0.f, 1.f) : 1.f;
      }
    // the three colours, and how far a light may stray from them
    Col base[3];
    const Col* P = pal(p.palette);
    for (int k = 0; k < 3; k++) base[k] = p.direct ? directCol(p, k) : P[k];
    float bh[3], bs[3], bv[3];
    for (int k = 0; k < 3; k++) toHsv(base[k], bh[k], bs[k], bv[k]);
    const float var = clampf(p.amount2, 0.f, 1.f);
    for (int cy = 0; cy < ny; cy++)
      for (int cx = 0; cx < nx; cx++) {
        const Light& l = L[cy * nx + cx];
        if (l.level < 0.004f) continue;
        const int k = l.pick;
        const float hu = l.hs * (1.f / 255.f), su = l.ss * (1.f / 255.f);
        Col c;
        if (var <= 0.f) c = base[k];
        else {
          float h, sat;
          if (bs[k] < 0.15f) { h = hu; sat = bs[k] + (1.f - bs[k]) * var * su; }  // white: tinted any hue
          else { h = bh[k] + (hu * 2.f - 1.f) * var * 0.5f; sat = bs[k] + (1.f - bs[k]) * var * (su - 0.5f); }
          const float v = bv[k] * (1.f - 0.4f * var * su * hu);  // some lights dimmer
          c = fromHsv(h, clampf(sat, 0.f, 1.f), v);
        }
        c = mul(c, l.level);
        const int x0 = ox + cx * s, y0 = oy + cy * s;
        for (int y = 0; y < d; y++) {
          RGB* row = out + (y0 + y) * W + x0;
          for (int x = 0; x < d; x++) {
            const float m = mask[y * d + x];
            if (m > 0) row[x] = toRGB(mul(c, m));
          }
        }
      }
  }
};

}  // namespace fx

FX_REGISTER(blinking_lights, fx::effect<fx::BlinkingLights>("blinkinglights", "Blinking lights")
    .group("glow", 92)
    .amount(30)
    .amount2(15)
    .amount3(40)
    .amount4(17)
    .flag(1)
    .flag2(1)
    .flag3(1)
    .card(R"card(tog2:'Fade in',tog3:'Round lights',tog4:'Fade out',cc:['Colour 1','Colour 2','Colour 3'],cl:['Colour 1','Colour 2','Colour 3'],amt:'Lights on',amt2:'Colour variation',amt3:'Light size',amt3Opts:['1 pixel','2 pixels','3 pixels','4 pixels','6 pixels','8 pixels'],amt4:'Spacing',amt4Opts:['None','1 pixel','2 pixels','3 pixels','4 pixels','6 pixels','8 pixels'],pals:[['Fairy lights','#ff9640','#ffe1aa'],['Christmas','#ff1e14','#1edc32'],['Red, green, blue','#ff2828','#325aff'],['Ice','#3caaff','#c8ebff'],['Candy','#ff50aa','#be3cff'],['Neon','#ff00c8','#00e6ff'],['Fire','#ff2800','#ffdc28'],['White','#b4b4c0','#ebf0ff']])card"));
