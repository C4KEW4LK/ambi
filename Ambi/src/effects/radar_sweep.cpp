#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Radar sweep
// A radar screen: a beam turning round the centre with a fading afterglow, lighting up blips that fade
// until the beam comes round again. Amount = number of blips, amount2 = afterglow length, amount3 =
// screen (round, or the whole panel), flag = range rings and cross lines, flag2 = the blips move.
// A pixel's glow is how long ago the beam passed it: its angle behind the beam, as a fraction of a turn.
class RadarSweep : public Effect {
  static const int MAXB = 24;
  struct Blip { float x, y, vx, vy, lit; };
  Blip b[MAXB];
  float beam = 0;  // turns
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {
        {{40, 255, 80}, {190, 255, 160}, {20, 110, 40}},   // green phosphor
        {{255, 150, 20}, {255, 220, 140}, {120, 60, 10}},  // amber
        {{40, 150, 255}, {190, 230, 255}, {20, 60, 120}},  // blue
        {{255, 40, 30}, {255, 190, 160}, {110, 20, 15}},   // red
        {{30, 230, 230}, {200, 255, 255}, {15, 90, 100}},  // cyan
        {{220, 230, 240}, {255, 255, 255}, {80, 90, 100}}, // white
        {{170, 70, 255}, {230, 190, 255}, {70, 30, 120}},  // violet
        {{255, 60, 170}, {255, 200, 230}, {110, 25, 75}},  // pink
    };
    return P[i % NUM_PALETTES];
  }
  void place(Blip& k, float R, bool edge) {
    const float a = rng.f() * 6.2832f, r = edge ? R : R * (0.15f + 0.8f * sqrtf(rng.f()));
    k.x = fcos(a) * r; k.y = fsin(a) * r;
    // heading roughly across the screen, 1.5 to 5 px a second (on a 64 px panel)
    const float h = a + 3.1416f + (rng.f() - 0.5f) * 1.6f, s = (1.5f + 3.5f * rng.f()) * R / 31.f;
    k.vx = fcos(h) * s; k.vy = fsin(h) * s;
    k.lit = 0;
  }

 public:
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; beam = 0;
    const float R = (W < H ? W : H) * 0.5f;
    for (auto& k : b) place(k, R, false);
  }
  float radius(const Params& p) const {
    return optIndex(p.amount3, 2) == 0 ? (W < H ? W : H) * 0.5f - 0.5f : sqrtf((float)(W * W + H * H)) * 0.5f;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    const float R = radius(p);
    const float prev = beam;
    beam += dt * 0.25f;  // a turn every 4 seconds at 1x
    const float fade = expf(-dt / 2.2f);
    const int n = (int)(p.amount * MAXB + 0.5f);
    for (int i = 0; i < n; i++) {
      Blip& k = b[i];
      if (p.flag2) { k.x += k.vx * dt; k.y += k.vy * dt; }
      if (k.x * k.x + k.y * k.y > R * R * 1.02f) place(k, R * 0.98f, true);
      k.lit *= fade;
      // the beam passed it this step: its angle in turns, clockwise from up (as the beam turns)
      float a = fastAtan2(k.x, -k.y) * 0.15915494f;
      if (a < 0) a += 1.f;
      float d = a - (prev - floorf(prev));
      if (d < 0) d += 1.f;
      if (d <= beam - prev) k.lit = 1.f;
    }
    beam -= floorf(beam);
  }
  void draw(RGB* out, const Params& p) override {
    Col C[3];
    for (int k = 0; k < 3; k++) C[k] = p.direct ? directCol(p, k) : pal(p.palette)[k];
    const float cx = W * 0.5f, cy = H * 0.5f, R = radius(p), R2 = R * R;
    const float trail = 0.03f + 0.6f * p.amount2 * p.amount2;  // turns for the glow to fall to a third
    const float itrail = 1.f / trail;
    const bool grid = p.flag;
    const float ringStep = (W < H ? W : H) * 0.5f / 4.f;  // four rings across the round screen
    const Col bg = mul(C[2], 0.12f);
    float glut[65];  // exp(-t) for t = 0..6
    for (int i = 0; i <= 64; i++) glut[i] = expf(-i * (6.f / 64.f));
    for (int y = 0; y < H; y++) {
      const float dy = y + 0.5f - cy;
      for (int x = 0; x < W; x++) {
        const float dx = x + 0.5f - cx, r2 = dx * dx + dy * dy;
        RGB& o = out[y * W + x];
        if (r2 > R2) { o = {0, 0, 0}; continue; }
        float a = fastAtan2(dx, -dy) * 0.15915494f;  // clockwise from up, in turns
        if (a < 0) a += 1.f;
        float d = beam - a;
        if (d < 0) d += 1.f;
        const float gi = d * itrail * (64.f / 6.f);
        const float glow = gi >= 64.f ? 0.f : glut[(int)gi];
        Col c = add(bg, mul(C[0], glow * 0.75f));
        if (d < 0.004f) c = add(c, mul(C[1], 0.5f));  // the beam's leading edge
        if (grid) {
          const float r = sqrtf(r2);
          const float q = r / ringStep, fr = q - (int)q;
          float line = 0;
          if (q >= 0.5f && (fr < 0.12f || fr > 0.88f)) line = 1.f;
          if (fabsf(dx) < 0.6f || fabsf(dy) < 0.6f) line = 1.f;
          if (line > 0) c = add(c, mul(C[2], 0.45f + glow * 0.4f));
        }
        if (optIndex(p.amount3, 2) == 0 && R2 - r2 < 2.f * R) c = add(c, mul(C[2], 0.6f));  // the screen's rim
        o = toRGB(c);
      }
    }
    const int n = (int)(p.amount * MAXB + 0.5f);
    for (int i = 0; i < n; i++) {
      const Blip& k = b[i];
      if (k.lit < 0.03f) continue;
      dot(out, W, H, cx + k.x, cy + k.y, 1.6f, mul(C[1], 0.5f), k.lit, true);
      dot(out, W, H, cx + k.x, cy + k.y, 0.8f, C[1], k.lit, true);
    }
  }
};

}  // namespace fx

FX_REGISTER(radar_sweep, fx::effect<fx::RadarSweep>("radarsweep", "Radar sweep")
    .group("science", 95)
    .amount(40)
    .amount2(35)
    .amount3(0)
    .flag(1)
    .flag2(1)
    .card(R"card(tog2:'Range rings and cross',tog3:'Moving targets',cc:['Beam','Blips','Grid'],cl:['Beam','Blips','Grid'],amt:'Blips',amtCount:[0,24],amt2:'Afterglow',amt3:'Screen',amt3Opts:['Round','Whole panel'],pals:[['Green','#146e28','#28ff50'],['Amber','#783c0a','#ff9614'],['Blue','#143c78','#2896ff'],['Red','#6e140f','#ff281e'],['Cyan','#0f5a64','#1ee6e6'],['White','#505a64','#dce6f0'],['Violet','#461e78','#aa46ff'],['Pink','#6e194b','#ff3caa']])card"));
