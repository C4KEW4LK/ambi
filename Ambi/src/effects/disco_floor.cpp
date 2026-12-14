#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Disco floor
// A floor of light-up tiles that change on every beat. Amount = tile size, amount2 = pattern (random,
// checkerboard, rows chasing, ripples from the centre, diagonal sweep), amount3 = fade (0: tiles snap to
// the next colour on the beat; 100: they blend over the whole beat), flag = step to the music's beat
// (needs the microphone; without it the floor keeps its own tempo, 120 a minute at 1x), flag2 = grout
// between the tiles, flag3 = tiles lit from inside (brighter in the middle).
// What a tile shows on beat k follows from its place and k alone, so the floor keeps no state per tile.
class DiscoFloor : public Effect {
  uint32_t beat = 0;     // beats so far
  float sinceBeat = 0;   // seconds since the last one
  float beatLen = 0.5f;  // seconds between beats (the music's, when following it)
  uint32_t heardBeats = 0;
  bool heardStarted = false;
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {
        {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}},            // rainbow (drawn as hues)
        {{255, 0, 160}, {0, 220, 255}, {255, 230, 0}},      // seventies: magenta, cyan, yellow
        {{255, 40, 40}, {40, 255, 60}, {60, 90, 255}},      // red, green, blue
        {{255, 0, 200}, {0, 230, 255}, {170, 255, 0}},      // neon
        {{255, 60, 0}, {255, 160, 0}, {255, 230, 80}},      // fire
        {{0, 80, 255}, {0, 210, 255}, {140, 80, 255}},      // ice
        {{255, 70, 170}, {170, 70, 255}, {255, 180, 220}},  // candy
        {{255, 210, 120}, {255, 255, 255}, {255, 160, 60}}, // gold
    };
    return P[i % NUM_PALETTES];
  }
  // the colour of tile (tx, ty) on beat k; nx, ny tiles across and down
  Col tileCol(int pattern, int tx, int ty, int nx, int ny, uint32_t k, const Col* C, bool rainbow) const {
    int idx = -1;  // -1: dark, else 0, 1, 2
    float hue = 0;
    switch (pattern) {
      case 0: {  // random: a quarter dark
        const float h = hash2f(tx, ty, (int)k);
        if (h >= 0.25f) { idx = (int)((h - 0.25f) * 4.f) % 3; hue = hash2f(ty, tx, (int)k + 911); }
        break;
      }
      case 1:  // checkerboard: half lit, swapping each beat, a new colour every two
        if (((tx + ty + k) & 1) == 0) { idx = (int)((k / 2) % 3); hue = (k / 2) * 0.13f; }
        break;
      case 2: {  // rows chasing down: three colours and a dark row, moving one row a beat
        const int r = ((ty - (int)k) % 4 + 4) % 4;
        if (r < 3) { idx = r; hue = (ty - (int)k) * 0.083f; }
        break;
      }
      case 3: {  // ripples: square rings spreading from the centre
        const int cx2 = nx - 1, cy2 = ny - 1;  // centre, doubled
        const int dx = abs(2 * tx - cx2), dy = abs(2 * ty - cy2);
        const int ring = (dx > dy ? dx : dy) / 2;
        const int r = ((ring - (int)k) % 4 + 4) % 4;
        if (r < 3) { idx = r; hue = (ring - (int)k) * 0.083f; }
        break;
      }
      default: {  // diagonal sweep
        const int r = ((tx + ty - (int)k) % 4 + 4) % 4;
        if (r < 3) { idx = r; hue = (tx + ty - (int)k) * 0.06f; }
        break;
      }
    }
    if (idx < 0) return {0, 0, 0};
    return rainbow ? hueCol(hue) : C[idx];
  }

 public:
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override { W = w; H = h; T = 0; beat = 0; sinceBeat = 0; beatLen = 0.5f; heardStarted = false; }
  void step(float dt, const Params& p) override {
    T += dt;
    const AudioFrame* a = p.flag ? heard(p) : nullptr;
    if (a) {  // on the music's beats (real time: the speed slider doesn't apply)
      sinceBeat += p.realDt;
      if (!heardStarted) { heardBeats = a->beats; heardStarted = true; }
      if (a->beats != heardBeats) {
        heardBeats = a->beats;
        if (sinceBeat > 0.2f) beatLen = clampf(beatLen * 0.7f + sinceBeat * 0.3f, 0.25f, 2.f);
        beat++; sinceBeat = 0;
      } else if (sinceBeat > 2.f) { beat++; sinceBeat = 0; }  // quiet: keep moving now and then
    } else {
      heardStarted = false;
      beatLen = 0.5f;
      sinceBeat += dt;
      while (sinceBeat >= beatLen) { sinceBeat -= beatLen; beat++; }
    }
  }
  void draw(RGB* out, const Params& p) override {
    static const int SZ[4] = {4, 8, 16, 32};
    const int ts = SZ[optIndex(p.amount, 4)];
    const int pattern = optIndex(p.amount2, 5);
    const int nx = (W + ts - 1) / ts, ny = (H + ts - 1) / ts;
    const int ox = (nx * ts - W) / 2, oy = (ny * ts - H) / 2;  // centred: part tiles at the edges
    const bool rainbow = !p.direct && p.palette % NUM_PALETTES == 0;
    Col C[3];
    for (int k = 0; k < 3; k++) C[k] = p.direct ? directCol(p, k) : pal(p.palette)[k];
    const float fadeLen = p.amount3 * beatLen;
    const float f = fadeLen <= 0.001f ? 1.f : smoothstepf(0.f, 1.f, sinceBeat / fadeLen);
    const bool grout = p.flag2 && ts >= 4, inside = p.flag3;
    // shading within a tile: grout at its edge, brighter in the middle if lit from inside
    float shade[32];
    for (int i = 0; i < ts; i++) {
      const float d = fabsf((i + 0.5f) / ts * 2.f - 1.f);  // 0 middle .. 1 edge
      shade[i] = inside ? 1.f - 0.45f * d * d : 1.f;
    }
    for (int ty = 0; ty < ny; ty++)
      for (int tx = 0; tx < nx; tx++) {
        const Col now = tileCol(pattern, tx, ty, nx, ny, beat, C, rainbow);
        const Col c = f >= 1.f ? now : mix(tileCol(pattern, tx, ty, nx, ny, beat - 1, C, rainbow), now, f);
        for (int j = 0; j < ts; j++) {
          const int y = ty * ts + j - oy;
          if (y < 0 || y >= H) continue;
          for (int i = 0; i < ts; i++) {
            const int x = tx * ts + i - ox;
            if (x < 0 || x >= W) continue;
            const bool g = grout && (i == 0 || j == 0);
            out[y * W + x] = g ? RGB{0, 0, 0} : toRGB(mul(c, inside ? shade[i] * shade[j] : 1.f));
          }
        }
      }
  }
};

}  // namespace fx

FX_REGISTER(disco_floor, fx::effect<fx::DiscoFloor>("discofloor", "Disco floor")
    .group("glow", 97)
    .amount(33)
    .amount2(0)
    .amount3(20)
    .flag2(1)
    .flag3(1)
    .card(R"card(tog2:'Step to the beat (needs the microphone)',tog3:'Grout between tiles',tog4:'Lit from inside',cc:['Colour 1','Colour 2','Colour 3'],cl:['Colour 1','Colour 2','Colour 3'],amt:'Tile size',amtOpts:['4 pixels','8 pixels','16 pixels','32 pixels'],amt2:'Pattern',amt2Opts:['Random','Checkerboard','Rows','Ripples from the centre','Diagonal sweep'],amt3:'Fade',pals:[['Rainbow','#ff0000','#0000ff'],['Seventies','#ff00a0','#00dcff'],['Red, green, blue','#ff2828','#3c5aff'],['Neon','#ff00c8','#aaff00'],['Fire','#ff3c00','#ffe650'],['Ice','#0050ff','#00d2ff'],['Candy','#ff46aa','#aa46ff'],['Gold','#ffa03c','#ffd278']])card"));
