#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Galton board
// Beads drop through rows of pegs, bouncing left or right at each, and pile up in bins into a
// bell curve. When a bin is full the bins empty and it starts again. Amount = rows of pegs,
// amount2 = how fast beads drop, flag = draw the expected curve, flag2 = each bead coloured by the
// bin it will land in (its bounces are decided as it is dropped).
class Galton : public Effect {
  static const int MAXB = 48, MAXBIN = 13, MAXSLOT = 900;
  struct Bd { float t, y, vy, jx; int8_t r, k, kn; uint8_t col; bool on, falling; uint16_t path; };  // path: bounce right at row r if bit r - 1
  Bd bd[MAXB];
  uint8_t* slots = nullptr;
  int cnt[MAXBIN];
  int rows = -1, nb = 0, bwc = 1, cap = 1, phase = 0, total = 0;
  float px = 6, vs = 4, cx = 0, y0 = 8, binTop = 40, relAcc = 0, phT = 0, drain = 0, drainV = 0;
  struct Pal { Col bg, peg, a, b, curve; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{4, 3, 10}, {120, 130, 160}, {0, 0, 0}, {0, 0, 0}, {255, 255, 255}, true},       // rainbow
        {{14, 7, 3}, {200, 160, 80}, {200, 205, 215}, {120, 125, 140}, {255, 200, 90}, false},  // wood and brass
        {{2, 4, 12}, {90, 120, 170}, {80, 200, 255}, {30, 90, 220}, {255, 140, 60}, false},     // blue
        {{8, 2, 8}, {150, 90, 140}, {255, 120, 200}, {255, 220, 120}, {140, 255, 220}, false},  // candy
        {{6, 1, 0}, {150, 90, 60}, {255, 120, 20}, {200, 40, 0}, {255, 230, 140}, false},      // ember
        {{2, 6, 2}, {90, 140, 90}, {120, 220, 80}, {40, 150, 60}, {255, 230, 120}, false},     // forest
        {{2, 0, 6}, {120, 80, 170}, {255, 0, 160}, {0, 220, 255}, {255, 240, 0}, false},       // neon
        {{4, 4, 6}, {130, 130, 140}, {240, 240, 245}, {140, 145, 160}, {255, 120, 60}, false}, // mono
    };
    return P[i % NUM_PALETTES];
  }
  // custom colours: background, pegs (and the curve), beads from one colour to the other
  int customColours() const override { return 4; }
  static Pal use(const Params& p) {
    if (!p.direct) return pal(p.palette);
    const Col peg = directCol(p, 1);
    return {directCol(p, 0), peg, directCol(p, 2), directCol(p, 3), mix(peg, Col{255, 255, 255}, 0.5f), false};
  }
  void paletteColours(int i, uint8_t* rgb) const override {
    const Pal& P = pal(i);
    putCol(rgb, 0, P.bg); putCol(rgb, 1, P.peg);
    putCol(rgb, 2, P.rainbow ? hueCol(0.f) : P.a); putCol(rgb, 3, P.rainbow ? hueCol(0.75f) : P.b);
  }
  float pegX(int r, int k) const { return cx + (k - r * 0.5f) * px; }
  float pegY(int r) const { return y0 + r * vs; }
  float binX(int j) const { return cx + (j - rows * 0.5f) * px; }
  int binLeft(int j) const { return (int)floorf(binX(j) - px * 0.5f) + 1; }
  void layout(int n) {
    rows = n; nb = n + 1;
    px = floorf(fminf((W - 4) / (float)nb, 10.f));
    if (px < 3) px = 3;
    bwc = (int)px - 1;
    cx = floorf(W * 0.5f) + ((nb & 1) ? 0.5f : 0.f);
    float hop = fmaxf(6.f, H * 0.1f);
    vs = clampf(H * 0.5f / n, 3.f, px * 0.95f);
    y0 = hop + vs;
    binTop = pegY(n - 1) + vs * 0.9f;
    cap = bwc * (int)(H - 1 - binTop);
    if (cap > MAXSLOT) cap = MAXSLOT;
    restart();
  }
  void restart() {
    for (int j = 0; j < MAXBIN; j++) cnt[j] = 0;
    for (auto& b : bd) b.on = false;
    total = 0; phase = 0; phT = 0; drain = 0; drainV = 0;
  }
  void slotPos(int j, int s, int& x, int& y) const {
    int row = s / bwc, col = s % bwc;
    if (row & 1) col = bwc - 1 - col;
    x = binLeft(j) + col; y = H - 1 - row;
  }
 public:
  ~Galton() { free(slots); }
  void release() override { free(slots); slots = nullptr; rows = -1; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; rows = -1;
    if (!slots) slots = (uint8_t*)malloc(MAXBIN * MAXSLOT);
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!slots) return;
    static const int RW[4] = {6, 8, 10, 12};
    int n = RW[optIndex(p.amount, 4)];
    if (n != rows) layout(n);
    const float hopT = 0.2f;
    if (phase == 0) {
      relAcc += dt * (1.5f + 20.f * p.amount2);
      while (relAcc >= 1.f) {
        relAcc -= 1.f;
        for (auto& b : bd)
          if (!b.on) {
            b = {};
            b.on = true; b.r = 0; b.k = 0; b.kn = 0; b.t = 0; b.col = rng.next() & 255; b.jx = rng.f() - 0.5f;
            b.path = (uint16_t)(rng.next() & ((1u << rows) - 1));
            if (p.flag2) {  // colour by where it will land: left bin one end of the colours, right bin the other
              int bin = 0;
              for (int r = 0; r < rows; r++) bin += (b.path >> r) & 1;
              b.col = (uint8_t)(bin * 255 / rows);
            }
            break;
          }
      }
    } else relAcc = 0;
    for (auto& b : bd) {
      if (!b.on) continue;
      if (!b.falling) {
        b.t += dt / hopT;
        if (b.t >= 1.f) {
          b.t -= 1.f; b.k = b.kn; b.r++;
          if (b.r > rows) {  // past the last row: drop into the bin
            b.falling = true; b.y = binTop - 1.f; b.vy = H * 0.3f;
          } else b.kn = b.k + ((b.path >> (b.r - 1)) & 1);  // the bounce decided when it was dropped
        }
      } else {
        b.vy += H * 3.f * dt; b.y += b.vy * dt;
        int j = b.k;
        int top = H - 1 - cnt[j] / bwc;
        if (b.y >= top) {
          b.on = false;
          if (phase == 0 && cnt[j] < cap) {
            slots[j * MAXSLOT + cnt[j]] = b.col; cnt[j]++; total++;
            if (cnt[j] >= cap) { phase = 1; phT = 0; }
          }
        }
      }
    }
    if (phase == 1) { phT += dt; if (phT > 4.f) { phase = 2; drain = 0; drainV = 0; } }
    else if (phase == 2) {
      drainV += H * 2.f * dt; drain += drainV * dt;
      if (drain > H) restart();
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal P = use(p);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg);
    if (!slots || rows < 0) return;
    auto beadCol = [&](uint8_t c) { return P.rainbow ? mul(hueCol(c / 255.f), 0.9f) : mix(P.a, P.b, c / 255.f); };
    // funnel
    float fy = y0 - vs - 0.5f, fw = fminf(W * 0.18f, 14.f);
    blendLine(out, W, H, cx - fw, 0.f, cx - 1.6f, fy, P.peg, 0.7f);
    blendLine(out, W, H, cx + fw, 0.f, cx + 1.6f, fy, P.peg, 0.7f);
    if (phase == 0)  // beads waiting in the funnel
      for (int y = 0; y < (int)fy; y++) {
        float hw = lerpf(fw, 1.6f, y / fy) - 1.f;
        for (int x = (int)ceilf(cx - hw); x < cx + hw; x++) blendPx(out, W, H, x, y, beadCol((uint8_t)(hash2(x, y) * 255)), 0.85f);
      }
    // pegs
    for (int r = 0; r < rows; r++)
      for (int k = 0; k <= r; k++) dot(out, W, H, pegX(r, k), pegY(r), 0.75f, P.peg, 1.f, false);
    // bin walls
    for (int j = 0; j <= nb; j++) {
      int x = binLeft(j) - 1;
      for (int y = (int)binTop; y < H; y++) blendPx(out, W, H, x, y, P.peg, 0.45f);
    }
    // beads in the bins
    const int off = (int)drain;
    for (int j = 0; j < nb; j++)
      for (int s = 0; s < cnt[j]; s++) {
        int x, y; slotPos(j, s, x, y);
        y += off;
        if (y < H) out[y * W + x] = toRGB(beadCol(slots[j * MAXSLOT + s]));
      }
    // beads on their way down
    for (const auto& b : bd) {
      if (!b.on) continue;
      float x, y;
      if (b.falling) { x = binX(b.k) + b.jx * (bwc - 1) * 0.8f; y = b.y; }
      else {
        float xa, ya, xb, yb;
        if (b.r == 0) { xa = cx; ya = fy; } else { xa = pegX(b.r - 1, b.k); ya = pegY(b.r - 1) - 1.2f; }
        if (b.r < rows) { xb = pegX(b.r, b.kn); yb = pegY(b.r) - 1.2f; } else { xb = binX(b.kn); yb = binTop; }
        x = lerpf(xa, xb, b.t);
        y = lerpf(ya, yb, b.t * b.t) - 0.35f * vs * fsin(3.1416f * b.t) * (b.r > 0 ? 1.f : 0.f);
      }
      dot(out, W, H, x, y, 0.7f, beadCol(b.col), 1.f, false);
    }
    // expected heights: total x binomial probability, smoothed into a curve
    if (p.flag && total > 0 && phase < 2) {
      double c = 1.0, tot = 1.0;
      for (int i = 0; i < rows; i++) tot *= 2.0;
      float hx[MAXBIN], hy[MAXBIN];
      for (int j = 0; j < nb; j++) {
        hx[j] = binX(j);
        hy[j] = H - (float)(total * c / tot) / bwc;
        c = c * (rows - j) / (j + 1);
      }
      for (int j = 0; j + 1 < nb; j++)
        for (int s = 0; s < 6; s++) {  // Catmull-Rom between bin centres
          float t0 = s / 6.f, t1 = (s + 1) / 6.f;
          auto cr = [&](const float* a, float t) {
            float p0 = a[j > 0 ? j - 1 : j], p1 = a[j], p2 = a[j + 1], p3 = a[j + 2 < nb ? j + 2 : j + 1];
            return 0.5f * (2 * p1 + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (-p0 + 3 * p1 - 3 * p2 + p3) * t * t * t);
          };
          blendLine(out, W, H, cr(hx, t0), cr(hy, t0), cr(hx, t1), cr(hy, t1), P.curve, 0.75f);
        }
    }
  }
};

}  // namespace fx

FX_REGISTER(galton, fx::effect<fx::Galton>("galton", "Galton board")
    .group("physics", 80)
    .amount(33)
    .amount2(50)
    .flag(1)
    .psram()
    .card(R"card(tog2:'Show the bell curve',tog3:'Colour by landing bin',cc:['Background','Pegs','Bead colour 1','Bead colour 2'],cl:['Background','Pegs','Beads'],amt:'Rows of pegs',amtOpts:['6','8','10','12'],amt2:'Bead rate',pals:[['Rainbow','#ff3c3c','#3cc8ff'],['Wood and brass','#c8a050','#c8cdd7'],['Blue','#1e5adc','#50c8ff'],['Candy','#ff78c8','#ffdc78'],['Ember','#ff7814','#c82800'],['Forest','#78dc50','#28963c'],['Neon','#ff00a0','#00dcff'],['Mono','#f0f0f5','#8c91a0']])card"));
