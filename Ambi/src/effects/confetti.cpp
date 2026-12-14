#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Confetti
// Confetti fluttering down, turning over and over as it falls. Amount = style (bursts from the bottom
// corners, bursts in the air, or a steady fall), amount2 = how much, flag = pile up on the floor (swept
// away when it gets deep), flag2 = glitter (pieces flash as they turn).
// A piece is a small flake: thrown up fast, it slows in the air (drag), then drifts down at a gentle
// speed, swaying from side to side. It turns over as it falls: seen edge-on it is dark, flat-on bright.
class Confetti : public Effect {
  static const int MAXP = 600;
  struct Piece { float x, y, vx, vy, spin, turn, sway, ph; Col c; bool live; };
  Piece* P = nullptr;
  uint8_t* height = nullptr;  // the pile in each column
  RGB* pile = nullptr;
  float nextBurst = 0, spawnAcc = 0, sweep = 0;
  static const Col* pal(int i) {
    static const Col PL[NUM_PALETTES][3] = {
        {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}},            // party: every colour
        {{255, 200, 60}, {220, 225, 235}, {255, 230, 150}}, // gold and silver
        {{255, 170, 200}, {170, 220, 255}, {200, 255, 190}},// pastel
        {{255, 30, 40}, {255, 255, 255}, {30, 80, 255}},    // red, white and blue
        {{255, 30, 20}, {30, 220, 50}, {255, 200, 40}},     // Christmas
        {{255, 80, 170}, {255, 200, 80}, {255, 255, 255}},  // pink and gold
        {{60, 140, 255}, {220, 230, 255}, {120, 220, 255}}, // blue and silver
        {{255, 0, 200}, {0, 230, 255}, {170, 255, 0}},      // neon
    };
    return PL[i % NUM_PALETTES];
  }
  Col pieceCol(const Params& p) {
    if (!p.direct && p.palette % NUM_PALETTES == 0) return hueCol(rng.f());
    const int k = (int)(rng.f() * 3.f) % 3;
    return p.direct ? directCol(p, k) : pal(p.palette)[k];
  }
  Piece* freePiece() {
    for (int i = 0; i < MAXP; i++) if (!P[i].live) return &P[i];
    return nullptr;
  }
  void launch(const Params& p, float x, float y, float vx, float vy) {
    Piece* k = freePiece();
    if (!k) return;
    k->x = x; k->y = y; k->vx = vx; k->vy = vy;
    k->spin = rng.f() * 6.2832f; k->turn = (4.f + 8.f * rng.f()) * (rng.f() < 0.5f ? -1.f : 1.f);
    k->sway = 0.8f + 1.6f * rng.f(); k->ph = rng.f() * 6.2832f;
    k->c = pieceCol(p); k->live = true;
  }
  void burst(const Params& p, int style) {
    const float sc = H / 64.f;
    const int n = (int)((40 + 220 * p.amount2) * (W * H) / 8192.f) + 8;
    if (style == 0) {  // from both bottom corners, up and inwards
      for (int i = 0; i < n; i++) {
        const bool left = i & 1;
        const float a = (0.95f + 0.5f * rng.f()), s = (80.f + 70.f * rng.f()) * sc;  // radians above the floor
        launch(p, left ? 0.f : W - 1.f, H - 1.f, (left ? 1.f : -1.f) * fcos(a) * s * 0.7f, -fsin(a) * s);
      }
    } else {  // in the air: a ball of pieces flung outwards
      const float cx = W * (0.2f + 0.6f * rng.f()), cy = H * (0.15f + 0.3f * rng.f());
      for (int i = 0; i < n; i++) {
        const float a = rng.f() * 6.2832f, s = (20.f + 60.f * rng.f()) * sc;
        launch(p, cx, cy, fcos(a) * s, fsin(a) * s - 15.f * sc);
      }
    }
  }

 public:
  ~Confetti() { release(); }
  void release() override { free(P); free(height); free(pile); P = nullptr; height = nullptr; pile = nullptr; }
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* C = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, C[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override {
    release();
    W = w; H = h; T = 0; nextBurst = 0.3f; spawnAcc = 0; sweep = 0;
    P = (Piece*)calloc(MAXP, sizeof(Piece));
    height = (uint8_t*)calloc(W, 1);
    pile = (RGB*)calloc(W * H, sizeof(RGB));
    if (!P || !height || !pile) release();
  }
  void step(float dt, const Params& p) override {
    if (!P) return;
    T += dt;
    const int style = optIndex(p.amount, 3);
    const float sc = H / 64.f;
    if (style < 2) {
      nextBurst -= dt;
      if (nextBurst <= 0) { burst(p, style); nextBurst = 2.5f + 2.5f * rng.f() - 1.5f * p.amount2; }
    } else {  // a steady fall from above the top
      spawnAcc += dt * (4.f + 60.f * p.amount2) * W / 128.f;
      while (spawnAcc >= 1.f) {
        spawnAcc -= 1.f;
        launch(p, rng.f() * W, -2.f, (rng.f() - 0.5f) * 6.f, 8.f * sc);
      }
    }
    // sweeping the pile away: it fades out, then starts again
    if (sweep > 0) {
      sweep -= dt;
      if (sweep <= 0) { memset(height, 0, W); memset(pile, 0, sizeof(RGB) * W * H); }
    }
    const float g = 45.f * sc, drag = 2.6f;  // falling flat out at g / drag, about 17 px a second
    const float keep = expf(-drag * dt);
    for (int i = 0; i < MAXP; i++) {
      Piece& k = P[i];
      if (!k.live) continue;
      k.vy += g * dt;
      k.vx *= keep; k.vy *= keep;
      k.ph += dt * k.sway * 2.f;
      k.x += (k.vx + fsin(k.ph) * 7.f * sc) * dt;
      k.y += k.vy * dt;
      k.spin += k.turn * dt;
      if (k.x < -3 || k.x > W + 3 || k.y > H + 2) { k.live = false; continue; }
      if (k.vy > 0 && p.flag && sweep <= 0 && k.y >= 0) {
        int x = (int)k.x;
        if (x < 0 || x >= W) continue;
        if (k.y >= H - 1 - height[x]) {
          // settle, sliding down a step if a neighbouring column is lower
          if (x > 0 && height[x - 1] + 1 < height[x]) x--;
          else if (x < W - 1 && height[x + 1] + 1 < height[x]) x++;
          const int y = H - 1 - height[x];
          if (y >= 0) {
            pile[y * W + x] = toRGB(mul(k.c, 0.35f + 0.4f * fabsf(fcos(k.spin))));
            height[x]++;
            if (height[x] > H / 4) sweep = 1.5f;  // deep enough: sweep it away
          }
          k.live = false;
        }
      }
    }
  }
  void draw(RGB* out, const Params& p) override {
    if (!P) { memset(out, 0, sizeof(RGB) * W * H); return; }
    if (p.flag) {
      const float f = sweep > 0 ? sweep / 1.5f : 1.f;
      for (int i = 0; i < W * H; i++) {
        const RGB c = pile[i];
        out[i] = f >= 1.f ? c : RGB{(uint8_t)(c.r * f), (uint8_t)(c.g * f), (uint8_t)(c.b * f)};
      }
    } else memset(out, 0, sizeof(RGB) * W * H);
    for (int i = 0; i < MAXP; i++) {
      const Piece& k = P[i];
      if (!k.live) continue;
      const float face = fabsf(fcos(k.spin));  // flat-on 1, edge-on 0
      float b = 0.25f + 0.75f * face;
      Col c = mul(k.c, b);
      if (p.flag2 && face > 0.97f) c = add(c, {200, 200, 200});  // glitter: a flash as it faces you
      // a flake two pixels long, its direction turning with it
      const int x = (int)k.x, y = (int)k.y;
      blendPx(out, W, H, x, y, c, 1.f);
      const float o = k.spin * 0.5f;
      blendPx(out, W, H, x + (fcos(o) > 0 ? 1 : 0), y + (fcos(o) > 0 ? 0 : 1), c, 0.4f + 0.6f * face);
    }
  }
};

}  // namespace fx

FX_REGISTER(confetti, fx::effect<fx::Confetti>("confetti", "Confetti")
    .group("glow", 99)
    .amount(0)
    .amount2(40)
    .flag(1)
    .card(R"card(tog2:'Pile up',tog3:'Glitter',cc:['Colour 1','Colour 2','Colour 3'],cl:['Colour 1','Colour 2','Colour 3'],amt:'Style',amtOpts:['Bursts from the corners','Bursts in the air','Steady fall'],amt2:'How much',pals:[['Party','#ff0000','#0000ff'],['Gold and silver','#ffc83c','#dce1eb'],['Pastel','#ffaac8','#aadcff'],['Red, white and blue','#ff1e28','#1e50ff'],['Christmas','#ff1e14','#1edc32'],['Pink and gold','#ff50aa','#ffc850'],['Blue and silver','#3c8cff','#dce6ff'],['Neon','#ff00c8','#aaff00']])card"));
