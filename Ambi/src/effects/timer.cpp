#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Countdown timer
// Big digits counting down, a band round the edge showing what's left, and a flash at the end.
// Amount = length, flag = pomodoro (25 minutes' work, 5 minutes' break, a longer break every fourth).
class Timer : public Effect {
  float left = 0, total = 0, doneT = -1;
  int lenIdx = -1, phase = 0, rounds = 0;  // phase: 0 work / countdown, 1 short break, 2 long break
  bool pomo = false;
  struct Pal { Col bg, a, b, track; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 0, 0}, {255, 90, 40}, {60, 200, 120}, {30, 20, 18}},     // tomato / green
        {{0, 0, 3}, {60, 160, 255}, {160, 120, 255}, {14, 20, 34}},   // blue
        {{2, 1, 0}, {255, 180, 40}, {255, 230, 160}, {34, 24, 8}},    // amber
        {{0, 0, 0}, {240, 240, 240}, {150, 150, 160}, {24, 24, 26}},  // white
        {{1, 0, 3}, {180, 80, 255}, {255, 120, 200}, {24, 12, 36}},   // violet
        {{0, 1, 0}, {60, 230, 100}, {200, 255, 120}, {12, 28, 14}},   // green
        {{1, 0, 0}, {255, 50, 40}, {255, 160, 100}, {36, 10, 8}},     // red
        {{0, 1, 2}, {30, 220, 200}, {120, 180, 255}, {8, 28, 30}},    // teal
    };
    return P[i % NUM_PALETTES];
  }
  static float lengthMin(int i) { static const float L[10] = {1, 3, 5, 10, 15, 20, 25, 30, 45, 60}; return L[i]; }
  void begin(float minutes) { total = left = minutes * 60.f; doneT = -1; }
 public:
  void reset(int w, int h) override { W = w; H = h; T = 0; lenIdx = -1; }
  void step(float dt, const Params& p) override {
    T += dt;
    const float real = dt * 2.f;  // runs at 1x (no speed slider)
    const int li = optIndex(p.amount, 10);
    if (li != lenIdx || p.flag != pomo) {
      lenIdx = li; pomo = p.flag; phase = 0; rounds = 0;
      begin(pomo ? 25.f : lengthMin(li));
    }
    if (doneT >= 0) {
      doneT += real;
      if (pomo && doneT > 4.f) {  // on to the next part
        if (phase == 0) { rounds++; phase = rounds % 4 == 0 ? 2 : 1; begin(phase == 2 ? 15.f : 5.f); }
        else { phase = 0; begin(25.f); }
      }
      return;
    }
    left -= real;
    if (left <= 0) { left = 0; doneT = 0; }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg);
    const Col c = phase == 0 ? P.a : P.b;
    // band round the edge, starting at the top middle and going clockwise; it empties as time runs
    const float frac = total > 0 ? left / total : 0.f;
    const int per = 2 * (W + H) - 4;
    const float flash = doneT >= 0 ? (doneT < 30.f ? 0.5f + 0.5f * cosf(doneT * 6.2832f * 1.5f) : 0.25f + 0.15f * sinf(doneT * 2.f)) : 1.f;
    for (int k = 0; k < per; k++) {
      // position k along the edge from the top middle
      int x, y, kk = (k + W / 2) % per;
      if (kk < W) { x = kk; y = 0; }
      else if (kk < W + H - 1) { x = W - 1; y = kk - W + 1; }
      else if (kk < 2 * W + H - 2) { x = W - 1 - (kk - (W + H - 1)) - 1; y = H - 1; }
      else { x = 0; y = H - 1 - (kk - (2 * W + H - 2)) - 1; }
      bool on = (float)k / per < frac || doneT >= 0;
      Col col = on ? mul(c, doneT >= 0 ? flash : 1.f) : P.track;
      for (int t = 0; t < 2; t++) {
        int xx = x + (x == 0 ? t : (x == W - 1 ? -t : 0)), yy = y + (y == 0 ? t : (y == H - 1 ? -t : 0));
        blendPx(out, W, H, xx, yy, col, 1.f);
      }
    }
    // digits: minutes and seconds (rounded up, so it shows 0:00 only at the end)
    int secs = (int)ceilf(left);
    char buf[16];
    snprintf(buf, sizeof(buf), "%d:%02d", secs / 60, secs % 60);
    const int n = (int)strlen(buf);
    const int s = W >= 100 ? 3 : 2;
    int width = 0;
    for (int i = 0; i < n; i++) width += (buf[i] == ':' ? 3 : 6) * s;
    width -= s;
    int x = (W - width) / 2 + (buf[0] == '1' ? 0 : 0), y = (H - 7 * s) / 2 + (W >= H ? 2 : 0);
    const float a = doneT >= 0 ? flash : 1.f;
    for (int i = 0; i < n; i++) {
      if (buf[i] == ':') { char57(out, W, H, x - 2 * s, y, ':', s, mul(c, a), 1.f); x += 3 * s; continue; }
      char57(out, W, H, x, y, buf[i], s, mul(c, a), 1.f);
      x += 6 * s;
    }
    // label
    const char* lab = doneT >= 0 && !pomo ? "DONE" : (pomo ? (phase == 0 ? "WORK" : (phase == 1 ? "BREAK" : "LONG BREAK")) : nullptr);
    if (lab) tinyText(out, W, H, (W - (int)strlen(lab) * 4 + 1) / 2, y - 9, lab, mul(c, 0.8f), 1.f);
    if (pomo)  // finished rounds of four
      for (int k = 0; k < 4; k++) {
        bool done = k < rounds % 4 || (rounds > 0 && rounds % 4 == 0 && phase == 2);
        dot(out, W, H, W * 0.5f + (k - 1.5f) * 6.f, y + 7.f * s + 6.f, 1.4f, done ? P.a : P.track, 1.f, false);
      }
  }
};

}  // namespace fx

FX_REGISTER(timerFx, fx::effect<fx::Timer>("timerFx", "Timer")
    .group("clocks", 40)
    .amount(67)
    .fixedSpeed()
    .card(R"card(clock:1,noSpeed:1,restart:1,tog2:'Pomodoro (25 min work, 5 min break)',cl:['Background','Track','Digits'],amt:'Length',amtOpts:['1 min','3 min','5 min','10 min','15 min','20 min','25 min','30 min','45 min','1 hour'],pals:[['Tomato','#ff5a28','#3cc878'],['Blue','#3ca0ff','#a078ff'],['Amber','#ffb428','#ffe6a0'],['White','#f0f0f0','#9696a0'],['Violet','#b450ff','#ff78c8'],['Green','#3ce664','#c8ff78'],['Red','#ff3228','#ffa064'],['Teal','#1edcc8','#78b4ff']])card"));
