#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Pong clock
// Two paddles rally a ball, and the score is the time: hours on the left, minutes on the right. Just
// before the minute changes, the left paddle misses, so the right "scores" the new minute; before the
// hour changes, the right paddle misses instead. Amount = digit size, flag = net, flag2 = ball trail,
// flag3 = seconds (a thin bar along the bottom).
// Each paddle aims for where the ball will cross its line (bounces off the top and bottom worked out),
// with a little error so rallies vary. The one due to miss aims well away instead.
class PongClock : public Effect {
  float bx = 0, by = 0, vx = 0, vy = 0;  // ball
  float py[2] = {0, 0};                   // paddle centres
  float aim[2] = {0, 0};                  // where each paddle is heading
  float wait = 0;                         // after a point: pause before serving
  float tx[6], ty[6];                     // the trail
  int missing = -1;                       // the paddle letting the ball through (-1 none)
  int lastMin = -1;
  bool missed = false;                    // this minute's point has been played
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {  // paddles and ball, digits, net
        {{255, 255, 255}, {255, 255, 255}, {110, 110, 110}},  // classic
        {{60, 255, 90}, {60, 255, 90}, {20, 110, 40}},        // green screen
        {{255, 160, 20}, {255, 160, 20}, {110, 60, 10}},      // amber
        {{0, 230, 255}, {255, 0, 200}, {80, 0, 120}},         // neon
        {{120, 170, 255}, {220, 230, 255}, {40, 60, 110}},    // blue
        {{255, 60, 40}, {255, 200, 180}, {110, 20, 15}},      // red
        {{255, 180, 200}, {180, 220, 255}, {100, 90, 120}},   // pastel
        {{255, 210, 100}, {255, 240, 200}, {110, 80, 30}},    // gold
    };
    return P[i % NUM_PALETTES];
  }
  // where the ball will be (y) when it reaches x = tx, bouncing between top and bottom
  float predict(float tx) const {
    if (vx == 0) return by;
    const float t = (tx - bx) / vx;
    if (t < 0) return by;
    float y = by + vy * t;
    const float lo = 1.f, hi = H - 2.f, span = hi - lo;
    y -= lo;
    float m = fmodf(y, 2.f * span);
    if (m < 0) m += 2.f * span;
    return lo + (m > span ? 2.f * span - m : m);
  }
  void serve(int towards) {
    bx = W * 0.5f; by = H * (0.3f + 0.4f * rng.f());
    const float s = W * 0.55f;  // across the panel in under two seconds
    vx = towards ? s : -s;
    vy = (rng.f() - 0.5f) * s * 0.9f;
    for (int i = 0; i < 6; i++) { tx[i] = bx; ty[i] = by; }
  }

 public:
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; wait = 0.5f; missing = -1; lastMin = -1; missed = false;
    py[0] = py[1] = aim[0] = aim[1] = H * 0.5f;
    serve(1);
  }
  void step(float dt, const Params& p) override {
    T += dt;
    // who should miss: in the last seconds before the minute turns
    const bool known = p.epoch != 0;
    const int sec = known ? p.second : (int)T % 60, minute = known ? p.minute : (int)(T / 60.f) % 60;
    if (minute != lastMin) { lastMin = minute; missing = -1; missed = false; }
    if (sec >= 56 && missing < 0 && !missed) missing = minute == 59 ? 1 : 0;  // before the hour the right misses
    if (wait > 0) {
      wait -= dt;
      if (wait <= 0) serve(rng.f() < 0.5f ? 0 : 1);
      return;
    }
    const float ph = H * 0.22f, half = ph * 0.5f;
    const float lx = 2.5f, rx = W - 3.5f;
    for (int i = 5; i > 0; i--) { tx[i] = tx[i - 1]; ty[i] = ty[i - 1]; }
    tx[0] = bx; ty[0] = by;
    bx += vx * dt; by += vy * dt;
    if (by < 1.f) { by = 2.f - by; vy = -vy; }
    if (by > H - 2.f) { by = 2.f * (H - 2.f) - by; vy = -vy; }
    // paddles: head for where the ball will cross, or (the one missing) well away from it
    for (int s = 0; s < 2; s++) {
      const bool coming = s == 0 ? vx < 0 : vx > 0;
      float target = H * 0.5f;
      if (coming) {
        const float y = predict(s == 0 ? lx : rx);
        if (missing == s) target = y < H * 0.5f ? y + ph * 1.6f : y - ph * 1.6f;
        else target = y + aim[s];
      }
      const float sp = H * 1.2f * dt;
      py[s] += clampf(target - py[s], -sp, sp);
      py[s] = clampf(py[s], half, H - half);
    }
    // hits and misses
    if (vx < 0 && bx <= lx + 1.f) {
      if (missing != 0 && fabsf(by - py[0]) <= half + 1.f) {
        bx = 2.f * (lx + 1.f) - bx; vx = -vx;
        vy += (by - py[0]) / half * W * 0.2f;  // off the paddle's edge: a steeper angle
        aim[1] = (rng.f() - 0.5f) * ph * 0.6f;
      } else if (bx < -2.f) { wait = 1.f; missing = -1; missed = true; }
    }
    if (vx > 0 && bx >= rx - 1.f) {
      if (missing != 1 && fabsf(by - py[1]) <= half + 1.f) {
        bx = 2.f * (rx - 1.f) - bx; vx = -vx;
        vy += (by - py[1]) / half * W * 0.2f;
        aim[0] = (rng.f() - 0.5f) * ph * 0.6f;
      } else if (bx > W + 2.f) { wait = 1.f; missing = -1; missed = true; }
    }
    vy = clampf(vy, -W * 0.5f, W * 0.5f);
  }
  void draw(RGB* out, const Params& p) override {
    memset(out, 0, sizeof(RGB) * W * H);
    Col C[3];
    for (int k = 0; k < 3; k++) C[k] = p.direct ? directCol(p, k) : pal(p.palette)[k];
    // the score: the time
    char hs[8], ms[8];
    if (p.epoch) {
      snprintf(hs, sizeof hs, "%02d", p.h24 ? p.hour : (p.hour + 11) % 12 + 1);
      snprintf(ms, sizeof ms, "%02d", p.minute);
    } else { strcpy(hs, "--"); strcpy(ms, "--"); }
    static const int SC[3] = {1, 2, 3};
    int s = SC[optIndex(p.amount, 3)];
    while (s > 1 && (7 * s + 2 > H / 2 || 11 * s + 4 > W / 2)) s--;  // two digits in each half, under half the height
    const int dw = 11 * s;  // two digits, a column apart
    const int y0 = 2;
    for (int i = 0; i < 2; i++) {
      char57(out, W, H, W / 4 - dw / 2 + i * 6 * s, y0, hs[i], s, C[1], 1.f);
      char57(out, W, H, 3 * W / 4 - dw / 2 + i * 6 * s, y0, ms[i], s, C[1], 1.f);
    }
    if (p.flag)  // the net: a dashed line down the middle
      for (int y = 0; y < H; y++) if ((y / 2) % 2 == 0) blendPx(out, W, H, W / 2, y, C[2], 1.f);
    if (p.flag3 && p.epoch) {  // seconds along the bottom
      const int n = (int)((p.second + p.secFrac) / 60.f * W);
      for (int x = 0; x < n; x++) blendPx(out, W, H, x, H - 1, C[2], 0.8f);
    }
    const float ph = H * 0.22f;
    for (int s2 = 0; s2 < 2; s2++) {
      const int x = s2 == 0 ? 1 : W - 3;
      const int ya = (int)(py[s2] - ph * 0.5f + 0.5f), yb = (int)(py[s2] + ph * 0.5f + 0.5f);
      for (int y = ya; y < yb; y++) { blendPx(out, W, H, x, y, C[0], 1.f); blendPx(out, W, H, x + 1, y, C[0], 1.f); }
    }
    if (wait > 0) return;
    if (p.flag2)
      for (int i = 5; i >= 0; i--) {
        const float a = 0.5f * (1.f - i / 6.f);
        blendPx(out, W, H, (int)tx[i], (int)ty[i], C[0], a * 0.6f);
        blendPx(out, W, H, (int)tx[i] + 1, (int)ty[i], C[0], a * 0.6f);
        blendPx(out, W, H, (int)tx[i], (int)ty[i] + 1, C[0], a * 0.6f);
        blendPx(out, W, H, (int)tx[i] + 1, (int)ty[i] + 1, C[0], a * 0.6f);
      }
    const int x = (int)(bx - 0.5f), y = (int)(by - 0.5f);  // a 2 x 2 ball
    blendPx(out, W, H, x, y, C[0], 1.f); blendPx(out, W, H, x + 1, y, C[0], 1.f);
    blendPx(out, W, H, x, y + 1, C[0], 1.f); blendPx(out, W, H, x + 1, y + 1, C[0], 1.f);
  }
};

}  // namespace fx

FX_REGISTER(pong_clock, fx::effect<fx::PongClock>("pongclock", "Pong clock")
    .group("clocks", 75)
    .fixedSpeed()
    .amount(100)
    .flag(1)
    .card(R"card(clock:1,noSpeed:1,tog2:'Net',tog3:'Ball trail',tog4:'Seconds along the bottom',cc:['Paddles and ball','Digits','Net'],cl:['Paddles and ball','Digits','Net'],amt:'Digit size',amtOpts:['Small','Medium','Large'],pals:[['Classic','#6e6e6e','#ffffff'],['Green screen','#146e28','#3cff5a'],['Amber','#6e3c0a','#ffa014'],['Neon','#ff00c8','#00e6ff'],['Blue','#283c6e','#78aaff'],['Red','#6e140f','#ff3c28'],['Pastel','#ffb4c8','#b4dcff'],['Gold','#6e501e','#ffd264']])card"));
