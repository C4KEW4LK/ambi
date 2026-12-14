#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Predator and prey
// A meadow of rabbits and foxes. Grass grows back where it was eaten; rabbits eat it and breed; foxes eat
// rabbits and breed. The numbers rise and crash in turn, in waves that spread across the field. Amount =
// cell size, amount2 = how fast the grass grows back, flag = a graph of the two populations.
// Each animal has energy: every tick it uses some, it gains some by eating, it has young (sharing its
// energy) when it has plenty, and it dies when it runs out. Rabbits move to the neighbouring cell with
// the most grass, foxes to a rabbit if one is next to them. If either dies out, a few are brought back.
class PredatorPrey : public Effect {
  enum { EMPTY = 0, RABBIT = 1, FOX = 2 };
  static const int HIST = 256;
  uint8_t *kind = nullptr, *energy = nullptr, *grass = nullptr, *moved = nullptr;
  int gw = 0, gh = 0, cs = 0, tickId = 0, rabbits = 0, foxes = 0;
  float tickAcc = 0, sinceFoxes = 0, sinceRabbits = 0;
  uint16_t hr[HIST], hf[HIST];  // history, oldest first
  int nh = 0, histAcc = 0;
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {  // grass, prey, predators
        {{40, 160, 40}, {235, 235, 225}, {255, 110, 20}},   // meadow: rabbits and foxes
        {{0, 90, 160}, {150, 255, 200}, {255, 60, 60}},     // sea: fish and sharks
        {{200, 170, 60}, {255, 255, 255}, {200, 40, 20}},   // savanna
        {{90, 130, 60}, {200, 160, 110}, {90, 90, 100}},    // woodland: deer and wolves
        {{0, 255, 120}, {0, 180, 255}, {255, 0, 160}},      // neon
        {{160, 80, 20}, {255, 220, 120}, {150, 0, 0}},      // autumn
        {{200, 220, 235}, {120, 90, 60}, {40, 40, 50}},     // snow: hares and wolves
        {{120, 120, 120}, {255, 255, 255}, {40, 40, 40}},   // mono
    };
    return P[i % NUM_PALETTES];
  }
  void place(int what, int n) {
    for (int k = 0; k < n; k++) {
      const int i = (int)(rng.f() * gw * gh) % (gw * gh);
      if (kind[i] == EMPTY) { kind[i] = (uint8_t)what; energy[i] = (uint8_t)(what == RABBIT ? 20 : 40); }
    }
  }
  void build(int size) {
    free(kind); free(energy); free(grass); free(moved);
    cs = size; gw = W / cs; gh = H / cs;
    const int n = gw * gh;
    kind = (uint8_t*)calloc(n, 1); energy = (uint8_t*)calloc(n, 1); grass = (uint8_t*)malloc(n); moved = (uint8_t*)calloc(n, 1);
    if (!kind || !energy || !grass || !moved) { release(); return; }
    for (int i = 0; i < n; i++) grass[i] = (uint8_t)(rng.f() * 255.f);
    place(RABBIT, n / 12); place(FOX, n / 80 + 2);
    nh = 0; histAcc = 0; sinceFoxes = sinceRabbits = 0;
  }
  // a random free neighbour (4 ways), or the one with the most grass, or with a rabbit; -1 none
  int pick(int i, int want) {
    const int x = i % gw, y = i / gw;
    const int nb[4] = {x > 0 ? i - 1 : i + gw - 1, x < gw - 1 ? i + 1 : i - gw + 1, y > 0 ? i - gw : i + gw * (gh - 1), y < gh - 1 ? i + gw : i - gw * (gh - 1)};
    const int r = (int)(rng.next() & 3);
    int best = -1, bg = -1;
    for (int k = 0; k < 4; k++) {
      const int j = nb[(k + r) & 3];
      if (want == RABBIT) { if (kind[j] == RABBIT) return j; continue; }
      if (kind[j] != EMPTY) continue;
      if (want < 0) return j;  // any free cell
      if (grass[j] > bg) { bg = grass[j]; best = j; }
    }
    return best;
  }
  void tick(float regrow) {
    const int n = gw * gh;
    tickId = (tickId + 1) & 255;
    if (!tickId) { memset(moved, 0, n); tickId = 1; }
    const int g = (int)regrow;
    for (int i = 0; i < n; i++) grass[i] = (uint8_t)(grass[i] + g > 255 ? 255 : grass[i] + g);
    // visit every cell once, in a scrambled order (a stride with no common factor), so no direction is favoured
    int stride = 7919;
    while (n % stride == 0) stride += 2;
    int i = (int)(rng.next() % n);
    rabbits = foxes = 0;
    for (int k = 0; k < n; k++, i = (i + stride) % n) {
      if (kind[i] == EMPTY || moved[i] == tickId) continue;
      if (kind[i] == RABBIT) {
        int e = energy[i] - 1;
        if (grass[i] > 50) { e += grass[i] >> 5; grass[i] = 0; }
        if (e <= 0) { kind[i] = EMPTY; continue; }
        const int j = pick(i, 0);
        if (j < 0) { energy[i] = (uint8_t)(e > 60 ? 60 : e); rabbits++; continue; }
        kind[j] = RABBIT; moved[j] = (uint8_t)tickId;
        if (e > 30) { energy[j] = (uint8_t)(e / 2); energy[i] = (uint8_t)(e - e / 2); moved[i] = (uint8_t)tickId; rabbits += 2; }  // young left behind
        else { energy[j] = (uint8_t)(e > 60 ? 60 : e); kind[i] = EMPTY; rabbits++; }
      } else {
        int e = energy[i] - 1;
        int j = pick(i, RABBIT);
        if (j >= 0) e += 14;  // caught one
        else j = pick(i, -1);
        if (e <= 0) { kind[i] = EMPTY; continue; }
        if (e > 90) e = 90;
        if (j < 0) { energy[i] = (uint8_t)e; foxes++; continue; }
        kind[j] = FOX; moved[j] = (uint8_t)tickId;
        if (e > 55) { energy[j] = (uint8_t)(e / 2); energy[i] = (uint8_t)(e - e / 2); moved[i] = (uint8_t)tickId; foxes += 2; }
        else { energy[j] = (uint8_t)e; kind[i] = EMPTY; foxes++; }
      }
    }
  }

 public:
  ~PredatorPrey() { release(); }
  void release() override {
    free(kind); free(energy); free(grass); free(moved);
    kind = energy = grass = moved = nullptr; cs = 0;
  }
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override { release(); W = w; H = h; T = 0; tickAcc = 0; }
  void step(float dt, const Params& p) override {
    static const int SZ[3] = {1, 2, 4};
    const int size = SZ[optIndex(p.amount, 3)];
    if (size != cs || !kind) build(size);
    if (!kind) return;
    T += dt;
    tickAcc += dt * 12.f;  // ticks a second at 1x
    int guard = 0;
    while (tickAcc >= 1.f && guard++ < 4) {
      tickAcc -= 1.f;
      tick(1.f + p.amount2 * 7.f);
      // keep both alive: bring back a few of whichever died out
      const int n = gw * gh;
      sinceFoxes = foxes ? 0 : sinceFoxes + 1;
      sinceRabbits = rabbits ? 0 : sinceRabbits + 1;
      if (sinceRabbits > 30) { place(RABBIT, n / 30); sinceRabbits = 0; }
      if (sinceFoxes > 60 && rabbits > n / 20) { place(FOX, n / 200 + 3); sinceFoxes = 0; }
      if (++histAcc >= 3) {  // a point of the graph every 3 ticks
        histAcc = 0;
        if (nh == HIST) { memmove(hr, hr + 1, sizeof(hr[0]) * (HIST - 1)); memmove(hf, hf + 1, sizeof(hf[0]) * (HIST - 1)); nh--; }
        hr[nh] = (uint16_t)(rabbits > 65535 ? 65535 : rabbits); hf[nh] = (uint16_t)(foxes > 65535 ? 65535 : foxes); nh++;
      }
    }
    if (tickAcc > 4.f) tickAcc = 0;
  }
  void draw(RGB* out, const Params& p) override {
    memset(out, 0, sizeof(RGB) * W * H);
    if (!kind) return;
    Col C[3];
    for (int k = 0; k < 3; k++) C[k] = p.direct ? directCol(p, k) : pal(p.palette)[k];
    const Col soil = mul(C[0], 0.08f);
    const int ox = (W - gw * cs) / 2, oy = (H - gh * cs) / 2;
    for (int gy = 0; gy < gh; gy++)
      for (int gx = 0; gx < gw; gx++) {
        const int i = gy * gw + gx;
        Col c = kind[i] == RABBIT ? C[1] : kind[i] == FOX ? C[2] : mix(soil, mul(C[0], 0.6f), grass[i] / 255.f);
        const RGB r = toRGB(c);
        for (int yy = 0; yy < cs; yy++)
          for (int xx = 0; xx < cs; xx++) out[(oy + gy * cs + yy) * W + ox + gx * cs + xx] = r;
      }
    if (p.flag && nh > 1) {  // the graph: the bottom quarter darkened, a line for each kind
      const int gh2 = H / 4 < 8 ? 8 : H / 4, top = H - gh2;
      for (int y = top; y < H; y++) for (int x = 0; x < W; x++) { RGB& o = out[y * W + x]; o = {(uint8_t)(o.r / 4), (uint8_t)(o.g / 4), (uint8_t)(o.b / 4)}; }
      int mr = 1, mf = 1;
      for (int k = 0; k < nh; k++) { if (hr[k] > mr) mr = hr[k]; if (hf[k] > mf) mf = hf[k]; }
      const int shown = nh < W ? nh : W, first = nh - shown;
      float lr = -1, lf = -1;
      for (int k = 0; k < shown; k++) {
        const int x = W - shown + k;
        const float yr = H - 1 - (float)hr[first + k] / mr * (gh2 - 2), yf = H - 1 - (float)hf[first + k] / mf * (gh2 - 2);
        if (lr >= 0) { blendLine(out, W, H, x - 0.5f, lr, x + 0.5f, yr, C[1], 1.f); blendLine(out, W, H, x - 0.5f, lf, x + 0.5f, yf, C[2], 1.f); }
        lr = yr; lf = yf;
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(predator_prey, fx::effect<fx::PredatorPrey>("predatorprey", "Predator and prey")
    .group("science", 98)
    .amount(50)
    .amount2(35)
    .flag(1)
    .card(R"card(tog2:'Population graph',cc:['Grass','Prey','Predators'],cl:['Grass','Prey','Predators'],amt:'Cell size',amtOpts:['1 pixel','2 pixels','4 pixels'],amt2:'Grass grows back',pals:[['Meadow','#28a028','#ff6e14'],['Sea','#005aa0','#ff3c3c'],['Savanna','#c8aa3c','#c82814'],['Woodland','#5a823c','#5a5a64'],['Neon','#00ff78','#ff00a0'],['Autumn','#a05014','#960000'],['Snow','#c8dceb','#282832'],['Mono','#787878','#ffffff']])card"));
