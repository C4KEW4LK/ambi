#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Word clock
// The time in words on a grid of letters: IT IS TWENTY PAST SEVEN. Amount = how visible the unlit
// letters are, flag = a dot in a corner for each minute past the five.
class WordClock : public Effect {
  enum { IT, IS, HALF, TEN_M, QUARTER, TWENTY, FIVE_M, MINUTES, TO, PAST, H1, H2, H3, H4, H5, H6, H7, H8, H9, H10, H11, H12, OCLOCK, NW };
  static const char* word(int i) {
    static const char* Wd[NW] = {"IT", "IS", "HALF", "TEN", "QUARTER", "TWENTY", "FIVE", "MINUTES", "TO", "PAST", "ONE", "TWO", "THREE",
                                 "FOUR", "FIVE", "SIX", "SEVEN", "EIGHT", "NINE", "TEN", "ELEVEN", "TWELVE", "OCLOCK"};
    return Wd[i];
  }
  static const int MAXC = 32 * 21;
  char* grid = nullptr;     // the letters
  int8_t* owner = nullptr;  // which word each letter belongs to (-1 filler)
  float* lit = nullptr;     // how lit each letter is (fades)
  int cols = 0, rows = 0, cw = 8, ch = 8, sc = 1, ox = 0, oy = 0;
  bool small = false;
  bool layout(int c, int r) {
    if (c * r > MAXC) return false;
    for (int i = 0; i < c * r; i++) { owner[i] = -1; grid[i] = 0; }
    int x = 0, y = 0;
    for (int w = 0; w < NW; w++) {
      int len = (int)strlen(word(w));
      if (x > 0 && x + 1 + len <= c) x += 1;          // a filler letter between words
      else if (x > 0 && x + len <= c) {}               // or none, if that's what fits
      else if (x > 0) { x = 0; y++; }
      if (y >= r || len > c) return false;
      for (int k = 0; k < len; k++) { grid[y * c + x + k] = word(w)[k]; owner[y * c + x + k] = (int8_t)w; }
      x += len;
    }
    Rng rr; rr.s = 0xC0FFEEu;
    const char* F = "AEIOURSTLNMDCBHPGKWY";
    for (int i = 0; i < c * r; i++) if (!grid[i]) grid[i] = F[rr.next() % 20];
    cols = c; rows = r;
    return true;
  }
  void wordsFor(int h, int m, bool* on) const {
    for (int i = 0; i < NW; i++) on[i] = false;
    on[IT] = on[IS] = true;
    const int f = m / 5;
    if (f >= 7) h++;
    static const int MW[12][3] = {{OCLOCK, -1, -1}, {FIVE_M, MINUTES, PAST}, {TEN_M, MINUTES, PAST}, {QUARTER, PAST, -1},
                                  {TWENTY, MINUTES, PAST}, {TWENTY, FIVE_M, PAST}, {HALF, PAST, -1}, {TWENTY, FIVE_M, TO},
                                  {TWENTY, MINUTES, TO}, {QUARTER, TO, -1}, {TEN_M, MINUTES, TO}, {FIVE_M, MINUTES, TO}};
    for (int k = 0; k < 3; k++) if (MW[f][k] >= 0) on[MW[f][k]] = true;
    if (f == 5 || f == 7) on[MINUTES] = true;
    int hh = h % 12; if (hh == 0) hh = 12;
    on[H1 + hh - 1] = true;
  }
  int curM = -1, curH = -1;
  struct Pal { Col bg, on, off; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 0, 0}, {255, 240, 210}, {70, 66, 60}, false},   // warm white
        {{0, 0, 0}, {0, 0, 0}, {60, 60, 70}, true},          // rainbow
        {{2, 1, 0}, {255, 170, 40}, {70, 40, 10}, false},    // amber
        {{0, 1, 4}, {90, 200, 255}, {20, 50, 80}, false},    // ice
        {{0, 1, 0}, {80, 255, 120}, {20, 50, 26}, false},    // green
        {{1, 0, 1}, {255, 110, 170}, {70, 26, 44}, false},   // rose
        {{1, 0, 3}, {180, 120, 255}, {44, 30, 70}, false},   // violet
        {{1, 0, 0}, {255, 50, 30}, {70, 16, 10}, false},     // red
    };
    return P[i % NUM_PALETTES];
  }
 public:
  ~WordClock() { release(); }
  void release() override { free(grid); grid = nullptr; owner = nullptr; lit = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; curM = curH = -1;
    if (!grid) {
      grid = (char*)malloc(MAXC * (1 + 1 + sizeof(float)));
      if (!grid) { cols = rows = 0; return; }
      owner = (int8_t*)(grid + MAXC);
      lit = (float*)(grid + 2 * MAXC);
    }
    small = false;
    // big letters (5 x 7 in 8 x 8) if the words fit, else small ones (3 x 5 in 4 x 6)
    if (layout(W / 8, H / 8)) { cw = 8; ch = 8; }
    else { small = true; cw = 4; ch = 6; layout(W / 4, H / 6); }
    ox = (W - cols * cw) / 2; oy = (H - rows * ch) / 2;
    for (int i = 0; i < MAXC; i++) lit[i] = 0;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!grid) return;
    bool on[NW];
    int h = p.hour, m = p.minute;
    if (!p.epoch) { h = 10; m = 10; }  // no time yet: a classic pose
    wordsFor(h, m, on);
    const float k = fminf(1.f, dt * 2.f * 2.5f);  // fades over about half a second
    for (int i = 0; i < cols * rows; i++) {
      float t = owner[i] >= 0 && on[owner[i]] ? 1.f : 0.f;
      lit[i] += (t - lit[i]) * k;
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg);
    const float offA = p.amount;
    for (int r = 0; r < rows; r++)
      for (int c = 0; c < cols; c++) {
        const int i = r * cols + c;
        Col on = P.rainbow ? hueCol((float)c / cols * 0.8f + (float)r / rows * 0.1f) : P.on;
        Col col = mix(mul(P.off, offA * 1.4f), on, lit[i]);
        if (col.r + col.g + col.b < 1.f) continue;
        const char s[2] = {grid[i], 0};
        if (small) tinyText(out, W, H, ox + c * cw, oy + r * ch, s, col, 1.f);
        else char57(out, W, H, ox + c * cw + 1, oy + r * ch, grid[i], 1, col, 1.f);
      }
    if (p.flag && p.epoch) {
      const int extra = p.minute % 5;
      const int X[4] = {0, W - 1, W - 1, 0}, Y[4] = {0, 0, H - 1, H - 1};
      for (int k = 0; k < extra; k++) blendPx(out, W, H, X[k], Y[k], P.rainbow ? Col{255, 255, 255} : P.on, 1.f);
    }
  }
};

}  // namespace fx

FX_REGISTER(wordclock, fx::effect<fx::WordClock>("wordclock", "Word clock")
    .group("clocks", 10)
    .amount(25)
    .flag(1)
    .fixedSpeed()
    .card(R"card(clock:1,noSpeed:1,tog2:'Minute dots in the corners',cl:['Background','Unlit letters','Lit letters'],amt:'Unlit letters',pals:[['Warm white','#46423c','#fff0d2'],['Rainbow','#ff3c3c','#3cc8ff'],['Amber','#46280a','#ffaa28'],['Ice','#143250','#5ac8ff'],['Green','#14321a','#50ff78'],['Rose','#461a2c','#ff6eaa'],['Violet','#2c1e46','#b478ff'],['Red','#46100a','#ff321e']])card"));
