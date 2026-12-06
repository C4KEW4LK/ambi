#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Matrix rain
class MatrixRain : public Effect {
  static const int CW = 4, CH = 6;  // glyph cell (3x5 glyph + gap)
  static const int MAXC = 64, MAXR = 32;
  int cols = 0, rows = 0;
  uint8_t glyph[MAXC * MAXR];
  float head[MAXC], speed[MAXC], len[MAXC];
  float acc = 0, lastDt = 0.02f;
  uint16_t* blur = nullptr;  // motion blur accumulator, 8.8 fixed point per channel
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][2] = {
        {{40, 255, 90}, {210, 255, 220}},   // classic green
        {{50, 150, 255}, {210, 235, 255}},  // blue
        {{255, 60, 60}, {255, 210, 210}},   // red
        {{255, 170, 30}, {255, 240, 200}},  // amber
        {{170, 80, 255}, {240, 220, 255}},  // violet
        {{200, 205, 215}, {255, 255, 255}}, // white
        {{255, 60, 170}, {255, 215, 240}},  // pink
        {{40, 230, 230}, {210, 255, 255}},  // cyan
    };
    return P[i % NUM_PALETTES];
  }
  void newStream(int c, bool anywhere) {
    head[c] = anywhere ? rng.f() * rows * 2.f - rows : -rng.f() * rows;
    speed[c] = 4.f + rng.f() * 10.f;
    len[c] = 5.f + rng.f() * 14.f;
  }
 public:
  void reset(int w, int h) override {
    W = w; H = h; T = 0; acc = 0;
    free(blur); blur = nullptr;  // size may change with the orientation
    cols = w / CW; rows = h / CH + 1;
    if (cols > MAXC) cols = MAXC;
    if (rows > MAXR) rows = MAXR;
    for (int i = 0; i < MAXC * MAXR; i++) glyph[i] = rng.next() & 0x7F;
    for (int c = 0; c < cols; c++) newStream(c, true);
  }
  ~MatrixRain() { free(blur); }
  void release() override { free(blur); blur = nullptr; }
  void step(float dt, const Params& p) override {
    T += dt;
    lastDt = dt;
    for (int c = 0; c < cols; c++) {
      head[c] += speed[c] * dt;
      if (head[c] - len[c] > rows) { if (rng.f() < 0.3f + 0.7f * p.amount) newStream(c, false); else head[c] = -999.f; }
      if (head[c] < -900.f && rng.f() < dt * (0.2f + 1.5f * p.amount)) newStream(c, false);
    }
    acc += dt;
    while (acc > 0.05f) { acc -= 0.05f; for (int k = 0; k < cols; k++) glyph[(rng.next() % rows) * MAXC + rng.next() % cols] = rng.next() & 0x7F; }
  }
  void draw(RGB* out, const Params& p) override {
    const Col* P = pal(p.palette);
    for (int i = 0; i < W * H; i++) out[i] = {0, 2, 1};
    for (int c = 0; c < cols; c++) {
      if (head[c] < -900.f) continue;
      for (int r = 0; r < rows; r++) {
        float d = head[c] - r;  // 0 at the head, positive along the tail
        if (d < -1.f || d > len[c]) continue;
        // smooth head: the next glyph fades in as the head arrives, the bright head colour
        // slides into the trail colour instead of jumping a whole glyph per step
        float k = 1.f - clampf(d, 0.f, len[c]) / len[c];
        Col trail = mul(P[0], 0.15f + 0.85f * k * k);
        Col col = d < 0.f ? mul(P[1], 1.f + d) : (d < 1.f ? mix(P[1], trail, d) : trail);
        uint8_t gbits = glyph[r * MAXC + c];
        // 3x5 pseudo-glyph: a fixed random pattern per glyph code
        for (int gy = 0; gy < 5; gy++)
          for (int gx = 0; gx < 3; gx++) {
            if (hash1(gbits * 16 + gy * 3 + gx) < 0.45f) continue;
            int x = c * CW + gx, y = r * CH + gy;
            if (x < W && y < H) out[y * W + x] = toRGB(col);
          }
      }
    }
    // motion blur (amount2): blend each frame into a running average; 0 = off
    if (p.amount2 > 0.02f) {
      if (!blur) { blur = (uint16_t*)malloc(sizeof(uint16_t) * 3 * W * H); for (int i = 0; i < W * H; i++) { blur[i * 3] = out[i].r << 8; blur[i * 3 + 1] = out[i].g << 8; blur[i * 3 + 2] = out[i].b << 8; } }
      float tau = 0.03f + 0.35f * p.amount2;             // seconds (effect time)
      int a = (int)(256.f * (1.f - expf(-lastDt / tau)));
      if (a < 8) a = 8;
      for (int i = 0; i < W * H; i++) {
        uint16_t* b = blur + i * 3;
        if (!p.secondary) {
          b[0] += ((out[i].r << 8) - b[0]) * a >> 8;
          b[1] += ((out[i].g << 8) - b[1]) * a >> 8;
          b[2] += ((out[i].b << 8) - b[2]) * a >> 8;
        }
        // keep the bright heads crisp: never darker than the current frame
        out[i].r = (b[0] >> 8) > out[i].r ? b[0] >> 8 : out[i].r;
        out[i].g = (b[1] >> 8) > out[i].g ? b[1] >> 8 : out[i].g;
        out[i].b = (b[2] >> 8) > out[i].b ? b[2] >> 8 : out[i].b;
      }
    } else if (blur) { free(blur); blur = nullptr; }
  }
};

}  // namespace fx

FX_REGISTER(matrix, fx::effect<fx::MatrixRain>("matrix", "Digital rain")
    .group("computers", 10)
    .psram()
    .card(R"card(cl:['Background','Trails','Leading glyphs'],amt:'Streams',amt2:'Motion blur',pals:[['Green','#28ff5a','#d2ffdc'],['Blue','#3296ff','#d2ebff'],['Red','#ff3c3c','#ffd2d2'],['Amber','#ffaa1e','#fff0c8'],['Violet','#aa50ff','#f0dcff'],['White','#c8cdd7','#ffffff'],['Pink','#ff3caa','#ffd7f0'],['Cyan','#28e6e6','#d2ffff']])card"));
