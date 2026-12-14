#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Demoscene tunnel
// The demoscene tunnel: flying down an endless tube lined with a pattern. Amount = pattern
// (checkerboard, XOR pattern, bricks, rings, plasma), amount2 = twist (the tube turning, either way;
// none in the middle), flag = wobble (the far end swinging about), flag2 = fog (the distance fading to dark).
// For every pixel, its angle round the tube and its depth (a constant over the distance from the centre)
// are worked out once, at reset, for a table twice the panel's size: wobbling just reads it from a
// moving offset. A frame then reads a 64 x 64 texture at (angle + turn, depth + travel).
class DemosceneTunnel : public Effect {
  static const int TS = 64;
  uint8_t* angT = nullptr;   // 0..255 a turn
  uint16_t* depT = nullptr;  // depth, in texture rows (wraps)
  uint8_t* fogT = nullptr;   // 0..255: how much light reaches that far
  uint8_t tex[TS * TS];
  int texStyle = -1, TW = 0, TH = 0;
  float turn = 0, travel = 0;
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][4] = {
        {{0, 0, 20}, {0, 60, 160}, {40, 200, 255}, {240, 250, 255}},  // classic blue
        {{10, 0, 0}, {160, 20, 0}, {255, 140, 0}, {255, 245, 180}},    // fire
        {{0, 10, 0}, {20, 120, 0}, {140, 255, 40}, {240, 255, 200}},   // toxic
        {{10, 0, 25}, {100, 20, 170}, {230, 80, 255}, {255, 220, 255}},// purple
        {{15, 8, 0}, {130, 80, 10}, {245, 190, 60}, {255, 250, 220}},  // gold
        {{0, 10, 20}, {0, 90, 110}, {30, 210, 200}, {220, 255, 250}},  // teal
        {{20, 0, 40}, {255, 0, 150}, {0, 220, 255}, {255, 255, 255}},  // neon
        {{0, 0, 0}, {70, 70, 80}, {170, 170, 185}, {255, 255, 255}},   // mono
    };
    return P[i % NUM_PALETTES];
  }
  void makeTexture(int style) {
    texStyle = style;
    for (int v = 0; v < TS; v++)
      for (int u = 0; u < TS; u++) {
        int val;
        switch (style) {
          case 0: val = (((u >> 3) ^ (v >> 3)) & 1) ? 235 : 35; break;  // checkerboard
          case 1: val = ((u * 4) ^ (v * 4)) & 255; break;                 // XOR
          case 2: {  // bricks: 16 x 8, every other row shifted half a brick, dark mortar
            const int row = v >> 3, uu = (u + (row & 1) * 8) & 63;
            const bool mortar = (v & 7) == 0 || (uu & 15) == 0;
            val = mortar ? 20 : 150 + (int)(70 * hash2(uu >> 4, row)) + (int)(20 * hash2(uu, v));
            break;
          }
          case 3:  // rings coming towards you, with a faint twist of stripes
            val = 128 + (int)(110 * fsin(v * 6.2832f / 16.f) * (0.8f + 0.2f * fsin(u * 6.2832f / 8.f)));
            break;
          default: {  // plasma that tiles round both ways
            const float a = u * 6.2832f / TS, b = v * 6.2832f / TS;
            val = 128 + (int)(42 * (fsin(a * 2.f) + fsin(b * 3.f) + fsin(a + b * 2.f)));
            break;
          }
        }
        tex[v * TS + u] = (uint8_t)(val < 0 ? 0 : val > 255 ? 255 : val);
      }
  }

 public:
  ~DemosceneTunnel() { release(); }
  void release() override { free(angT); free(depT); free(fogT); angT = nullptr; depT = nullptr; fogT = nullptr; }
  int customBase() const override { return 7; }  // custom colours recolour Mono (dark to bright)
  void reset(int w, int h) override {
    release();
    W = w; H = h; T = 0; turn = travel = 0; texStyle = -1;
    TW = 2 * W; TH = 2 * H;
    angT = (uint8_t*)malloc(TW * TH);
    depT = (uint16_t*)malloc(sizeof(uint16_t) * TW * TH);
    fogT = (uint8_t*)malloc(TW * TH);
    if (!angT || !depT || !fogT) { release(); return; }
    const float m = (float)(W < H ? W : H);
    for (int y = 0; y < TH; y++)
      for (int x = 0; x < TW; x++) {
        const float dx = x + 0.5f - W, dy = y + 0.5f - H;
        const float d = sqrtf(dx * dx + dy * dy);
        float a = fastAtan2(dy, dx) * 0.15915494f;
        if (a < 0) a += 1.f;
        const int i = y * TW + x;
        angT[i] = (uint8_t)((int)(a * 256.f) & 255);
        depT[i] = (uint16_t)fminf(65535.f, 16.f * m / fmaxf(d, 0.5f));
        fogT[i] = (uint8_t)(255.f * clampf(d / (m * 0.55f), 0.f, 1.f));
      }
  }
  void step(float dt, const Params& p) override {
    T += dt;
    travel += dt * 40.f;                    // texture rows a second
    turn += dt * (p.amount2 - 0.5f) * 80.f;  // angle steps (256 a turn) a second
    if (travel > 65536.f) travel -= 65536.f;  // whole repeats of the texture: no jump
    if (turn > 65536.f) turn -= 65536.f;
    if (turn < -65536.f) turn += 65536.f;
  }
  void draw(RGB* out, const Params& p) override {
    if (!angT) return;
    const int style = optIndex(p.amount, 5);
    if (style != texStyle) makeTexture(style);
    const Col* P = pal(p.palette);
    RGB lut[256];
    for (int i = 0; i < 256; i++) {
      const Col c = gradient(P, 4, i / 255.f);
      lut[i] = {(uint8_t)c.r, (uint8_t)c.g, (uint8_t)c.b};
    }
    // which part of the big table to read: the far end wobbles round the middle
    int ox = W / 2, oy = H / 2;
    if (p.flag) {
      ox += (int)(fsin(T * 0.7f) * W * 0.3f);
      oy += (int)(fsin(T * 0.9f + 1.f) * H * 0.3f);
    }
    const int tu = (int)turn, tv = (int)travel;
    const bool fog = p.flag2;
    for (int y = 0; y < H; y++) {
      const int row = (y + oy) * TW + ox;
      for (int x = 0; x < W; x++) {
        const int i = row + x;
        const int u = ((angT[i] >> 1) + tu) & (TS - 1);  // the pattern twice round the tube
        const int v = (depT[i] + tv) & (TS - 1);
        const RGB c = lut[tex[v * TS + u]];
        const int f = fog ? fogT[i] + 1 : (fogT[i] < 8 ? fogT[i] * 32 : 256);  // without fog only the very centre is dark
        out[y * W + x] = {(uint8_t)(c.r * f >> 8), (uint8_t)(c.g * f >> 8), (uint8_t)(c.b * f >> 8)};
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(demoscene_tunnel, fx::effect<fx::DemosceneTunnel>("demotunnel", "Demoscene tunnel")
    .group("computers", 95)
    .amount(0)
    .amount2(65)
    .flag(1)
    .flag2(1)
    .card(R"card(tog2:'Wobble',tog3:'Fog',cl:['Dark','Middle','Bright'],amt:'Pattern',amtOpts:['Checkerboard','XOR pattern','Bricks','Rings','Plasma'],amt2:'Twist',pals:[['Classic','#003ca0','#28c8ff'],['Fire','#a01400','#ff8c00'],['Toxic','#147800','#8cff28'],['Purple','#6414aa','#e650ff'],['Gold','#82500a','#f5be3c'],['Teal','#005a6e','#1ed2c8'],['Neon','#ff0096','#00dcff'],['Mono','#464650','#aaaab9']])card"));
