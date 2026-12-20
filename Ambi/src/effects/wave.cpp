#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Wave machine (FLIP particles)
// Emulates the rocking two-liquid "wave machine" desk toy. The panel is the sealed box; the
// box rocks, so in its own frame gravity swings back and forth. The coloured liquid is a FLIP
// particle simulation (particles carry the liquid, a coarse grid enforces incompressibility),
// so crests can steepen, curl over and break. A low FLIP ratio makes it thick and syrupy.
class Water : public Effect {
  enum : uint8_t { FLUID = 0, AIR = 1, SOLID = 2 };
  // grid (sim space = pixel space shifted by one cell, so walls sit just outside the panel)
  int nx = 0, ny = 0, nc = 0;
  float hc = 1, inv = 1;
  float *gu = nullptr, *gv = nullptr, *wu = nullptr, *wv = nullptr, *pu = nullptr, *pv = nullptr;
  float *solid = nullptr, *dens = nullptr;
  uint8_t* type = nullptr;
  uint8_t* bubble = nullptr;     // 1 = enclosed air pocket (marked FLUID so the solver closes it)
  uint16_t* comp = nullptr;      // air region labels for finding pockets
  int* bfs = nullptr;
  float restDens = 0;
  // particles
  int np = 0;
  float pr = 1;
  float *px = nullptr, *py = nullptr, *vx = nullptr, *vy = nullptr;
  float* sortTmp = nullptr;      // scratch for keeping the particles in grid order (cache friendly)
  float *ppx = nullptr, *ppy = nullptr;  // positions before the last physics step, drawn in between
  float acc = 0, lastStep = 1, sinceStep = 0;  // simulated time waiting, length of / time since the last step
  // spatial hash for particle separation
  int hnx = 0, hny = 0;
  float hinv = 1;
  // 16-bit (half the memory, so more of it fits in fast internal RAM): fewer than 65536 particles
  uint16_t *hfirst = nullptr, *hids = nullptr;
  uint8_t sortTick = 0;        // the particles are put in grid order every few calls, not every one
  // rendering
  // the liquid's density, at half the panel's resolution (a quarter of the work to build; it is soft
  // anyway), scaled up smoothly row by row as it is drawn
  float* field = nullptr;
  int fW = 0, fH = 0;
  float* rowBuf = nullptr;      // three scaled-up rows (above, this, below) for the edge's slope
  float thr = 1, D = 0;
  float phase = 0, tilt = 0, G = 0;
  bool tank = false;            // tilt tank: gravity comes from the IMU instead of the rocking motor
  float sgx = 0, sgy = 1;       // slow (static) part of the IMU gravity, for shake detection
  bool chamOn = false;          // chamfered corners (the switch): the box's corners cut off at 45 degrees
  float cham = 0;               // how far each cut reaches along the sides, in pixels (0 = square corners)

  struct Pal { Col oilTop, oilLow, surf, deep, line; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{4, 10, 22}, {14, 30, 55}, {50, 150, 255}, {0, 35, 140}, {190, 230, 255}},   // classic blue
        {{4, 16, 16}, {14, 44, 44}, {30, 235, 205}, {0, 85, 120}, {200, 255, 240}},   // turquoise
        {{10, 4, 20}, {30, 12, 50}, {165, 80, 255}, {45, 0, 120}, {230, 200, 255}},   // violet
        {{14, 8, 2}, {45, 22, 6}, {255, 125, 20}, {130, 25, 0}, {255, 220, 150}},     // amber
        {{14, 2, 4}, {45, 8, 12}, {255, 50, 60}, {120, 0, 20}, {255, 200, 200}},     // red
        {{2, 12, 4}, {8, 40, 14}, {60, 230, 90}, {0, 90, 30}, {210, 255, 210}},      // green
        {{14, 2, 12}, {44, 8, 36}, {255, 90, 200}, {120, 10, 90}, {255, 210, 240}},  // pink
        {{12, 10, 2}, {40, 32, 6}, {255, 210, 60}, {140, 90, 0}, {255, 245, 200}},   // gold
    };
    return P[i % NUM_PALETTES];
  }

  void freeAll() {
    float** fs[] = {&gu, &gv, &wu, &wv, &pu, &pv, &solid, &dens, &px, &py, &vx, &vy, &field, &sortTmp, &ppx, &ppy, &rowBuf};
    for (auto f : fs) { free(*f); *f = nullptr; }
    free(type); free(hfirst); free(hids); free(bubble); free(comp); free(bfs);
    type = nullptr; hfirst = hids = nullptr; bubble = nullptr; comp = nullptr; bfs = nullptr;
  }
  static float* fz(int n) { return (float*)calloc(n, sizeof(float)); }
  // internal RAM while the sketch has room for it (randomly accessed buffers: PSRAM is many times slower)
  static float* fzFast(int n) { return (float*)FX_FAST_CALLOC(n, sizeof(float)); }

  void integrate(float dt, float gx, float gy) {
    for (int i = 0; i < np; i++) {
      vx[i] += gx * dt; vy[i] += gy * dt;
      px[i] += vx[i] * dt; py[i] += vy[i] * dt;
    }
  }

  void pushApart(int iters) {
    // counting sort into cells, in one table: counts, then running totals, then each cell's start
    memset(hfirst, 0, sizeof(uint16_t) * (hnx * hny + 1));
    for (int i = 0; i < np; i++) {
      int cx = (int)(px[i] * hinv), cy = (int)(py[i] * hinv);
      cx = cx < 0 ? 0 : (cx >= hnx ? hnx - 1 : cx);
      cy = cy < 0 ? 0 : (cy >= hny ? hny - 1 : cy);
      hfirst[cx * hny + cy]++;
    }
    int first = 0;
    for (int i = 0; i < hnx * hny; i++) { first += hfirst[i]; hfirst[i] = first; }
    hfirst[hnx * hny] = first;
    for (int i = 0; i < np; i++) {
      int cx = (int)(px[i] * hinv), cy = (int)(py[i] * hinv);
      cx = cx < 0 ? 0 : (cx >= hnx ? hnx - 1 : cx);
      cy = cy < 0 ? 0 : (cy >= hny ? hny - 1 : cy);
      hids[--hfirst[cx * hny + cy]] = i;
    }
    // Put the particles in the order of their cells. Every per-particle loop (here, the grid
    // transfers, the drawing) then walks the grid in order instead of jumping about, which keeps the
    // working set in the board's small PSRAM cache: several times faster there. Same particles, so
    // the simulation is unchanged. The particles move well under a cell between calls, so every fourth
    // call is enough (the reordering itself is a scattered read of every array).
    if (sortTmp && (sortTick++ & 3) == 0) {
      float* arr[6] = {px, py, vx, vy, ppx, ppy};
      for (float* a : arr) {
        if (!a) continue;
        for (int k = 0; k < np; k++) sortTmp[k] = a[hids[k]];
        memcpy(a, sortTmp, sizeof(float) * np);
      }
      for (int k = 0; k < np; k++) hids[k] = k;
    }
    const float minD = 2.f * pr, minD2 = minD * minD;
    for (int it = 0; it < iters; it++) {
      for (int i = 0; i < np; i++) {
        int cx = (int)(px[i] * hinv), cy = (int)(py[i] * hinv);
        int x0 = cx > 0 ? cx - 1 : 0, x1 = cx + 1 < hnx ? cx + 1 : hnx - 1;
        int y0 = cy > 0 ? cy - 1 : 0, y1 = cy + 1 < hny ? cy + 1 : hny - 1;
        for (int xi = x0; xi <= x1; xi++)
          for (int yi = y0; yi <= y1; yi++) {
            int c = xi * hny + yi;
            for (int k = hfirst[c]; k < hfirst[c + 1]; k++) {
              int j = hids[k];
              if (j <= i) continue;  // each pair once (the second visit found them already apart)
              float dx = px[j] - px[i], dy = py[j] - py[i], d2 = dx * dx + dy * dy;
              if (d2 > minD2 || d2 == 0.f) continue;
              float sft = 0.5f * (minD * fastRsqrt(d2) - 1.f);  // 0.5 (minD - d) / d
              dx *= sft; dy *= sft;
              px[i] -= dx; py[i] -= dy; px[j] += dx; py[j] += dy;
            }
          }
      }
    }
  }

  void collide() {
    float minX = hc + pr, maxX = (nx - 1) * hc - pr, minY = hc + pr, maxY = (ny - 1) * hc - pr;
    for (int i = 0; i < np; i++) {
      if (px[i] < minX) { px[i] = minX; vx[i] = 0; }
      if (px[i] > maxX) { px[i] = maxX; vx[i] = 0; }
      if (py[i] < minY) { py[i] = minY; vy[i] = 0; }
      if (py[i] > maxY) { py[i] = maxY; vy[i] = 0; }
    }
    if (cham <= 0.f) return;
    // chamfers: keep each particle on the inside of its nearest corner's diagonal, and take away the
    // part of its velocity heading into that wall (it slides along the slope)
    const float lim = cham + 1.4142f * pr, k = 0.70711f;
    for (int i = 0; i < np; i++) {
      const float x = px[i] - hc, y = py[i] - hc;  // pixel space
      const float sx = x < W * 0.5f ? 1.f : -1.f, sy = y < H * 0.5f ? 1.f : -1.f;  // inward, per corner
      const float d = lim - ((sx > 0.f ? x : W - x) + (sy > 0.f ? y : H - y));
      if (d <= 0.f) continue;
      px[i] += sx * d * 0.5f; py[i] += sy * d * 0.5f;
      const float vn = (vx[i] * sx + vy[i] * sy) * k;
      if (vn < 0.f) { vx[i] -= vn * sx * k; vy[i] -= vn * sy * k; }
    }
  }

  // The walls in the grid: the border cells, and with chamfers the cells whose centre is in a cut corner
  void buildSolid() {
    cham = chamOn ? 0.22f * (W < H ? W : H) : 0.f;
    for (int i = 0; i < nx; i++)
      for (int j = 0; j < ny; j++) {
        bool wall = i == 0 || j == 0 || i == nx - 1 || j == ny - 1;
        if (!wall && cham > 0.f) {
          const float x = (i - 0.5f) * hc, y = (j - 0.5f) * hc;  // cell centre, pixel space
          wall = (x < W - x ? x : W - x) + (y < H - y ? y : H - y) < cham;
        }
        solid[i * ny + j] = wall ? 0.f : 1.f;
      }
  }

  void transfer(bool toGrid, float flipRatio) {
    const int n = ny;
    if (toGrid) {
      memcpy(pu, gu, sizeof(float) * nc); memcpy(pv, gv, sizeof(float) * nc);
      memset(gu, 0, sizeof(float) * nc); memset(gv, 0, sizeof(float) * nc);
      memset(wu, 0, sizeof(float) * nc); memset(wv, 0, sizeof(float) * nc);
      for (int i = 0; i < nc; i++) type[i] = solid[i] == 0.f ? SOLID : AIR;
      for (int i = 0; i < np; i++) {
        int xi = (int)(px[i] * inv), yi = (int)(py[i] * inv);
        xi = xi < 0 ? 0 : (xi >= nx ? nx - 1 : xi);
        yi = yi < 0 ? 0 : (yi >= ny ? ny - 1 : yi);
        int c = xi * n + yi;
        if (type[c] == AIR) type[c] = FLUID;
      }
    }
    for (int comp = 0; comp < 2; comp++) {
      float dx = comp == 0 ? 0.f : 0.5f * hc, dy = comp == 0 ? 0.5f * hc : 0.f;
      float* f = comp == 0 ? gu : gv;
      float* pf = comp == 0 ? pu : pv;
      float* w = comp == 0 ? wu : wv;
      float* pvel = comp == 0 ? vx : vy;
      int off = comp == 0 ? n : 1;
      for (int i = 0; i < np; i++) {
        float x = clampf(px[i], hc, (nx - 1) * hc), y = clampf(py[i], hc, (ny - 1) * hc);
        int x0 = (int)((x - dx) * inv); if (x0 > nx - 2) x0 = nx - 2;
        float tx = ((x - dx) - x0 * hc) * inv;
        int x1 = x0 + 1 < nx - 2 ? x0 + 1 : nx - 2;
        int y0 = (int)((y - dy) * inv); if (y0 > ny - 2) y0 = ny - 2;
        float ty = ((y - dy) - y0 * hc) * inv;
        int y1 = y0 + 1 < ny - 2 ? y0 + 1 : ny - 2;
        float sx = 1.f - tx, sy = 1.f - ty;
        float d0 = sx * sy, d1 = tx * sy, d2 = tx * ty, d3 = sx * ty;
        int n0 = x0 * n + y0, n1 = x1 * n + y0, n2 = x1 * n + y1, n3 = x0 * n + y1;
        if (toGrid) {
          float v = pvel[i];
          f[n0] += v * d0; w[n0] += d0; f[n1] += v * d1; w[n1] += d1;
          f[n2] += v * d2; w[n2] += d2; f[n3] += v * d3; w[n3] += d3;
        } else {
          float v0 = (type[n0] != AIR || type[n0 - off] != AIR) ? 1.f : 0.f;
          float v1 = (type[n1] != AIR || type[n1 - off] != AIR) ? 1.f : 0.f;
          float v2 = (type[n2] != AIR || type[n2 - off] != AIR) ? 1.f : 0.f;
          float v3 = (type[n3] != AIR || type[n3 - off] != AIR) ? 1.f : 0.f;
          float d = v0 * d0 + v1 * d1 + v2 * d2 + v3 * d3;
          if (d > 0.f) {
            const float id = fastRecip(d);
            float pic = (v0 * d0 * f[n0] + v1 * d1 * f[n1] + v2 * d2 * f[n2] + v3 * d3 * f[n3]) * id;
            float corr = (v0 * d0 * (f[n0] - pf[n0]) + v1 * d1 * (f[n1] - pf[n1]) +
                          v2 * d2 * (f[n2] - pf[n2]) + v3 * d3 * (f[n3] - pf[n3])) * id;
            pvel[i] = (1.f - flipRatio) * pic + flipRatio * (pvel[i] + corr);
          }
        }
      }
      if (toGrid) {
        for (int i = 0; i < nc; i++) if (w[i] > 0.f) f[i] *= fastRecip(w[i]);
        for (int i = 0; i < nx; i++)
          for (int j = 0; j < ny; j++) {
            bool sol = type[i * n + j] == SOLID;
            if (sol || (i > 0 && type[(i - 1) * n + j] == SOLID)) gu[i * n + j] = pu[i * n + j];
            if (sol || (j > 0 && type[i * n + j - 1] == SOLID)) gv[i * n + j] = pv[i * n + j];
          }
      }
    }
  }

  // Air enclosed by liquid (not connected to the main open air) is a trapped pocket. Mark it as
  // fluid so the pressure solve pulls the surrounding liquid in and closes it.
  void markBubbles() {
    memset(comp, 0, sizeof(uint16_t) * nc);
    memset(bubble, 0, nc);
#ifdef FX_NO_BUBBLE_FIX  // host comparison builds only
    return;
#endif
    int best = 0, bestSize = 0, id = 0;
    for (int c0 = 0; c0 < nc; c0++) {
      if (type[c0] != AIR || comp[c0]) continue;
      if (++id == 0xFFFF) break;
      int head = 0, tail = 0, size = 0;
      bfs[tail++] = c0; comp[c0] = id;
      while (head < tail) {
        int c = bfs[head++]; size++;
        const int nb[4] = {c - ny, c + ny, c - 1, c + 1};
        for (int k = 0; k < 4; k++) {
          int n = nb[k];
          if (n < 0 || n >= nc || comp[n] || type[n] != AIR) continue;
          if ((k >= 2) && (n / ny != c / ny)) continue;  // vertical neighbours stay in the column
          comp[n] = id; bfs[tail++] = n;
        }
      }
      if (size > bestSize) { bestSize = size; best = id; }
    }
    for (int c = 0; c < nc; c++)
      if (type[c] == AIR && comp[c] != best) { type[c] = FLUID; bubble[c] = 1; }
  }

  void updateDensity() {
    const int n = ny;
    const float h2 = 0.5f * hc;
    memset(dens, 0, sizeof(float) * nc);
    for (int i = 0; i < np; i++) {
      float x = clampf(px[i], hc, (nx - 1) * hc), y = clampf(py[i], hc, (ny - 1) * hc);
      int x0 = (int)((x - h2) * inv);
      float tx = ((x - h2) - x0 * hc) * inv;
      int x1 = x0 + 1 < nx - 1 ? x0 + 1 : nx - 1;
      int y0 = (int)((y - h2) * inv);
      float ty = ((y - h2) - y0 * hc) * inv;
      int y1 = y0 + 1 < ny - 1 ? y0 + 1 : ny - 1;
      float sx = 1.f - tx, sy = 1.f - ty;
      if (x0 < nx && y0 < ny) dens[x0 * n + y0] += sx * sy;
      if (x1 < nx && y0 < ny) dens[x1 * n + y0] += tx * sy;
      if (x1 < nx && y1 < ny) dens[x1 * n + y1] += tx * ty;
      if (x0 < nx && y1 < ny) dens[x0 * n + y1] += sx * ty;
    }
    if (restDens == 0.f) {
      float sum = 0; int cnt = 0;
      for (int i = 0; i < nc; i++) if (type[i] == FLUID) { sum += dens[i]; cnt++; }
      if (cnt > 0) restDens = sum / cnt;
    }
  }

  void solve(int iters, float dt) {
    const int n = ny;
    const float over = 1.9f;
    const float kDrift = 0.5f * hc / dt;  // drift correction scaled to grid units
    memcpy(pu, gu, sizeof(float) * nc);   // FLIP takes only the change made by the solve
    memcpy(pv, gv, sizeof(float) * nc);
    static const float INV_SS[5] = {0.f, 1.f, 0.5f, 1.f / 3.f, 0.25f};  // ss = open sides, 0..4
    const float kRest = restDens > 0.f ? kDrift / restDens : 0.f;
    for (int it = 0; it < iters; it++) {
      for (int i = 1; i < nx - 1; i++)
        for (int j = 1; j < ny - 1; j++) {
          int c = i * n + j;
          if (type[c] != FLUID) continue;
          int l = c - n, r = c + n, b = c - 1, t = c + 1;
          float s0 = solid[l], s1 = solid[r], s2 = solid[b], s3 = solid[t];
          float ss = s0 + s1 + s2 + s3;
          if (ss == 0.f) continue;
          float div = gu[r] - gu[c] + gv[t] - gv[c];
          if (restDens > 0.f) {
            // push apart over-packed cells (stops volume drift); in trapped air pockets the same
            // term goes negative and draws the liquid in, closing the pocket
            float cmp = dens[c] - restDens;
            if (cmp > 0.f) div -= kRest * cmp;
            else if (bubble[c]) div -= BUBBLE_PULL * kRest * cmp;
          }
          float pp = -div * INV_SS[(int)ss] * over;  // solid[] is 0 or 1, so ss is a whole number
          gu[c] -= s0 * pp; gu[r] += s1 * pp; gv[c] -= s2 * pp; gv[t] += s3 * pp;
        }
    }
  }

 public:
#ifndef WAVE_ITERS
#define WAVE_ITERS 10
#endif
  static const int SOLVER_ITERS = WAVE_ITERS;
#ifndef BUBBLE_PULL_VALUE
#define BUBBLE_PULL_VALUE 6.0f
#endif
  static constexpr float BUBBLE_PULL = BUBBLE_PULL_VALUE;  // how hard trapped air pockets are closed
  explicit Water(bool tiltTank = false) : tank(tiltTank) {}
  ~Water() { freeAll(); }
  void release() override { freeAll(); np = 0; }
  int particleCount() const { return np; }

  void reset(int w, int hh) override {
    W = w; H = hh; T = 0; phase = 0; tilt = 0; restDens = 0; sgx = 0; sgy = 1;
    freeAll();
    hc = (float)(W > H ? W : H) / 48.f;   // ~48 cells along the long side
    inv = 1.f / hc;
    nx = (int)ceilf(W * inv) + 2;
    ny = (int)ceilf(H * inv) + 2;
    nc = nx * ny;
#ifndef WAVE_PR
#define WAVE_PR 0.30f  // wave machine: smaller particles, a finer surface (about a quarter more physics time)
#endif
#ifndef TANK_PR
#define TANK_PR 0.36f  // tilt tank: steps every frame, so it keeps the cheaper, bigger particles
#endif
    pr = (tank ? TANK_PR : WAVE_PR) * hc;  // particle radius in cells: fewer, bigger particles are cheaper
    float dx = 2.f * pr, dy = 0.866f * dx;
    D = H * 0.45f;
    int cols = (int)((W - 2.f * pr) / dx), rows = (int)(D / dy);
    np = cols * rows;
    hinv = 1.f / (2.2f * pr);
    hnx = (int)(nx * hc * hinv) + 1;
    hny = (int)(ny * hc * hinv) + 1;
    // the most randomly accessed buffers first, so they get the internal RAM there is (the rest: PSRAM)
    hfirst = (uint16_t*)FX_FAST_CALLOC(hnx * hny + 1, sizeof(uint16_t));
    hids = (uint16_t*)FX_FAST_CALLOC(np, sizeof(uint16_t));
    gu = fzFast(nc); gv = fzFast(nc);
    type = (uint8_t*)FX_FAST_CALLOC(nc, 1);
    wu = fzFast(nc); wv = fzFast(nc); pu = fzFast(nc); pv = fzFast(nc); solid = fzFast(nc);
    dens = fz(nc);
    px = fz(np); py = fz(np); vx = fz(np); vy = fz(np); sortTmp = fz(np);
    acc = 0; lastStep = 1; sinceStep = 0; sortTick = 0;
    bubble = (uint8_t*)calloc(nc, 1);
    comp = (uint16_t*)calloc(nc, sizeof(uint16_t));
    bfs = (int*)calloc(nc, sizeof(int));
    buildSolid();
    // particles in a hex pattern filling the bottom of the box
    int k = 0;
    for (int r = 0; r < rows; r++)
      for (int c = 0; c < cols; c++) {
        px[k] = hc + pr + dx * c + (r & 1 ? pr : 0.f);
        py[k] = hc + H - pr - dy * r;
        k++;
      }
    if (!tank) {  // the wave machine draws between physics steps (the tilt tank steps every frame)
      ppx = fz(np); ppy = fz(np);
      if (ppx && ppy) { memcpy(ppx, px, sizeof(float) * np); memcpy(ppy, py, sizeof(float) * np); }
    }
    fW = (W + 1) / 2; fH = (H + 1) / 2;
    field = fz(fW * fH);
    rowBuf = fz(3 * W);
    // calibrate the surface threshold from the resting liquid
    splat();
    float sum = 0; int cnt = 0;
    for (int y = (int)(H - D * 0.8f); y < H - 2; y++)
      for (int x = 2; x < W - 2; x++) { sum += field[(y >> 1) * fW + (x >> 1)]; cnt++; }
    thr = cnt ? 0.5f * sum / cnt : 1.f;
  }

  void step(float dt, const Params& p) override {
    if (dt > 0.1f) dt = 0.1f;
    if ((p.flag != 0) != chamOn) { chamOn = p.flag != 0; if (solid) buildSolid(); }  // liquid in a cut corner is pushed out
    if (tank) { stepTank(dt, p); return; }
    // A physics step only once 1/60 s of simulated time has built up: at slow speeds that is every
    // few frames (each step is the costly part on the board), and draw() glides between the last two
    // states in the meantime.
    acc += dt; sinceStep += dt;
    if (acc < 1.f / 60.f) return;
    dt = acc; acc = 0; lastStep = dt; sinceStep = 0;
    if (ppx) { memcpy(ppx, px, sizeof(float) * np); memcpy(ppy, py, sizeof(float) * np); }
    const float rock = 7.0f;                               // seconds per rock at 1x
    const float c = 2.f * W / (rock * 0.7f);               // wave speed: rolls ahead of the rock, near resonance
    G = c * c / D;                                         // reduced gravity of the oil/water interface
    const float maxTilt = (4.f + 14.f * p.amount) * 0.01745f;
    const float flipRatio = 0.88f;                         // lower = thicker, more viscous
    int sub = (int)ceilf(dt / (1.f / 30.f));  // physics at >= 30 Hz
    float sdt = dt / sub;
#ifndef WAVE_DAMP
#define WAVE_DAMP 0.6f  // per second
#endif
    const float damp = expf(-WAVE_DAMP * sdt), vmax = 1.5f * hc / sdt;
    for (int s = 0; s < sub; s++) {
      T += sdt;
      float tempo = 0.85f + 0.3f * noise1(T * 0.06f);
      float swing = 0.55f + 0.6f * noise1(T * 0.08f + 20.f);
      phase += sdt * 6.2832f / (rock * tempo);
      tilt = maxTilt * swing * sinf(phase);
      FX_PROF(0, integrate(sdt, G * sinf(tilt), G * cosf(tilt)));
      // The rocking is near the liquid's resonance, so without losses the waves grow for minutes
      // until the simulation breaks up. A little viscous damping (as the real toy's thick liquids
      // have) and a speed cap (no skipping cells) keep it rocking steadily however long it runs.
      for (int i = 0; i < np; i++) {
        vx[i] *= damp; vy[i] *= damp;
        float v2 = vx[i] * vx[i] + vy[i] * vy[i];
        if (v2 > vmax * vmax) { float r = vmax / sqrtf(v2); vx[i] *= r; vy[i] *= r; }
      }
      FX_PROF(1, pushApart(1));
      FX_PROF(2, collide());
      FX_PROF(3, transfer(true, flipRatio));
      FX_PROF(4, markBubbles());
      FX_PROF(5, updateDensity());
      FX_PROF(6, solve(SOLVER_ITERS, sdt));
      FX_PROF(7, transfer(false, flipRatio));
    }
    // the odd random nudge somewhere along the box
    if (rng.f() < dt * 0.6f) {
      float cx = hc + rng.f() * W, amp = (rng.f() - 0.5f) * c * 0.25f * (0.3f + p.amount);
      for (int i = 0; i < np; i++) { float d = (px[i] - cx) / (W * 0.08f); vx[i] += amp * expf(-d * d); }
    }
  }

  // Tilt tank: the panel is the box and real gravity (from the IMU) pulls the liquid. Tilting the
  // panel tilts the surface; shaking or knocking it sloshes the liquid (amount = shake response).
  // Without an IMU it falls back to gently rocking on its own.
  void stepTank(float dt, const Params& p) {
    const float L = (float)(W > H ? W : H);
    const float Gt = 110.f * L / 128.f;      // px/s^2 for 1 g: slowed down so the sim stays stable
    const float gain = 1.f + 5.f * p.amount; // extra response to shakes
    float gx, gy;
    if (p.imu) { gx = p.gx; gy = p.gy; }
    else { phase += dt * 6.2832f / 9.f; gx = 0.25f * sinf(phase); gy = 1.f; }
    float k = dt / (0.4f + dt);
    sgx += (gx - sgx) * k; sgy += (gy - sgy) * k;
    float fx = sgx + gain * (gx - sgx), fy = sgy + gain * (gy - sgy);
    float fm = sqrtf(fx * fx + fy * fy);
    if (fm > 3.f) { fx *= 3.f / fm; fy *= 3.f / fm; }
    const float flipRatio = 0.9f;
    int sub = (int)ceilf(dt / (1.f / 40.f));  // physics at >= 40 Hz
    float sdt = dt / sub;
    const float vmax = 1.5f * hc / sdt;       // keep particles from skipping cells
    for (int s = 0; s < sub; s++) {
      T += sdt;
      integrate(sdt, Gt * fx, Gt * fy);
      for (int i = 0; i < np; i++) {
        float v2 = vx[i] * vx[i] + vy[i] * vy[i];
        if (v2 > vmax * vmax) { float r = vmax / sqrtf(v2); vx[i] *= r; vy[i] *= r; }
      }
      pushApart(1);
      collide();
      transfer(true, flipRatio);
      markBubbles();
      updateDensity();
      solve(SOLVER_ITERS, sdt);
      transfer(false, flipRatio);
    }
  }

  // One particle's blob added to the field at (x, y), in field cells (half pixels).
  void splatAt(float x, float y, float R, float R2, float iR2) {
    int x0 = (int)(x - R), x1 = (int)(x + R) + 1, y0 = (int)(y - R), y1 = (int)(y + R) + 1;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > fW) x1 = fW;
    if (y1 > fH) y1 = fH;
    for (int yy = y0; yy < y1; yy++) {
      float dy = yy + 0.5f - y, dy2 = dy * dy;
      if (dy2 >= R2) continue;
      float* f = field + yy * fW;
      float ddx = x0 + 0.5f - x, d2 = ddx * ddx + dy2;
      for (int xx = x0; xx < x1; xx++) {
        if (d2 < R2) { float q = 1.f - d2 * iR2; f[xx] += q * q; }
        d2 += 2.f * ddx + 1.f; ddx += 1.f;
      }
    }
  }

  void splat() {
    memset(field, 0, sizeof(float) * fW * fH);
    const float R = 0.5f * 2.2f * pr * 1.6f, R2 = R * R, iR2 = 1.f / R2;  // in field cells
    const float a = ppx ? clampf(sinceStep / lastStep, 0.f, 1.f) : 1.f;  // between the last two steps
    const float fw = 0.5f * W, fh = 0.5f * H;
    for (int i = 0; i < np; i++) {
      float x = ((ppx ? ppx[i] + (px[i] - ppx[i]) * a : px[i]) - hc) * 0.5f;   // pixel space, halved
      float y = ((ppy ? ppy[i] + (py[i] - ppy[i]) * a : py[i]) - hc) * 0.5f;
      splatAt(x, y, R, R2, iR2);
      // mirrored in the walls it is near, so the liquid's field runs on into the wall instead of
      // fading just before it (which the anti-aliased edge would draw as a surface)
      if (x < R) splatAt(-x, y, R, R2, iR2);
      if (x > fw - R) splatAt(2.f * fw - x, y, R, R2, iR2);
      if (y < R) splatAt(x, -y, R, R2, iR2);
      if (y > fh - R) splatAt(x, 2.f * fh - y, R, R2, iR2);
    }
    // a light 1-2-1 blur each way rounds off the bumps the particles leave along the surface
    for (int y = 0; y < fH; y++) {
      float* f = field + y * fW;
      float prev = f[0];
      for (int x = 0; x < fW; x++) {
        const float cur = f[x], next = x < fW - 1 ? f[x + 1] : cur;
        f[x] = 0.25f * (prev + next) + 0.5f * cur;
        prev = cur;
      }
    }
    for (int x = 0; x < fW; x++) {
      float prev = field[x];
      for (int y = 0; y < fH; y++) {
        float& c = field[y * fW + x];
        const float cur = c, next = y < fH - 1 ? field[(y + 1) * fW + x] : cur;
        c = 0.25f * (prev + next) + 0.5f * cur;
        prev = cur;
      }
    }
  }

  // Row y of the field scaled up to the panel's resolution (bilinear), into out[0..W).
  void fieldRow(int y, float* out) const {
    float v = (y + 0.5f) * 0.5f - 0.5f;
    v = v < 0.f ? 0.f : (v > fH - 1 ? fH - 1 : v);
    const int j0 = (int)v, j1 = j0 + 1 < fH ? j0 + 1 : j0;
    const float ty = v - j0;
    const float *A = field + j0 * fW, *B = field + j1 * fW;
    for (int x = 0; x < W; x++) {
      float u = (x + 0.5f) * 0.5f - 0.5f;
      u = u < 0.f ? 0.f : (u > fW - 1 ? fW - 1 : u);
      const int i0 = (int)u, i1 = i0 + 1 < fW ? i0 + 1 : i0;
      const float tx = u - i0;
      const float a = A[i0] + (A[i1] - A[i0]) * tx, b = B[i0] + (B[i1] - B[i0]) * tx;
      out[x] = a + (b - a) * ty;
    }
  }

  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    FX_PROF(8, splat());
    const float surfY = H - D;  // resting surface height
    for (int y = 0; y < H; y++) {
      float yc = y + 0.5f;
      Col oil = mix(P.oilTop, P.oilLow, clampf(yc / H, 0.f, 1.f));
      // liquid shading by height in the box: lighter up high (crests, splashes), deep colour below
      float dn = clampf((yc - (surfY - D * 0.3f)) / (D * 1.3f), 0.f, 1.f);
      Col liqBase = mix(P.surf, P.deep, powf(dn, 0.7f));
      // rows above, here and below, scaled up; each row is made once and kept for the next two
      float* fu = rowBuf + ((y + 2) % 3) * W;
      float* fr = rowBuf + (y % 3) * W;
      float* fd = rowBuf + ((y + 1) % 3) * W;
      if (y == 0) { fieldRow(0, fr); memcpy(fu, fr, sizeof(float) * W); }
      fieldRow(y < H - 1 ? y + 1 : y, fd);
      for (int x = 0; x < W; x++) {
        const float f = fr[x];
        Col c = oil;
        // Anti-aliased edge: the field's distance from the surface threshold, divided by its slope,
        // is the distance to the surface in pixels, so every edge is about one pixel soft however
        // steep the field is there. Well away from the threshold it is plain oil or plain liquid.
        if (f > thr * 0.2f) {
          const float gx = 0.5f * (fr[x < W - 1 ? x + 1 : x] - fr[x > 0 ? x - 1 : x]);
          const float gy = 0.5f * (fd[x] - fu[x]);   // > 0: liquid below, a surface facing up
          const float g2 = gx * gx + gy * gy + 1e-6f * thr * thr, rg = fastRsqrt(g2);
          const float d = (f - thr) * rg;             // pixels inside the liquid (< 0: outside)
          const float s = clampf(d + 0.5f, 0.f, 1.f);  // coverage of this pixel
          if (s > 0.f) {
            const float rim = clampf(1.6f - d, 0.f, 1.f);         // the first pixel or so inside
            const float up = clampf(gy * rg, 0.f, 1.f);           // how much the surface faces up
            Col liq = mix(liqBase, P.line, clampf(rim * (0.55f + 0.9f * up), 0.f, 0.95f));
            c = mix(oil, liq, s);
          }
        }
        out[y * W + x] = toRGB(c);
      }
      if (cham > 0.f) {  // chamfers: the cut corners black, with a smooth edge along the diagonal
        const float b = yc < H - yc ? yc : H - yc;
        const int n = (int)(cham - b + 1.f);
        for (int k = 0; k < n && k < W / 2; k++) {
          const int cov = (int)(256.f * clampf((k + 0.5f + b - cham) * 0.70711f + 0.5f, 0.f, 1.f));
          for (int side = 0; side < 2; side++) {
            RGB& q = out[y * W + (side ? W - 1 - k : k)];
            q.r = q.r * cov >> 8; q.g = q.g * cov >> 8; q.b = q.b * cov >> 8;
          }
        }
      }
    }
  }
};

class TiltTank : public Water {
 public:
  TiltTank() : Water(true) {}
};

}  // namespace fx

FX_REGISTER(wave, fx::effect<fx::Water>("wave", "Wave machine")
    .group("water", 10)
    .card(R"card(cl:['Oil (top)','Water','Wave crests'],amt:'Tilt',tog2:'Chamfered corners',pals:[['Blue','#00238c','#3296ff'],['Turquoise','#005578','#1eebcd'],['Violet','#2d0078','#a550ff'],['Amber','#821900','#ff7d14'],['Red','#780014','#ff323c'],['Green','#005a1e','#3ce65a'],['Pink','#780a5a','#ff5ac8'],['Gold','#8c5a00','#ffd23c']])card"));

FX_REGISTER(tank, fx::effect<fx::TiltTank>("tank", "Tilt tank")
    .group("water", 90)
    .amount(30)
    .card(R"card(cl:['Oil (top)','Water','Wave crests'],amt:'Shake response',pals:[['Blue','#00238c','#3296ff'],['Turquoise','#005578','#1eebcd'],['Violet','#2d0078','#a550ff'],['Amber','#821900','#ff7d14'],['Red','#780014','#ff323c'],['Green','#005a1e','#3ce65a'],['Pink','#780a5a','#ff5ac8'],['Gold','#8c5a00','#ffd23c']])card"));
