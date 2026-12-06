#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Hourglass
// Also used for "Sandfall": a full-width box split by a shallow V-shaped shelf with a gap in the middle.
class Hourglass : public Effect {
  uint8_t* g = nullptr;    // 0 empty, 1 glass, 2.. sand shade
  uint8_t* tmp = nullptr;
  float acc = 0, flipT = -1, idle = 0;
  int cxs = 0;
  bool shelf = false;      // true = Sandfall layout
  float gapHalf = 2.f;     // half-width of the shelf gap
  int crossed = 0;         // grains that passed the middle in the last update
  // Sandfall reset: plug the gap, open the floor, let the pile pour out and rain back in at the top
  bool refilling = false, plugged = false, floorOpen = false;
  int queue = 0;           // grains that left through the floor, waiting to rain in at the top
  float settleT = 0;
  // Hourglass timing: grains through the neck are rationed so the top empties in the chosen time
  float budget = 0, grainRate = 0;  // grains allowed per (effect) second
  int timeIdx = -1;
  float neckHalf = 1.2f;            // half-width of the neck, wider for the short times
  bool manual = false;              // flipped by hand (turning the panel over), not by itself
  GrainMotion motion;
  int palIdx = 0;
  float tickLen = 1.f / 30.f;
  struct Pal { Col s0, s1, glass, bg; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{230, 170, 80}, {170, 110, 40}, {60, 70, 90}, {3, 3, 6}},     // desert sand
        {{240, 240, 255}, {150, 170, 210}, {50, 60, 90}, {2, 3, 8}},   // white sand
        {{255, 90, 140}, {170, 40, 120}, {80, 50, 90}, {6, 2, 8}},     // pink
        {{80, 220, 255}, {30, 120, 200}, {40, 70, 100}, {1, 4, 8}},    // blue
        {{120, 240, 100}, {40, 150, 60}, {50, 80, 60}, {1, 6, 2}},     // green
        {{255, 210, 80}, {200, 140, 20}, {80, 70, 50}, {4, 3, 1}},     // gold
        {{200, 130, 255}, {110, 50, 200}, {70, 50, 100}, {4, 1, 8}},   // violet
        {{255, 80, 60}, {170, 20, 20}, {90, 50, 50}, {6, 1, 1}},       // red
    };
    return P[i % NUM_PALETTES];
  }
  // half-width of the glass at row y
  float halfW(int y) const {
    float mid = H * 0.5f, k = fabsf(y + 0.5f - mid) / mid;
    float maxw = fminf(W * 0.5f - 1.f, H * 0.30f);
    return neckHalf + (maxw - neckHalf) * powf(k, 0.85f);  // walls steeper than the sand's resting angle
  }
  bool inside(int x, int y) const {
    if (shelf) {
      if (y <= 0 || x <= 0 || x >= W - 1) return false;
      if (y >= H - 1) return floorOpen && y == H - 1;  // the floor slides open during a reset
      // a shallow V-shaped shelf, two pixels thick so grains can't slip through its steps
      int sy = (int)floorf(shelfUpper(x));
      bool inGap = fabsf(x + 0.5f - cxs) < gapHalf;
      if (inGap) return !(plugged && (y == H / 2 - 1 || y == H / 2));
      return !(y >= sy && y <= sy + 1);
    }
    if (y <= 0 || y >= H - 1) return false;
    return fabsf(x + 0.5f - cxs) < halfW(y);
  }
  static constexpr float SLOPE = 0.15f;  // shelf rise per pixel away from the gap
  float shelfUpper(int x) const {         // y of the shelf top
    float dist = fmaxf(0.f, fabsf(x + 0.5f - cxs) - gapHalf);
    return (H / 2 - 1) - SLOPE * dist;
  }
  // walls are the cells just outside the open space; grains caught in a wall are dropped
  void seatWalls() {
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        uint8_t& v = g[y * W + x];
        bool in = inside(x, y), edge = !in && (inside(x - 1, y) || inside(x + 1, y) || inside(x, y - 1) || inside(x, y + 1));
        if (!in) {
          if (v >= 2) queue++;   // a grain caught where a wall appears re-enters from the top
          v = edge ? 1 : 0;
        } else if (v == 1) v = 0;
      }
  }
  void fill() {
    float y0 = shelf ? H * 0.20f : H * 0.12f;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        bool in = inside(x, y), edge = !in && (inside(x - 1, y) || inside(x + 1, y) || inside(x, y - 1) || inside(x, y + 1));
        g[y * W + x] = edge ? 1 : 0;
        float y1 = shelf ? fminf(shelfUpper(x) - 1.f, H * 0.5f - 2.f) : H * 0.46f;
        if (in && y > y0 && y < y1) g[y * W + x] = 2 + (rng.next() % 4);
      }
  }
  void update(int neck) {
    motion.begin();
    // bottom-up so each grain moves once; alternate scan direction to avoid bias
    bool ltr = rng.next() & 1;
    if (shelf && floorOpen) {
      // grains reaching the open floor leave the box...
      for (int x = 0; x < W; x++) { uint8_t& v = g[(H - 1) * W + x]; if (v >= 2 && (rng.next() & 3) == 0) { v = 0; queue++; } }
      // ...and rain back in across the top
      for (int k = 0; k < W / 12 && queue > 0; k++) {
        int x = 1 + (int)(rng.next() % (W - 2));
        if (g[1 * W + x] == 0) { g[1 * W + x] = 2 + (rng.next() % 4); queue--; }
      }
    }
    for (int y = H - 2; y >= 0; y--)
      for (int i = 0; i < W; i++) {
        int x = ltr ? i : W - 1 - i;
        uint8_t v = g[y * W + x];
        if (v < 2) continue;
        if ((rng.next() & 15) == 0) continue;  // now and then a grain hesitates: no columns moving in lockstep
        int below = (y + 1) * W + x;
        bool cross = y < H / 2 && y + 1 >= H / 2;
        if (shelf) {
          // throttle the flow through the gap
          if (fabsf(y + 0.5f - H * 0.5f) < 1.f && (int)(rng.next() % 8) >= neck) continue;
        } else if (cross) {
          // hourglass: a grain may only pass the neck when the timer's ration allows it
          if (budget < 1.f) continue;
          budget -= 1.f;
        }
        if (g[below] == 0 && inside(x, y + 1)) { g[below] = v; g[y * W + x] = 0; motion.move(y * W + x, below); crossed += cross; continue; }
        int d = (rng.next() & 1) ? 1 : -1;
        for (int k = 0; k < 2; k++, d = -d) {
          int nx = x + d;
          if (nx < 0 || nx >= W) continue;
          if (g[(y + 1) * W + nx] == 0 && inside(nx, y + 1)) { g[(y + 1) * W + nx] = v; g[y * W + x] = 0; motion.move(y * W + x, (y + 1) * W + nx); crossed += cross; d = 0; break; }
        }
        // in the Sandfall box sand settles at a lower angle: allow a step of two sideways while falling one
        if (shelf && d != 0) {
          int dd = (rng.next() & 1) ? 1 : -1;
          for (int k = 0; k < 2; k++, dd = -dd) {
            int n1 = x + dd, n2 = x + 2 * dd;
            if (n2 < 0 || n2 >= W) continue;
            if (g[y * W + n1] == 0 && g[(y + 1) * W + n2] == 0 && inside(n1, y) && inside(n2, y + 1)) {
              g[(y + 1) * W + n2] = v; g[y * W + x] = 0; motion.move(y * W + x, (y + 1) * W + n2); crossed += cross; d = 0; break;
            }
          }
        }
        // grains lying directly on the sloped shelf slide toward the gap
        if (shelf && d != 0 && y < H / 2 && g[below] == 1 && !(plugged && fabsf(x + 0.5f - cxs) < gapHalf + 1.f) && (rng.next() & 1)) {
          int dir = x + 0.5f < cxs ? 1 : -1, nx = x + dir;
          if (g[y * W + nx] == 0 && inside(nx, y)) { g[y * W + nx] = v; g[y * W + x] = 0; motion.move(y * W + x, y * W + nx); }
        }
      }
  }
 public:
  explicit Hourglass(bool shelfLayout = false) : shelf(shelfLayout) {}
  ~Hourglass() { free(g); free(tmp); motion.release(); }
  void release() override { free(g); free(tmp); g = tmp = nullptr; motion.release(); timeIdx = -1; }
  // Hourglass time choices (slider); must match HOURGLASS_TIMES in web_ui.h
  static constexpr int NTIMES = 7;
  static float timeSeconds(int i) { static const float t[NTIMES] = {10, 20, 30, 60, 120, 300, 600}; return t[i]; }
  static int timeIndex(float amount) { int i = (int)(clampf(amount, 0.f, 1.f) * (NTIMES - 1) + 0.5f); return i; }
  int grainsOnTop() const {
    int n = 0;
    for (int y = 0; y < H / 2; y++) for (int x = 0; x < W; x++) n += g[y * W + x] >= 2;
    return n;
  }
  void setTimer() {  // ration for the grains now on top; times are real seconds at 1x (= 0.5 effect speed)
    // turned by hand it runs like a real one: all the sand takes the set time, so a glass turned
    // over half way runs for half the time
    int n = grainsOnTop();
    if (manual) { n = 0; for (int i = 0; i < W * H; i++) n += g[i] >= 2; }
    grainRate = n / (timeSeconds(timeIdx) * 0.5f);
    budget = 0;
  }
  // the panel was turned over (by hand): the sand stays where it is in the room, so in the
  // picture the glass turns 180 degrees at once
  void turnOver() override {
    if (shelf || !g) return;
    for (int i = 0; i < W * H; i++) tmp[i] = g[W * H - 1 - i];
    memcpy(g, tmp, W * H);
    seatWalls();
    flipT = -1; idle = 0;
    setTimer();
    motion.clear();
  }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; acc = 0; flipT = -1; idle = 0;
    refilling = plugged = floorOpen = false; queue = 0; settleT = 0;
    cxs = w / 2;
    free(g); free(tmp);
    g = (uint8_t*)calloc(w * h, 1); tmp = (uint8_t*)calloc(w * h, 1);
    if (!shelf && timeIdx >= 0) neckHalf = timeIdx == 0 ? 3.6f : (timeIdx == 1 ? 2.2f : 1.2f);
    fill();
    motion.alloc(w * h);
    if (!shelf && timeIdx >= 0) setTimer();
  }
  void step(float dt, const Params& p) override {
    T += dt;
    palIdx = p.palette;
    if (!shelf) {
      int ti = timeIndex(p.amount);
      if (ti != timeIdx) { timeIdx = ti; reset(W, H); }  // new time: refill with the right neck
      // turned by hand: the firmware calls turnOver() when the panel is turned upside down
      bool m = p.flag && p.imu;
      if (m != manual) { manual = m; setTimer(); }
    }
    if (flipT >= 0) {
      flipT += dt / 1.6f;
      if (flipT >= 1.f) {  // finish the turn: rotate the grid 180 degrees
        for (int i = 0; i < W * H; i++) tmp[i] = g[W * H - 1 - i];
        memcpy(g, tmp, W * H);
        // the glass is symmetric but W or H may be even: re-seat walls and drop stray grains
        seatWalls();
        flipT = -1; idle = 0;
        setTimer();
        motion.clear();
      }
      return;
    }
    int neck;
    if (shelf) {
      float gh = 1.5f + p.amount * 4.f;      // gap 3..11 px
      if (fabsf(gh - gapHalf) > 0.25f) { gapHalf = gh; seatWalls(); }
      neck = 6;
    } else {
      neck = 1 + (int)(p.amount * 2.f + 0.5f);
    }
    acc += dt;
    // the short hourglass times need the sand to move faster: simulate at 60 steps/s instead of 30
    const float tick = (!shelf && timeIdx >= 0 && timeIdx <= 1) ? 1.f / 60.f : 1.f / 30.f;
    tickLen = tick;
    if (acc > 4.f * tick) acc = 4.f * tick;  // at most 4 steps per frame
    int moved = 0;
    while (acc > tick) {
      acc -= tick;
      if (!shelf) budget = fminf(budget + grainRate * tick, 6.f);
      crossed = 0; update(neck); moved += crossed;
    }
    if (!shelf) {
      // hourglass: turn it over once nothing has fallen through for a while (unless that's done by hand)
      if (moved == 0 && !manual) { idle += dt; if (idle > 2.5f) flipT = 0; } else idle = 0;
      return;
    }
    if (!refilling) {
      if (moved == 0) idle += dt; else idle = 0;
      if (idle > 2.5f) { refilling = plugged = floorOpen = true; settleT = 0; seatWalls(); }
    } else {
      int below = 0;
      for (int y = H / 2 + 1; y < H; y++) for (int x = 0; x < W; x++) below += g[y * W + x] >= 2;
      if (below == 0 && queue == 0) {
        settleT += dt;
        if (settleT > 1.5f) {        // everything is back on top: close the floor, open the gap
          floorOpen = false; seatWalls();
          plugged = false; seatWalls();
          refilling = false; idle = 0;
        }
      }
    }
  }
  // amount2 >= 0.5: smooth steps (grains glide between cells)
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    if (p.amount2 >= 0.5f && flipT < 0) {
      // smooth: still grains in place, grains that moved this step drawn part way along their path
      render(out, P, 0.f, motion.arrived);
      motion.draw(out, W, H, g, clampf(acc / tickLen, 0.f, 1.f), [&](uint8_t v) { return mix(P.s0, P.s1, (v - 2) / 3.f); });
      return;
    }
    float ang = 0.f;
    if (flipT >= 0) { float e = flipT * flipT * (3.f - 2.f * flipT); ang = e * 3.14159f; }
    render(out, P, ang, nullptr);
  }
  void render(RGB* out, const Pal& P, float ang, const uint8_t* hide) {
    float ca = cosf(ang), sa = sinf(ang), mx = W * 0.5f, my = H * 0.5f;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        float dx = x + 0.5f - mx, dy = y + 0.5f - my;
        int sx, sy;
        float shade = 1.f;
        if (shelf) {
          sx = x; sy = y;
        } else {
          // nearest sample of the (possibly rotating) hourglass; aspect kept square
          sx = (int)floorf(mx + dx * ca + dy * sa); sy = (int)floorf(my - dx * sa + dy * ca);
        }
        Col c = P.bg;
        if (sx >= 0 && sy >= 0 && sx < W && sy < H) {
          uint8_t v = g[sy * W + sx];
          if (hide && v >= 2 && hide[sy * W + sx]) v = 0;  // drawn separately, in motion
          if (v == 1) c = P.glass;
          else if (v >= 2) c = mix(P.s0, P.s1, (v - 2) / 3.f);
          else if (inside(sx, sy)) c = add(P.bg, mul(P.glass, 0.12f));
          if (shade < 1.f) c = mul(c, shade);
        }
        out[y * W + x] = toRGB(c);
      }
  }
};

class Sandfall : public Hourglass {
 public:
  Sandfall() : Hourglass(true) {}
};

}  // namespace fx

FX_REGISTER(hourglass, fx::effect<fx::Hourglass>("hourglass", "Hourglass")
    .group("physics", 10)
    .turnsOver()
    .amount2(100)
    .card(R"card(noSpeed:1,tog2:'Flip by hand (turn the panel over)',cl:['Background','Sand shadow','Sand'],amt:'Flip time',amtOpts:['10 s','20 s','30 s','1 min','2 min','5 min','10 min'],tog:'Smooth steps',pals:[['Desert','#aa6e28','#e6aa50'],['White','#96aad2','#f0f0ff'],['Pink','#aa2878','#ff5a8c'],['Blue','#1e78c8','#50dcff'],['Green','#28963c','#78f064'],['Gold','#c88c14','#ffd250'],['Violet','#6e32c8','#c882ff'],['Red','#aa1414','#ff503c']])card"));

FX_REGISTER(sandfall, fx::effect<fx::Sandfall>("sandfall", "Sandfall")
    .group("physics", 20)
    .amount2(100)
    .card(R"card(cl:['Background','Sand shadow','Sand'],amt:'Gap',amtOpts:['1 px','2 px','3 px'],tog:'Smooth steps',pals:[['Desert','#aa6e28','#e6aa50'],['White','#96aad2','#f0f0ff'],['Pink','#aa2878','#ff5a8c'],['Blue','#1e78c8','#50dcff'],['Green','#28963c','#78f064'],['Gold','#c88c14','#ffd250'],['Violet','#6e32c8','#c882ff'],['Red','#aa1414','#ff503c']])card"));
