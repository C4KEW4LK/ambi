#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Test pattern
// For checking colours and power. Amount = intensity. Colours picks the pattern:
//  0 bars + ramps: top half solid R / G / B / white bars, bottom half R / G / B / white ramps 0..255
//    (each labelled with the colour it should be)
//  1 full white (power test: if it turns yellow or pink as you raise the level, the supply sags)
//  2 the wave machine's Blue and Turquoise colours side by side, at the level they're drawn
//  3 solid red, green, blue, white in turn every 2 s (labelled)
//  4 grid, 5 grey steps, 6 single-pixel checkerboard, 7 colour sweep (every hue, darker downwards)
class TestPattern : public Effect {
 public:
  void reset(int w, int h) override { W = w; H = h; T = 0; }
  void step(float dt, const Params&) override { T += dt; }
  void draw(RGB* out, const Params& p) override {
    const uint8_t v = (uint8_t)(255.f * clampf(p.amount, 0.f, 1.f) + 0.5f);
    const RGB prim[4] = {{v, 0, 0}, {0, v, 0}, {0, 0, v}, {v, v, v}};
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        RGB c{0, 0, 0};
        switch (p.palette) {
          case 0:
            if (y < H / 2) c = prim[x * 4 / W];
            else {
              int band = (y - H / 2) * 4 / (H - H / 2);
              uint8_t g = (uint8_t)(x * 255 / (W - 1) * v / 255);
              c = band == 0 ? RGB{g, 0, 0} : band == 1 ? RGB{0, g, 0} : band == 2 ? RGB{0, 0, g} : RGB{g, g, g};
            }
            break;
          case 1: c = prim[3]; break;
          case 2: {
            // wave machine "surf" and "deep" colours of the Blue and Turquoise palettes
            static const RGB sw[4] = {{50, 150, 255}, {0, 35, 140}, {30, 235, 205}, {0, 85, 120}};
            RGB s = sw[(x * 2 / W) * 2 + (y * 2 / H)];
            c = {(uint8_t)(s.r * v / 255), (uint8_t)(s.g * v / 255), (uint8_t)(s.b * v / 255)};
            break;
          }
          case 4:  // grid: a 1 px line every 8 px and round the edge (alignment, missing rows or columns)
            if (x % 8 == 0 || y % 8 == 0 || x == W - 1 || y == H - 1) c = prim[3];
            break;
          case 5: {  // grey steps: 8 bands from black to full (gamma, dim-end colour)
            const uint8_t g = (uint8_t)((x * 8 / W) * v / 7);
            c = {g, g, g};
            break;
          }
          case 6:  // checkerboard of single pixels (ghosting, smearing)
            if ((x + y) & 1) c = prim[3];
            break;
          case 7: {  // colour sweep: every hue across, darker towards the bottom
            const Col h = mul(hueCol(x / (float)W), 1.f - 0.85f * y / (float)H);
            c = {(uint8_t)(h.r * v / 255), (uint8_t)(h.g * v / 255), (uint8_t)(h.b * v / 255)};
            break;
          }
          default: c = prim[((int)(T / 2.f)) & 3]; break;
        }
        out[y * W + x] = c;
      }
    // what each part should look like: white on a black plate, so a wrong colour order can't tint the
    // words too. Full names where they fit, else just the initial.
    static const char* NAME[4] = {"RED", "GREEN", "BLUE", "WHITE"};
    static const char* INIT[4] = {"R", "G", "B", "W"};
    auto label = [&](int cx, int cy, int room, int k, bool centre) {
      const char* s = 4 * 5 + 1 <= room ? NAME[k] : INIT[k];  // all names or all initials (longest is 5 letters)
      const int tw = 4 * (int)strlen(s) - 1;
      const int x0 = centre ? cx - tw / 2 : cx, y0 = cy - 2;
      for (int y = y0 - 1; y <= y0 + 5; y++)
        for (int x = x0 - 1; x <= x0 + tw; x++)
          if (x >= 0 && y >= 0 && x < W && y < H) out[y * W + x] = {0, 0, 0};
      tinyText(out, W, H, x0, y0, s, {255, 255, 255}, 1.f);
    };
    if (p.palette == 0) {
      for (int k = 0; k < 4; k++) label(W * (2 * k + 1) / 8, H / 4, W / 4 - 2, k, true);  // bars
      const int band = (H - H / 2) / 4;
      if (band >= 7)  // ramps: at the dark end, so the bright end stays clear to judge
        for (int k = 0; k < 4; k++) label(2, H / 2 + band * k + band / 2, W / 3, k, false);
    } else if (p.palette == 3) {
      label(W / 2, H / 2, W - 4, ((int)(T / 2.f)) & 3, true);
    }
  }
};

}  // namespace fx

FX_REGISTER(testpat, fx::effect<fx::TestPattern>("testpat", "Test pattern")
    .group("test", 10)
    .amount(100)
    .card(R"card(cl:['Dark','Middle','Bright'],amt:'Level',pals:[['Bars + ramps','#ff0000','#0000ff'],['Full white','#ffffff','#ffffff'],['Wave colours','#3296ff','#1eebcd'],['R/G/B/W cycle','#00ff00','#ffffff'],['Grid','#ffffff','#000000'],['Grey steps','#000000','#ffffff'],['Checkerboard','#ffffff','#000000'],['Colour sweep','#ff0000','#00ffff']])card"));
