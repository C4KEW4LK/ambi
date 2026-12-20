#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Mood light
// Plain light for a room: one colour, a gradient of two or three, the colours drifting slowly round each
// other, or the whole panel cycling through them. Amount = style, amount2 = gradient direction,
// flag = breathe (a slow, gentle rise and fall).
// The drifting colours come from smooth noise worked out on a coarse grid (a point every 8 pixels) and
// blended across, so the panel costs little more than a fill.
class MoodLight : public Effect {
  static const int CELL = 8;
  Col* grid = nullptr;  // drifting colours at the grid points
  int gw = 0, gh = 0;
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {
        {{255, 165, 80}, {255, 130, 50}, {255, 200, 140}},   // warm white
        {{255, 110, 25}, {255, 75, 10}, {255, 150, 50}},     // candlelight
        {{230, 238, 255}, {190, 210, 255}, {255, 248, 235}}, // daylight
        {{255, 100, 30}, {255, 50, 100}, {110, 35, 170}},    // sunset
        {{0, 80, 200}, {0, 180, 190}, {40, 50, 150}},        // ocean
        {{40, 160, 50}, {150, 200, 30}, {15, 100, 75}},      // forest
        {{160, 100, 255}, {255, 120, 210}, {100, 120, 255}}, // lavender
        {{255, 40, 70}, {255, 120, 140}, {190, 20, 110}},    // rose
    };
    return P[i % NUM_PALETTES];
  }

 public:
  ~MoodLight() { release(); }
  void release() override { free(grid); grid = nullptr; }
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override {
    release();
    W = w; H = h; T = 0;
    gw = W / CELL + 2; gh = H / CELL + 2;
    grid = (Col*)malloc(sizeof(Col) * gw * gh);
  }
  void step(float dt, const Params&) override { T += dt; }
  void draw(RGB* out, const Params& p) override {
    Col C[3];
    for (int k = 0; k < 3; k++) C[k] = p.direct ? directCol(p, k) : pal(p.palette)[k];
    const int style = optIndex(p.amount, 5), dir = optIndex(p.amount2, 4);
    // breathe: down to 65 % and back, about every 8 seconds at 1x
    const float k = p.flag ? 1.f - 0.35f * (0.5f - 0.5f * fcos(T * 0.785f)) : 1.f;
    if (style == 0 || style == 4) {  // one colour for the whole panel
      Col c = C[0];
      if (style == 4) {  // cycle: 20 seconds on each colour at 1x, blending into the next
        const float u = T * 0.05f;
        const int i = (int)u;
        const float f = smoothstepf(0.6f, 1.f, u - i);  // hold, then blend
        c = mix(C[i % 3], C[(i + 1) % 3], f);
      }
      c = mul(c, k);
      for (int i = 0; i < W * H; i++) out[i] = toRGB(c);
      return;
    }
    if (style == 3) {  // drifting colours
      if (!grid) return;
      const float t = T * 0.06f;
      for (int gy = 0; gy < gh; gy++)
        for (int gx = 0; gx < gw; gx++) {
          const float n = noise2(gx * 0.32f + t, gy * 0.32f - t * 0.7f) * 0.6f + noise2(gx * 0.15f - t * 0.5f + 40.f, gy * 0.15f + 17.f) * 0.4f;
          grid[gy * gw + gx] = mul(gradient(C, 3, clampf((n - 0.5f) * 2.4f + 0.5f, 0.f, 1.f)), k);
        }
      for (int y = 0; y < H; y++) {
        const int gy = y / CELL;
        const float fy = (y % CELL + 0.5f) * (1.f / CELL);
        for (int x = 0; x < W; x++) {
          const int gx = x / CELL;
          const float fx = (x % CELL + 0.5f) * (1.f / CELL);
          const Col* g = grid + gy * gw + gx;
          out[y * W + x] = toRGB(mix(mix(g[0], g[1], fx), mix(g[gw], g[gw + 1], fx), fy));
        }
      }
      return;
    }
    // gradients: two colours or three
    Col lut[65];
    for (int i = 0; i <= 64; i++) lut[i] = mul(style == 1 ? mix(C[0], C[1], i / 64.f) : gradient(C, 3, i / 64.f), k);
    const float iw = 1.f / (W > 1 ? W - 1 : 1), ih = 1.f / (H > 1 ? H - 1 : 1);
    const float rx = 2.f / W, ry = 2.f / H;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        float t;
        if (dir == 0) t = y * ih;
        else if (dir == 1) t = x * iw;
        else if (dir == 2) t = 0.5f * (x * iw + y * ih);
        else {  // from the centre out to the corners
          const float dx = (x + 0.5f) * rx - 1.f, dy = (y + 0.5f) * ry - 1.f;
          t = sqrtf((dx * dx + dy * dy) * 0.5f);
        }
        const float li = clampf(t, 0.f, 1.f) * 64.f;
        const int i0 = (int)li;
        out[y * W + x] = toRGB(i0 >= 64 ? lut[64] : mix(lut[i0], lut[i0 + 1], li - i0));
      }
  }
};

}  // namespace fx

FX_REGISTER(mood_light, fx::effect<fx::MoodLight>("moodlight", "Mood light")
    .group("glow", 5)
    .amount(0)
    .amount2(0)
    .card(R"card(tog2:'Breathe',cc:['Colour 1','Colour 2','Colour 3'],cl:['Colour 1','Colour 2','Colour 3'],amt:'Style',amtOpts:['One colour','Gradient, two colours','Gradient, three colours','Drifting colours','Cycle through the colours'],amt2:'Gradient direction',amt2If:[['amount',[1,2]]],amt2Opts:['Top to bottom','Left to right','Diagonal','From the centre'],pals:[['Warm white','#ff8232','#ffc88c'],['Candlelight','#ff4b0a','#ff9632'],['Daylight','#bed2ff','#fff8eb'],['Sunset','#ff6420','#6e23aa'],['Ocean','#0050c8','#00b4be'],['Forest','#28a032','#96c81e'],['Lavender','#a064ff','#ff78d2'],['Rose','#ff2846','#ff788c']])card"));
