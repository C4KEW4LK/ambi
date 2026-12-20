#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Sand drawing
// A steel ball rolls through a tray of sand, as on a kinetic sand table, carving a groove with a
// little ridge of sand pushed up each side: spirals, rose curves, spirograph loops, twisted polygons,
// wave sweeps, Lissajous figures. When a pattern is finished it rests a while, then a rake sweeps the
// tray smooth (leaving fine raked lines) for the next one. The sand is a height map lit from the top
// left. Amount = lines per pattern (how many loops / rows); amount2 = which pattern (or all, in turn);
// amount3 = when the next one starts (when this one is finished, or every so many minutes).
class SandDrawing : public Effect {
  enum { SPIRAL_OUT, SPIRAL_IN, ROSE, SPIRO, POLYGON, SWEEP, LISSA, NPAT };
  enum { TRAVEL, DRAW, HOLD, RAKE };
  float* h = nullptr;  // sand height: 0 smooth, negative a groove
  int phase = TRAVEL, pat = 0, lastPat = -1;
  float u = 0, hold = 0, rakeX = 0;
  float bx = 0, by = 0, sinceCarve = 0;  // the ball
  float patSpeed = 60.f;  // pixels a second while drawing this pattern
  float patT = 0;         // real seconds since this pattern started
  float usedAmount = -1;  // the Lines per pattern it was drawn with
  int usedChoice = -2;    // the Pattern choice it was drawn for (-1 = all, in turn)
  bool keepPat = false;   // after the rake, the same pattern again (Lines per pattern was changed)
  // this pattern's parameters
  float loops = 8, k = 3, rot = 0, rr = 0.6f, dd = 0.5f, fa = 3, fb = 2, ph = 0, norm = 1, wob = 0;
  int sides = 4, rows = 8, dir = 1;
  struct Pal { Col dark, mid, light, ball; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{80, 54, 26}, {190, 150, 92}, {245, 215, 160}, {205, 210, 220}},  // beach sand
        {{60, 62, 70}, {160, 160, 156}, {235, 235, 228}, {130, 140, 160}}, // white sand
        {{6, 6, 8}, {46, 44, 48}, {140, 140, 152}, {255, 190, 110}},       // black sand, copper ball
        {{74, 22, 8}, {180, 84, 40}, {245, 160, 100}, {215, 220, 230}},    // red desert
        {{20, 40, 26}, {70, 110, 80}, {160, 200, 160}, {230, 220, 200}},  // green sand
        {{90, 50, 50}, {200, 140, 135}, {250, 215, 205}, {200, 210, 220}}, // pink sand
        {{4, 10, 30}, {30, 60, 120}, {120, 170, 230}, {255, 220, 140}},   // moonlit
        {{60, 40, 6}, {170, 120, 30}, {250, 220, 120}, {80, 80, 90}},     // gold
    };
    return P[i % NUM_PALETTES];
  }
  float scale() const { return H / 64.f; }
  static const int NCHANGE = 5;
  static float changeSecs(int i) { static const float S[NCHANGE] = {0, 30, 60, 120, 300}; return S[i]; }  // 0: when finished
  float ballR() const { return 1.7f * scale(); }
  // pattern point for u in 0..1, in -1..1 (round = keep it nearly circular on a wide panel)
  void pt(float t, float& x, float& y, bool& round) const {
    const float TAU = 6.2831853f;
    round = true;
    switch (pat) {
      case SPIRAL_OUT: case SPIRAL_IN: {
        const float a = TAU * loops * t * dir + rot;
        float r = pat == SPIRAL_OUT ? t : 1.f - t;
        r *= 1.f - wob + wob * fsin(k * a);
        x = r * fcos(a); y = r * fsin(a); break;
      }
      case ROSE: {  // r = cos(k a) over d turns, slowly turning as it goes so the petals fill in
        const float a = TAU * loops * t;
        const float r = fcos(k * a);
        const float s = rot + t * TAU / (2.f * k) * dir;
        x = r * fcos(a + s); y = r * fsin(a + s); break;
      }
      case SPIRO: {  // hypotrochoid: a circle of radius rr rolling inside the unit circle
        const float a = TAU * loops * t * dir;
        const float q = (1.f - rr) / rr;
        x = ((1.f - rr) * fcos(a + rot) + dd * fcos(q * a - rot)) / norm;
        y = ((1.f - rr) * fsin(a + rot) - dd * fsin(q * a - rot)) / norm; break;
      }
      case POLYGON: {  // a polygon shrinking and turning a little each lap
        const float lap = loops * t, a = TAU * lap * dir;
        const float seg = TAU / sides, m = a - floorf(a / seg) * seg - seg * 0.5f;
        const float r = (1.f - 0.95f * t) * fcos(3.14159265f / sides) / fcos(m);
        const float s = rot + lap * 0.12f * dir;
        x = r * fcos(a + s); y = r * fsin(a + s); break;
      }
      case SWEEP: {  // back and forth across the whole tray, in waves
        round = false;
        const float f = t * rows;
        int i = (int)f; if (i >= rows) i = rows - 1;
        float g = f - i; if (i & 1) g = 1.f - g;
        x = (g * 2.f - 1.f) * dir;
        y = -1.f + 2.f * (i + 0.5f + 0.5f * smoothstepf(0.f, 1.f, (f - i - 0.97f) / 0.03f)) / rows + wob * fsin(x * k * 3.14159265f + i * ph) / rows;
        break;
      }
      default: {  // Lissajous, its phase drifting so the figure turns into a woven band
        const float a = TAU * loops * t;
        x = fsin(fa * a + ph + t * TAU * 0.5f); y = fsin(fb * a); break;
      }
    }
  }
  // patterns keep their true shape (the same scale across and down: circles stay round), centred;
  // only the sweep, rows raked across the tray, fills it edge to edge
  void toPx(float nx, float ny, bool round, float& px, float& py) const {
    const float m = 4.f * scale(), s = fminf(W, H) * 0.5f - m;
    const float sx = round ? s : W * 0.5f - m;
    const float sy = round ? s : H * 0.5f - m;
    px = W * 0.5f + nx * sx; py = H * 0.5f + ny * sy;
  }
  void target(float t, float& px, float& py) const { float x, y; bool r; pt(t, x, y, r); toPx(x, y, r, px, py); }
  // choice: -1 = each pattern in turn, else that one (with new random details each time)
  void pickPattern(float amount, int choice) {
    int p;
    if (keepPat && lastPat >= 0) p = lastPat;
    else if (choice >= 0) p = choice;
    else p = (lastPat + 1) % NPAT;
    keepPat = false;
    pat = lastPat = p;
    usedAmount = amount; usedChoice = choice; patT = 0;
    dir = rng.f() < 0.5f ? 1 : -1;
    rot = rng.f() * 6.2832f; wob = 0; ph = rng.f() * 6.2832f;
    const float d = 0.5f + amount;  // detail
    switch (pat) {
      case SPIRAL_OUT: case SPIRAL_IN:
        loops = roundf(6.f + 8.f * d * scale());
        if (rng.f() < 0.5f) { wob = 0.08f + 0.1f * rng.f(); k = (float)(3 + (int)(rng.f() * 5)); }
        break;
      case ROSE: {
        static const float K[][2] = {{2, 1}, {3, 1}, {4, 1}, {5, 1}, {5, 2}, {7, 3}, {3, 2}};
        const int c = (int)(rng.f() * 7) % 7;
        k = K[c][0] / K[c][1];
        loops = K[c][1] * (((int)K[c][0] * (int)K[c][1]) % 2 ? 1.f : 2.f) * roundf(3.f + 5.f * d);  // repeats, each turned a little
        break;
      }
      case SPIRO: {
        // from fewest lobes to most: Lines per pattern picks among them, give or take one
        static const float R[][2] = {{2, 5}, {3, 7}, {3, 8}, {4, 9}, {3, 10}, {5, 12}};
        const int c = (int)clampf(amount * 5.f + (rng.f() - 0.5f) * 2.f + 0.5f, 0.f, 5.f);
        rr = R[c][0] / R[c][1]; loops = R[c][0];
        dd = rr * (0.6f + 0.35f * rng.f()); norm = 1.f - rr + dd;
        break;
      }
      case POLYGON: sides = 3 + (int)(rng.f() * 4) % 4; loops = roundf(8.f + 10.f * d); break;
      case SWEEP: rows = (int)(6.f + 8.f * d * scale()); k = 1.f + (int)(rng.f() * 3); wob = 1.2f; break;
      default: {
        static const float L[][2] = {{3, 2}, {5, 4}, {3, 4}, {5, 6}, {1, 2}};
        const int c = (int)(rng.f() * 5) % 5;
        fa = L[c][0]; fb = L[c][1]; loops = roundf(2.f + 3.f * d);
        break;
      }
    }
    // measure the path, so the ball's pace can be set to finish in about a minute (at 1x) whatever the
    // pattern: a long one rolls quicker, a short one slower
    float len = 0, px0, py0; target(0.f, px0, py0);
    for (int i = 1; i <= 2000; i++) { float x, y; target(i / 2000.f, x, y); len += sqrtf((x - px0) * (x - px0) + (y - py0) * (y - py0)); px0 = x; py0 = y; }
    const float base = 60.f * scale();
    patSpeed = clampf(len / 30.f, base * 0.6f, base * 3.f);
    u = 0; phase = TRAVEL;
  }
  void rakedAt(int x, int y, float& v) const {
    const float yy = y + 1.2f * fsin(x * 0.07f) * scale();
    v = 0.14f * fsin(yy * 6.2832f / (2.5f * scale()));
  }
  // press the ball into the sand at (x, y): a groove under it, sand pushed up beside it
  void carve(float x, float y, float strength) {
    const float r = ballR(), R = r * 1.9f;
    const int x0 = (int)floorf(x - R), x1 = (int)ceilf(x + R), y0 = (int)floorf(y - R), y1 = (int)ceilf(y + R);
    for (int yy = y0; yy <= y1; yy++) {
      if (yy < 0 || yy >= H) continue;
      for (int xx = x0; xx <= x1; xx++) {
        if (xx < 0 || xx >= W) continue;
        const float dx = xx + 0.5f - x, dy = yy + 0.5f - y, d = sqrtf(dx * dx + dy * dy);
        float& v = h[yy * W + xx];
        if (d < r) { const float q = d / r, g = -strength * (1.f - q * q); v += (g - v) * 0.6f; }
        else if (d < R) {
          const float ridge = strength * 0.35f * fsin(3.14159265f * (d - r) / (R - r));
          if (v < ridge) v += (ridge - v) * 0.3f;
        }
      }
    }
  }
  // roll the ball along: towards (tx, ty) at most `budget` pixels; returns what is left of the budget
  float rollTo(float tx, float ty, float budget, float strength) {
    const float dx = tx - bx, dy = ty - by, d = sqrtf(dx * dx + dy * dy);
    const float m = fminf(d, budget);
    if (d > 1e-4f) { bx += dx / d * m; by += dy / d * m; }
    sinceCarve += m;
    if (sinceCarve >= 0.4f) { sinceCarve = 0; carve(bx, by, strength); }
    return budget - m;
  }

 public:
  ~SandDrawing() { release(); }
  void release() override { free(h); h = nullptr; }
  void reset(int w, int hh) override {
    W = w; H = hh; T = 0;
    if (!h) h = (float*)malloc(sizeof(float) * W * H);
    if (!h) return;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) rakedAt(x, y, h[y * W + x]);
    bx = W * 0.5f; by = H * 0.5f; lastPat = -1; phase = TRAVEL; keepPat = false;
    pat = -1;  // picked at the first step, from the settings
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!h) return;
    const int choice = optIndex(p.amount2, NPAT + 1) - 1;
    const float every = changeSecs(optIndex(p.amount3, NCHANGE));
    if (pat < 0) pickPattern(p.amount, choice);
    patT += p.realDt;
    if (phase != RAKE) {
      // a new Pattern choice, or new Lines per pattern: rake the tray smooth and start again with it;
      // timed: rake when the time is up, finished or not
      if (choice != usedChoice) { phase = RAKE; rakeX = -3.f * scale(); }
      else if (fabsf(p.amount - usedAmount) > 0.02f) { phase = RAKE; rakeX = -3.f * scale(); keepPat = true; }
      else if (every > 0.f && patT >= every) { phase = RAKE; rakeX = -3.f * scale(); }
    }
    const float speed = 60.f * scale();  // travelling to the start, and the rake
    float budget = (phase == DRAW ? patSpeed : speed) * dt;
    if (phase == TRAVEL) {  // roll lightly to where the pattern starts
      float tx, ty; target(0.f, tx, ty);
      budget = rollTo(tx, ty, budget, 0.35f);
      if (fabsf(bx - tx) + fabsf(by - ty) < 0.05f) phase = DRAW;
    }
    if (phase == DRAW) {
      for (int it = 0; it < 4000 && budget > 1e-4f && u < 1.f; it++) {
        // step u so each move is about 0.4 px
        const float e = 1e-4f;
        float x0, y0, x1, y1; target(u, x0, y0); target(fminf(1.f, u + e), x1, y1);
        const float len = sqrtf((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0));
        const float du = clampf(e * 0.4f / fmaxf(len, 1e-5f), 1e-6f, 0.01f);
        const float nu = fminf(1.f, u + du);
        float tx, ty; target(nu, tx, ty);
        const float before = budget;
        budget = rollTo(tx, ty, budget, 1.f);
        if (fabsf(bx - tx) + fabsf(by - ty) < 1e-3f) u = nu;
        else break;  // out of budget part way
        if (before - budget <= 0 && nu >= 1.f) break;
      }
      if (u >= 1.f) { phase = HOLD; hold = 0; }
    } else if (phase == HOLD) {
      hold += dt;
      if (every == 0.f && hold > 8.f) { phase = RAKE; rakeX = -3.f * scale(); }  // timed: held until the time is up
    } else if (phase == RAKE) {
      const float nx = rakeX + speed * 0.6f * dt;
      const int a = (int)ceilf(rakeX), b = (int)floorf(nx);
      for (int x = a < 0 ? 0 : a; x <= b && x < W; x++)
        for (int y = 0; y < H; y++) rakedAt(x, y, h[y * W + x]);
      rakeX = nx;
      // a little bank of sand pushed along in front of the rake
      for (int x = (int)ceilf(rakeX); x < (int)(rakeX + 3.f * scale()) && x < W; x++) {
        if (x < 0) continue;
        const float q = (x - rakeX) / (3.f * scale()), bank = 0.45f * (1.f - q);
        for (int y = 0; y < H; y++) { float& v = h[y * W + x]; if (v < bank) v += (bank - v) * 0.5f; }
      }
      if (bx < rakeX + 2.f) bx = fminf(rakeX + 2.f, W - 1.f);  // the rake nudges the ball along
      if (rakeX > W + 3.f * scale()) pickPattern(p.amount, choice);
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    if (!h) { for (int i = 0; i < W * H; i++) out[i] = {0, 0, 0}; return; }
    const Col stops[3] = {P.dark, P.mid, P.light};
    for (int y = 0; y < H; y++) {
      const float* r0 = h + (y > 0 ? y - 1 : y) * W;
      const float* r1 = h + y * W;
      const float* r2 = h + (y < H - 1 ? y + 1 : y) * W;
      for (int x = 0; x < W; x++) {
        const int xl = x > 0 ? x - 1 : x, xr = x < W - 1 ? x + 1 : x;
        const float gx = r1[xr] - r1[xl], gy = r2[x] - r0[x];
        const float grain = hash1(x * 131 + y * 977) - 0.5f;
        const float v = 0.6f + 0.45f * (gx + gy) + 0.08f * r1[x] + 0.06f * grain;  // lit from the top left
        out[y * W + x] = toRGB(gradient(stops, 3, v));
      }
    }
    if (phase == RAKE && rakeX > -2.f && rakeX < W + 2.f) {  // the rake: a bar with a shadow
      for (int y = 0; y < H; y++) {
        blendPx(out, W, H, (int)floorf(rakeX) + 1, y, P.dark, 0.5f);
        blendPx(out, W, H, (int)floorf(rakeX), y, mix(P.ball, P.light, 0.3f), 0.9f);
        blendPx(out, W, H, (int)floorf(rakeX) - 1, y, P.ball, 0.6f);
      }
    }
    // the ball: shadow, body, highlight
    const float r = ballR();
    dot(out, W, H, bx + 0.6f, by + 0.7f, r, P.dark, 0.5f, false);
    dot(out, W, H, bx, by, r * 0.9f, mul(P.ball, 0.75f), 1.f, false);
    dot(out, W, H, bx - r * 0.3f, by - r * 0.3f, r * 0.35f, {255, 255, 255}, 0.8f, false);
  }
};

}  // namespace fx

FX_REGISTER(sanddraw, fx::effect<fx::SandDrawing>("sanddraw", "Sand drawing")
    .group("physics", 40)
    .amount2(0)
    .amount3(0)
    .card(R"card(cl:['Shadows','Sand','Highlights'],amt:'Lines per pattern',amt2:'Pattern',amt2Opts:['All, in turn','Spiral out','Spiral in','Rose','Spirograph','Polygon','Sweep','Lissajous'],amt3:'Next pattern',amt3If:[['amount2',0]],amt3Opts:['When finished','Every 30 s','Every 1 min','Every 2 min','Every 5 min'],pals:[['Beach','#be965c','#f5d7a0'],['White sand','#a0a09c','#ebebe4'],['Black sand','#2e2c30','#ffbe6e'],['Red desert','#b45428','#f5a064'],['Green sand','#466e50','#a0c8a0'],['Pink sand','#c88c87','#fad7cd'],['Moonlit','#1e3c78','#78aae6'],['Gold','#aa781e','#fadc78']])card"));
