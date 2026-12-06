#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Pitch trail (sound)
// The note being sung, hummed or whistled, drawn as a line on a piano roll. Amount = range (voice,
// whistle, wide), flag = show the note's name.
class PitchTrail : public Effect {
  static const int L = 128;
  float note[L], conf[L];
  int head = 0;
  float acc = 0, shown = -1, hold = 0;
  struct Pal { Col bg, grid, key; bool rainbow; Col a; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{1, 1, 4}, {16, 16, 26}, {60, 60, 70}, true, {0, 0, 0}},
        {{0, 2, 0}, {0, 24, 6}, {0, 70, 20}, false, {80, 255, 120}},
        {{3, 1, 0}, {28, 14, 4}, {80, 40, 10}, false, {255, 180, 60}},
        {{0, 0, 4}, {10, 18, 34}, {40, 60, 100}, false, {120, 210, 255}},
        {{2, 0, 4}, {20, 8, 30}, {60, 30, 90}, false, {200, 120, 255}},
        {{4, 0, 0}, {30, 6, 6}, {90, 20, 20}, false, {255, 90, 70}},
        {{4, 0, 3}, {30, 6, 20}, {90, 20, 60}, false, {255, 120, 200}},
        {{1, 1, 2}, {20, 20, 24}, {70, 70, 80}, false, {240, 240, 250}},
    };
    return P[i % NUM_PALETTES];
  }
  static void range(int r, float& lo, float& hi) {
    static const float R[3][2] = {{40, 76}, {72, 100}, {36, 96}};
    lo = R[r][0]; hi = R[r][1];
  }
 public:
  void reset(int w, int h) override { W = w; H = h; T = 0; head = 0; for (int i = 0; i < L; i++) { note[i] = -1; conf[i] = 0; } }
  int customBase() const override { return 1; }  // custom colours recolour the Green palette (dark to bright)
  void step(float dt, const Params& p) override {
    T += dt;
    const float real = dt * 2.f;
    const AudioFrame* A = heard(p);
    float n = -1, c = 0;
    if (A && A->pitch > 50.f && A->pitchConf > 0.5f && A->level > 0.05f) { n = 69.f + 12.f * log2f(A->pitch / 440.f); c = A->pitchConf; }
    // the note's name holds a moment after the sound stops
    if (n > 0) { shown = n; hold = 1.2f; } else if ((hold -= real) <= 0) shown = -1;
    acc += real * 30.f;  // columns per second
    while (acc >= 1.f) { acc -= 1.f; head = (head + 1) % L; note[head] = n; conf[head] = c; }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg);
    float lo, hi;
    range(optIndex(p.amount, 3), lo, hi);
    const bool wide = W >= H;
    const int K = 5;  // keyboard strip
    const int len = wide ? W - K : H - K, across = wide ? H : W;
    auto pos = [&](float n) { return (n - lo) / (hi - lo) * (across - 1); };  // 0 = low
    auto put = [&](int t, float q, Col c, float a) {  // t along time (0 = oldest), q across (pitch)
      int x, y;
      if (wide) { x = K + t; y = (int)(H - 1 - q); } else { x = (int)q; y = K + t; }
      blendPx(out, W, H, x, y, c, a);
    };
    // grid: a line for each C, and a keyboard
    for (int n = (int)ceilf(lo); n <= (int)hi; n++) {
      const int pc = n % 12;
      const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
      float q = pos((float)n);
      for (int k = 0; k < K - 1; k++) {
        int x, y;
        if (wide) { x = k; y = (int)(H - 1 - q); } else { x = (int)q; y = k; }
        blendPx(out, W, H, x, y, black ? mul(P.key, 0.3f) : add(P.key, {60, 60, 60}), 1.f);
      }
      if (pc == 0) for (int t = 0; t < len; t++) put(t, q, P.grid, 1.f);
    }
    if (!heard(p)) { noMic(out, W, H, p); return; }
    // the trail (newest at the far end)
    float prevQ = -1;
    for (int t = 0; t < len; t++) {
      int i = (head - (len - 1 - t) + L * 4) % L;
      if (t >= L) break;
      if (note[i] < 0) { prevQ = -1; continue; }
      float q = pos(note[i]);
      if (q < -2 || q > across + 1) { prevQ = -1; continue; }
      float pc = fmodf(note[i] + 0.5f, 12.f) / 12.f;
      Col c = P.rainbow ? hueCol(pc) : P.a;
      float a = 0.4f + 0.6f * (float)t / len;
      if (prevQ >= 0 && fabsf(q - prevQ) < across * 0.25f) {
        float q0 = fminf(q, prevQ), q1 = fmaxf(q, prevQ);
        for (float qq = q0; qq <= q1; qq += 0.5f) put(t, qq, c, a);
      } else put(t, q, c, a);
      prevQ = q;
    }
    if (p.flag && shown > 0) {
      static const char* NM[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
      int ni = (int)lroundf(shown);
      char buf[16];
      snprintf(buf, sizeof(buf), "%s%d", NM[((ni % 12) + 12) % 12], ni / 12 - 1);
      Col c = P.rainbow ? hueCol((float)(((ni % 12) + 12) % 12) / 12.f) : P.a;
      if (wide) tinyText(out, W, H, W - 4 * (int)strlen(buf) - 1, 1, buf, c, 1.f);
      else tinyText(out, W, H, W - 4 * (int)strlen(buf) - 1, H - 7, buf, c, 1.f);
    }
  }
};

}  // namespace fx

FX_REGISTER(pitchtrail, fx::effect<fx::PitchTrail>("pitchtrail", "Pitch trail")
    .group("sound", 100)
    .amount(0)
    .flag(1)
    .psram()
    .fixedSpeed()
    .card(R"card(sound:1,noSpeed:1,tog2:'Show the note',cl:['Background','Grid','Trail'],amt:'Range',amtOpts:['Voice (E2 - E5)','Whistle (C5 - E7)','Wide (C2 - C7)'],pals:[['Rainbow notes','#ff3c3c','#3cc8ff'],['Green','#00460a','#50ff78'],['Amber','#501e04','#ffb43c'],['Blue','#0a1222','#78d2ff'],['Violet','#140820','#c878ff'],['Red','#1e0606','#ff5a46'],['Pink','#1e0614','#ff78c8'],['White','#141418','#f0f0fa']])card"));
