#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Cellular automata
// Amount = which (Rule 30, Rule 90, Rule 110, Langton's ant, turmites, Brian's Brain,
// cyclic), amount2 = cell size.
class Automata : public Effect {
  uint8_t *g = nullptr, *g2 = nullptr;
  RGB* shown = nullptr;  // smooth steps: what is on screen, easing towards each new step
  int gw = 0, gh = 0, cs = 2, kind = 1, chosen = -1, csChosen = -1;
  float acc = 0, since = 0, lastDt = 0.02f, rateNow = 20.f;
  bool shownValid = false;
  int stillSteps = 0;
  // ants
  struct Ant { int x, y, d; };
  Ant ant[3];
  int nAnts = 1, nStates = 2, rule = 0;
  long steps = 0;
  char turns[16];
  struct Pal { Col bg, a, b; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{2, 2, 6}, {0, 0, 0}, {0, 0, 0}, true},             // rainbow
        {{0, 3, 1}, {0, 120, 40}, {170, 255, 170}, false},   // phosphor
        {{4, 2, 10}, {120, 40, 255}, {255, 150, 220}, false}, // violet
        {{6, 2, 0}, {200, 60, 0}, {255, 230, 130}, false},   // amber
        {{0, 2, 8}, {30, 90, 220}, {200, 245, 255}, false},  // ice
        {{6, 0, 3}, {200, 30, 80}, {255, 200, 200}, false},  // rose
        {{4, 2, 0}, {150, 90, 0}, {255, 240, 160}, false},   // gold
        {{2, 2, 3}, {90, 90, 100}, {250, 250, 255}, false},  // mono
    };
    return P[i % NUM_PALETTES];
  }
  void startKind(int k) {
    shownValid = false; stillSteps = 0;
    kind = k; since = 0; acc = 0; steps = 0;
    memset(g, 0, gw * gh);
    if (k == 1 || k == 2) g[(gh - 1) * gw + gw / 2] = 1;  // one cell: the pattern grows from it
    else if (k == 3) for (int x = 0; x < gw; x++) g[(gh - 1) * gw + x] = rng.f() < 0.5f;
    else if (k == 4 || k == 5) {
      static const char* RULES[] = {"RL", "RLR", "LLRR", "LRRRRRLLR", "RRLLLRLLLRRR", "LLRRRLRLRLLR"};
      if (k == 4) { strcpy(turns, "RL"); nAnts = 1; }
      else { rule = 1 + (int)(rng.f() * 5) % 5; strcpy(turns, RULES[rule]); nAnts = 1 + (rng.f() < 0.4f ? 1 : 0); }
      nStates = (int)strlen(turns);
      for (int i = 0; i < nAnts; i++) ant[i] = {gw / 2 + (i ? gw / 5 : 0), gh / 2, (int)(rng.f() * 4) & 3};
    } else if (k == 6) {
      for (int i = 0; i < gw * gh; i++) g[i] = rng.f() < 0.25f ? 1 : 0;
    } else if (k == 7) {
      for (int i = 0; i < gw * gh; i++) g[i] = (uint8_t)(rng.f() * 12) % 12;
    }
  }
  void gen1D(int rl) {
    memmove(g, g + gw, gw * (gh - 1));  // scroll up, new row at the bottom
    uint8_t* prev = g + (gh - 2) * gw;
    uint8_t* row = g + (gh - 1) * gw;
    for (int x = 0; x < gw; x++) {
      int l = prev[(x - 1 + gw) % gw], c = prev[x], r = prev[(x + 1) % gw];
      row[x] = (rl >> (l * 4 + c * 2 + r)) & 1;
    }
    bool any = false;
    for (int x = 0; x < gw && !any; x++) any = row[x];
    if (!any) row[(int)(rng.f() * gw) % gw] = 1;  // died out (Rule 90 on an even ring): a new seed
  }
  void antStep() {
    for (int i = 0; i < nAnts; i++) {
      Ant& a = ant[i];
      uint8_t& c = g[a.y * gw + a.x];
      a.d = (a.d + (turns[c] == 'R' ? 1 : 3)) & 3;
      c = (c + 1) % nStates;
      static const int DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};
      a.x = (a.x + DX[a.d] + gw) % gw; a.y = (a.y + DY[a.d] + gh) % gh;
    }
    steps++;
  }
  void brain() {
    int alive = 0, changed = 0;
    for (int y = 0; y < gh; y++)
      for (int x = 0; x < gw; x++) {
        uint8_t c = g[y * gw + x], o;
        if (c == 1) o = 2;
        else if (c == 2) o = 0;
        else {
          int n = 0;
          for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
              if ((dx || dy) && g[((y + dy + gh) % gh) * gw + (x + dx + gw) % gw] == 1) n++;
          o = n == 2;
        }
        g2[y * gw + x] = o; alive += o == 1; changed += o != c;
      }
    uint8_t* t = g; g = g2; g2 = t;
    if (alive < gw * gh / 60) {  // quietening down: drop in a few random patches
      for (int k = 0; k < 3; k++) {
        int cx = (int)(rng.f() * gw), cy = (int)(rng.f() * gh);
        for (int dy = -3; dy <= 3; dy++)
          for (int dx = -3; dx <= 3; dx++) if (rng.f() < 0.4f) g[((cy + dy + gh) % gh) * gw + (cx + dx + gw) % gw] = 1;
      }
    }
    noteChanges(changed);
  }
  void cyclic() {
    const int N = 12;
    int changed = 0;
    for (int y = 0; y < gh; y++)
      for (int x = 0; x < gw; x++) {
        uint8_t c = g[y * gw + x], nx = (c + 1) % N, o = c;
        static const int DX[8] = {1, -1, 0, 0, 1, 1, -1, -1}, DY[8] = {0, 0, 1, -1, 1, -1, 1, -1};
        for (int k = 0; k < 8; k++)
          if (g[((y + DY[k] + gh) % gh) * gw + (x + DX[k] + gw) % gw] == nx) { o = nx; break; }
        g2[y * gw + x] = o; changed += o != c;
      }
    uint8_t* t = g; g = g2; g2 = t;
    noteChanges(changed);
  }
  // stuck (the spirals can freeze into a pattern that no longer turns): about 2 s with next to
  // nothing changing, then start afresh
  void noteChanges(int changed) {
    stillSteps = changed <= gw * gh / 4000 ? stillSteps + 1 : 0;
    if (stillSteps > 2.f * rateNow) { stillSteps = 0; startKind(kind); }
  }
 public:
  ~Automata() { free(g); free(g2); free(shown); }
  void release() override { free(g); free(g2); free(shown); g = g2 = nullptr; shown = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    free(g); free(g2); free(shown);
    shown = (RGB*)malloc(sizeof(RGB) * W * H); shownValid = false;
    gw = W / cs; gh = H / cs;
    g = (uint8_t*)calloc(gw * gh, 1); g2 = (uint8_t*)calloc(gw * gh, 1);
    if (g && g2) startKind(chosen >= 0 ? chosen + 1 : 1);
  }
  int customBase() const override { return 1; }  // custom colours recolour the Phosphor palette (dark to bright)
  void step(float dt, const Params& p) override {
    T += dt;
    static const int CS[4] = {1, 2, 3, 4};
    const int wantCs = CS[optIndex(p.amount2, 4)], want = optIndex(p.amount, 7);
    if (wantCs != cs || want != chosen) { cs = wantCs; chosen = want; reset(W, H); }
    if (!g || !g2) return;
    since += dt;
    float rate;
    switch (kind) {
      case 1: case 2: case 3: rate = 24.f; break;
      case 4: case 5: rate = 900.f; break;
      case 6: rate = 14.f; break;
      default: rate = 18.f;
    }
    rateNow = rate; lastDt = dt;
    acc += dt * rate;
    int n = 0;
    while (acc >= 1.f && n < 4000) {
      acc -= 1.f; n++;
      switch (kind) {
        case 1: gen1D(30); break;
        case 2: gen1D(90); break;
        case 3: gen1D(110); break;
        case 4: case 5: antStep(); break;
        case 6: brain(); break;
        default: cyclic();
      }
    }
    if ((kind == 4 || kind == 5) && steps > 60000) startKind(kind);  // start afresh
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg);
    if (!g) return;
    const int ox = (W - gw * cs) / 2, oy = (H - gh * cs) / 2;
    for (int y = 0; y < gh; y++)
      for (int x = 0; x < gw; x++) {
        int c = g[y * gw + x];
        if (!c) continue;
        Col col;
        if (kind <= 3) {
          float t = (float)y / gh;
          col = P.rainbow ? hueCol(t * 0.7f + T * 0.01f) : mix(P.a, P.b, t);
        } else if (kind <= 5) {
          float t = (float)c / (nStates - 1);
          col = P.rainbow ? hueCol(t * 0.8f) : mix(P.a, P.b, t);
        } else if (kind == 6) {
          col = c == 1 ? (P.rainbow ? Col{255, 255, 255} : P.b) : mul(P.rainbow ? hueCol(0.6f) : P.a, 0.6f);
        } else {
          float t = c / 12.f;
          col = P.rainbow ? hueCol(t) : (t < 0.5f ? mix(P.a, P.b, t * 2) : mix(P.b, P.a, t * 2 - 1));
        }
        for (int yy = 0; yy < cs; yy++)
          for (int xx = 0; xx < cs; xx++) out[(oy + y * cs + yy) * W + ox + x * cs + xx] = toRGB(col);
      }
    if (kind == 4 || kind == 5)
      for (int i = 0; i < nAnts; i++)
        for (int yy = 0; yy < cs; yy++)
          for (int xx = 0; xx < cs; xx++) out[(oy + ant[i].y * cs + yy) * W + ox + ant[i].x * cs + xx] = {255, 40, 40};
    if (p.flag2) { shownValid = false; return; }  // flag2: sharp steps
    if (kind <= 3) {
      // the 1D rules scroll up a row each step: glide between steps instead (the newest row rises
      // in from the bottom edge)
      const float off = (1.f - clampf(acc, 0.f, 1.f)) * cs;
      const int io = (int)off;
      const int k = (int)((off - io) * 256.f);
      const RGB bg = toRGB(P.bg);
      for (int y = H - 1; y >= 0; y--)
        for (int x = 0; x < W; x++) {
          const int y0 = y - io, y1 = y0 - 1;
          const RGB a = y0 >= 0 ? out[y0 * W + x] : bg, b = y1 >= 0 ? out[y1 * W + x] : bg;
          out[y * W + x] = {(uint8_t)(a.r + (((b.r - a.r) * k) >> 8)), (uint8_t)(a.g + (((b.g - a.g) * k) >> 8)), (uint8_t)(a.b + (((b.b - a.b) * k) >> 8))};
        }
      return;
    }
    if (kind <= 5 || !shown) return;  // the ants run hundreds of steps a second: nothing to ramp
    // Brian's Brain, cyclic: each cell eases to its new colour over about one step
    if (!shownValid) { memcpy(shown, out, sizeof(RGB) * W * H); shownValid = true; return; }
    if (!p.secondary) {
      const int k = (int)(256.f * (1.f - expf(-lastDt * rateNow * 2.2f)));
      for (int i = 0; i < W * H; i++) {
        RGB& s = shown[i]; const RGB& t = out[i];
        s.r += ((t.r - s.r) * k) >> 8; s.g += ((t.g - s.g) * k) >> 8; s.b += ((t.b - s.b) * k) >> 8;
        if (s.r != t.r && abs(t.r - s.r) < 2) s.r = t.r;  // (integer steps would stall just short)
        if (s.g != t.g && abs(t.g - s.g) < 2) s.g = t.g;
        if (s.b != t.b && abs(t.b - s.b) < 2) s.b = t.b;
      }
    }
    memcpy(out, shown, sizeof(RGB) * W * H);
  }
};

}  // namespace fx

FX_REGISTER(automata, fx::effect<fx::Automata>("automata", "Cellular automata")
    .group("computers", 30)
    .amount(0)
    .amount2(33)
    .cycleChoices(60)
    .card(R"card(tog3:'Sharp steps (no ramp)',cl:['Background','Cells','Bright cells'],amt:'Rule',amtOpts:['Rule 30','Rule 90','Rule 110',"Langton's ant",'Turmites (many-colour ants)',"Brian's Brain",'Cyclic spirals'],amt2:'Cell size',amt2Opts:['1 px','2 px','3 px','4 px'],pals:[['Rainbow','#ff3c3c','#3cc8ff'],['Phosphor','#007828','#aaffaa'],['Violet','#7828ff','#ff96dc'],['Amber','#c83c00','#ffe682'],['Ice','#1e5adc','#c8f5ff'],['Rose','#c81e50','#ffc8c8'],['Gold','#965a00','#fff0a0'],['Mono','#5a5a64','#fafaff']])card"));
