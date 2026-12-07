#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Maze mouse
// A maze is carved out, then a mouse hunts for the cheese: exploring, hitting dead ends and
// backing up, leaving a trail. Found: the route lights up, then a new maze. Amount = maze size,
// flag = the maze appears at once instead of being carved.
class MazeMouse : public Effect {
  static const int MAXC = 1400;
  // allocated while shown: wall bits (1 N, 2 E, 4 S, 8 W), carved, explored, two stacks
  uint8_t *wall = nullptr, *vis = nullptr, *seen = nullptr;
  int16_t *bst = nullptr, *mst = nullptr;
  int nbs = 0, nms = 0;
  int cw = 0, ch = 0, pitch = 6, ox = 0, oy = 0, sizeSel = -1;
  int phase = 0;  // 0 carving, 1 searching, 2 found, 3 fading
  float pt = 0, carveAcc = 0, mp = 1.f, heading = 0;
  int from = 0, to = 0, goal = 0;
  struct Pal { Col floor, wall, trail, path, mouse, ear, cheese; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{4, 6, 14}, {50, 90, 200}, {40, 30, 70}, {255, 120, 60}, {190, 190, 200}, {255, 150, 170}, {255, 210, 40}},   // classic
        {{40, 26, 12}, {40, 130, 40}, {70, 50, 25}, {255, 230, 120}, {150, 120, 100}, {230, 150, 150}, {255, 220, 60}},  // hedge
        {{0, 0, 0}, {0, 200, 220}, {40, 0, 50}, {255, 0, 160}, {230, 230, 255}, {255, 120, 220}, {255, 240, 0}},        // neon
        {{60, 54, 44}, {20, 18, 16}, {90, 80, 66}, {200, 40, 30}, {120, 120, 125}, {220, 130, 140}, {240, 190, 30}},   // paper
        {{2, 6, 14}, {150, 200, 255}, {20, 40, 70}, {60, 220, 255}, {230, 235, 245}, {255, 160, 180}, {255, 220, 60}},   // ice
        {{8, 2, 0}, {200, 60, 0}, {50, 12, 0}, {255, 220, 80}, {200, 200, 205}, {255, 150, 170}, {255, 240, 120}},     // lava
        {{30, 28, 26}, {110, 105, 100}, {60, 50, 40}, {255, 200, 80}, {200, 200, 205}, {240, 150, 160}, {255, 220, 40}}, // stone
        {{30, 10, 30}, {255, 120, 200}, {70, 30, 70}, {120, 255, 220}, {250, 250, 255}, {255, 170, 200}, {255, 230, 90}}, // candy
    };
    return P[i % NUM_PALETTES];
  }
  void cellXY(int c, float& x, float& y) const { x = ox + (c % cw) * pitch + pitch * 0.5f + 0.5f; y = oy + (c / cw) * pitch + pitch * 0.5f + 0.5f; }
  int nb(int c, int d) const {  // neighbour in direction d (0 N, 1 E, 2 S, 3 W) or -1
    int x = c % cw, y = c / cw;
    if (d == 0) return y > 0 ? c - cw : -1;
    if (d == 1) return x < cw - 1 ? c + 1 : -1;
    if (d == 2) return y < ch - 1 ? c + cw : -1;
    return x > 0 ? c - 1 : -1;
  }
  void start(int sel) {
    static const int PITCH[5] = {3, 4, 5, 6, 8};  // 3: two-pixel paths, one-pixel walls
    pitch = PITCH[sel < 0 ? 0 : (sel > 4 ? 4 : sel)];
    cw = (W - 1) / pitch; ch = (H - 1) / pitch;
    while (cw * ch > MAXC) { pitch++; cw = (W - 1) / pitch; ch = (H - 1) / pitch; }
    ox = (W - (cw * pitch + 1)) / 2; oy = (H - (ch * pitch + 1)) / 2;
    for (int i = 0; i < cw * ch; i++) { wall[i] = 15; vis[i] = 0; seen[i] = 0; }
    nbs = 0; bst[nbs++] = 0; vis[0] = 1;
    phase = 0; pt = 0; carveAcc = 0; nms = 0;
    goal = cw * ch - 1;
  }
  void carve() {
    while (nbs > 0) {
      int c = bst[nbs - 1];
      int opts[4], no = 0;
      for (int d = 0; d < 4; d++) { int n = nb(c, d); if (n >= 0 && !vis[n]) opts[no++] = d; }
      if (!no) { nbs--; continue; }
      int d = opts[rng.next() % no], n = nb(c, d);
      wall[c] &= ~(1 << d); wall[n] &= ~(1 << ((d + 2) & 3));
      vis[n] = 1; bst[nbs++] = (int16_t)n;
      return;
    }
  }
  bool open(int c, int d) const { return !(wall[c] & (1 << d)); }
  void chooseNext() {
    int c = mst[nms - 1];
    seen[c] = 1;
    if (c == goal) { phase = 2; pt = 0; return; }
    int opts[4], no = 0;
    for (int d = 0; d < 4; d++) { int n = nb(c, d); if (n >= 0 && open(c, d) && !seen[n]) opts[no++] = n; }
    from = c;
    if (no) {
      int pick = opts[rng.next() % no];
      if (rng.f() < 0.55f) {  // often heads the way the cheese is
        int gx = goal % cw, gy = goal / cw, best = 1 << 30;
        for (int i = 0; i < no; i++) { int dd = abs(opts[i] % cw - gx) + abs(opts[i] / cw - gy); if (dd < best) { best = dd; pick = opts[i]; } }
      }
      mst[nms++] = (int16_t)pick;
      to = pick;
    } else {
      nms--;  // dead end: back up
      to = mst[nms - 1];
    }
    mp = 0;
  }
 public:
  ~MazeMouse() { free(wall); }
  void release() override { free(wall); wall = nullptr; sizeSel = -1; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; sizeSel = -1; cw = 0;
    free(wall);
    wall = (uint8_t*)malloc(MAXC * 3 + MAXC * 2 * sizeof(int16_t));  // one block for all five
    vis = wall + MAXC; seen = vis + MAXC;
    bst = (int16_t*)(seen + MAXC); mst = bst + MAXC;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!wall) return;
    int sel = (int)(p.amount * 4.f + 0.5f);
    if (sel != sizeSel) { sizeSel = sel; start(sel); }
    pt += dt;
    if (phase == 0) {
      if (p.flag) while (nbs > 0) carve();  // the maze appears at once
      carveAcc += dt * cw * ch / 2.5f;
      while (carveAcc >= 1.f && nbs > 0) { carve(); carveAcc -= 1.f; }
      if (nbs == 0) {
        phase = 1; pt = 0;
        nms = 0; mst[nms++] = 0; from = to = 0; mp = 1.f; heading = 0;
        for (int i = 0; i < cw * ch; i++) seen[i] = 0;
      }
    } else if (phase == 1) {
      mp += dt * 5.f;
      if (mp >= 1.f) { mp = 1.f; chooseNext(); }
      float fx, fy, tx, ty;
      cellXY(from, fx, fy); cellXY(to, tx, ty);
      if (to != from) {
        float want = atan2f(ty - fy, tx - fx), dlt = want - heading;
        while (dlt > 3.1416f) dlt -= 6.2832f;
        while (dlt < -3.1416f) dlt += 6.2832f;
        heading += dlt * fminf(1.f, dt * 14.f);
      }
    } else if (phase == 2) {
      if (pt > 4.f) { phase = 3; pt = 0; }
    } else if (pt > 1.f) {
      start(sizeSel);
    }
  }
  void drawMouse(RGB* out, const Pal& P, float x, float y, float a, float sc) const {
    float ca = cosf(a), sa = sinf(a);
    // tail first, wiggling
    float tx = x - ca * sc, ty = y - sa * sc;
    for (int i = 1; i <= 4; i++) {
      float k = i / 4.f, wig = 0.35f * sc * sinf(T * 9.f + i) * k;
      float nx = x - ca * sc * (1.f + 1.2f * k) - sa * wig, ny = y - sa * sc * (1.f + 1.2f * k) + ca * wig;
      blendLine(out, W, H, tx, ty, nx, ny, P.ear, 0.6f);
      tx = nx; ty = ny;
    }
    // body: an egg shape, narrow at the nose
    int r = (int)ceilf(sc * 1.3f) + 1;
    for (int py = (int)y - r; py <= (int)y + r; py++)
      for (int px = (int)x - r; px <= (int)x + r; px++) {
        int hits = 0;
        for (int s = 0; s < 4; s++) {
          float dx = px + 0.25f + 0.5f * (s & 1) - x, dy = py + 0.25f + 0.5f * (s >> 1) - y;
          float u = (dx * ca + dy * sa) / sc, v = (-dx * sa + dy * ca) / (sc * (u > 0 ? 0.62f - 0.25f * u : 0.62f));
          hits += u * u + v * v <= 1.f;
        }
        if (hits) blendPx(out, W, H, px, py, P.mouse, hits * 0.25f);
      }
    // ears and nose
    float ex = x + ca * sc * 0.25f, ey = y + sa * sc * 0.25f;
    dot(out, W, H, ex - sa * sc * 0.55f, ey + ca * sc * 0.55f, fmaxf(0.4f, sc * 0.28f), P.ear, 0.9f, false);
    dot(out, W, H, ex + sa * sc * 0.55f, ey - ca * sc * 0.55f, fmaxf(0.4f, sc * 0.28f), P.ear, 0.9f, false);
    blendPx(out, W, H, (int)(x + ca * sc * 1.05f), (int)(y + sa * sc * 1.05f), P.ear, 0.8f);
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.floor);
    if (cw <= 0 || !wall) return;
    const float fade = phase == 3 ? 1.f - clampf(pt, 0.f, 1.f) : 1.f;
    const int n = cw * ch;
    // explored cells
    if (phase >= 1)
      for (int c = 0; c < n; c++)
        if (seen[c]) {
          int x0 = ox + (c % cw) * pitch + 1, y0 = oy + (c / cw) * pitch + 1;
          for (int y = y0; y < y0 + pitch - 1; y++)
            for (int x = x0; x < x0 + pitch - 1; x++) blendPx(out, W, H, x, y, P.trail, 0.8f * fade);
        }
    // current route (breadcrumbs), glowing once the cheese is found
    if (phase >= 1 && nms > 1) {
      float glow = phase >= 2 ? 0.75f + 0.25f * sinf(pt * 6.f) : 0.6f;
      for (int i = 1; i < nms; i++) {
        float ax, ay, bx, by;
        cellXY(mst[i - 1], ax, ay); cellXY(mst[i], bx, by);
        blendLine(out, W, H, ax - 0.5f, ay - 0.5f, bx - 0.5f, by - 0.5f, P.path, glow * fade);
      }
    }
    // walls
    Col wc = P.wall;
    for (int c = 0; c < n; c++) {
      int x0 = ox + (c % cw) * pitch, y0 = oy + (c / cw) * pitch;
      if (wall[c] & 1) for (int x = x0; x <= x0 + pitch; x++) blendPx(out, W, H, x, y0, wc, fade);
      if (wall[c] & 8) for (int y = y0; y <= y0 + pitch; y++) blendPx(out, W, H, x0, y, wc, fade);
      if (wall[c] & 2) for (int y = y0; y <= y0 + pitch; y++) blendPx(out, W, H, x0 + pitch, y, wc, fade);
      if (wall[c] & 4) for (int x = x0; x <= x0 + pitch; x++) blendPx(out, W, H, x, y0 + pitch, wc, fade);
    }
    if (phase == 0 && nbs > 0) {  // the carving head
      float x, y; cellXY(bst[nbs - 1], x, y);
      dot(out, W, H, x - 0.5f, y - 0.5f, pitch * 0.3f, P.path, 0.9f, false);
      return;
    }
    // cheese (eaten once found)
    float gx, gy; cellXY(goal, gx, gy);
    float cs = (pitch - 1) * 0.45f * (phase >= 2 ? clampf(1.f - pt / 1.5f, 0.f, 1.f) : 1.f);
    if (cs > 0.3f) {
      float qx[3] = {gx - cs - 0.5f, gx + cs - 0.5f, gx + cs - 0.5f}, qy[3] = {gy + cs * 0.7f - 0.5f, gy + cs * 0.7f - 0.5f, gy - cs * 0.8f - 0.5f};
      fillConvex(out, W, H, qx, qy, 3, P.cheese, fade);
      if (phase < 2) dot(out, W, H, gx - 0.5f, gy - 0.5f, pitch * 0.9f, P.cheese, 0.08f + 0.05f * sinf(T * 4.f), true);
    }
    if (phase >= 2 && pt < 2.f)  // sparkles
      for (int k = 0; k < 8; k++) {
        float a = k * 0.785f + pt * 2.f, rr = pt * pitch * 1.5f;
        splat4(out, W, H, gx + cosf(a) * rr, gy + sinf(a) * rr, P.cheese, (1.f - pt / 2.f) * fade);
      }
    if (phase >= 1) {
      float fx, fy, tx, ty;
      cellXY(from, fx, fy); cellXY(to, tx, ty);
      float e = mp * mp * (3.f - 2.f * mp);
      drawMouse(out, P, lerpf(fx, tx, e) - 0.5f, lerpf(fy, ty, e) - 0.5f, heading, fmaxf(1.1f, (pitch - 1) * 0.42f));
    }
  }
};

}  // namespace fx

FX_REGISTER(maze, fx::effect<fx::MazeMouse>("maze", "Maze mouse")
    .group("computers", 50)
    .card(R"card(tog2:'Maze appears at once',cl:['Floor','Walls and trail','Mouse and cheese'],amt:'Maze size',amtOpts:['Smallest (2 px paths)','Tiny','Small','Medium','Large'],pals:[['Classic','#3264c8','#ffd228'],['Hedge','#288228','#ffe678'],['Neon','#00c8dc','#ff00a0'],['Paper','#3c362c','#c8281e'],['Ice','#96c8ff','#3cdcff'],['Lava','#c83c00','#ffdc50'],['Stone','#6e6964','#ffc850'],['Candy','#ff78c8','#78ffdc']])card"));
