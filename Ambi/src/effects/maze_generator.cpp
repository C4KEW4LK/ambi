#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Maze generator
// Mazes being built by one algorithm after another, step by step. Each cell is coloured by when it
// joined the maze, so each algorithm's way of growing shows: the backtracker's long winding run,
// Prim's spreading blob, Kruskal's scattered pieces joining up, Wilson's loop-erased random walks
// (shown as they wander), Aldous-Broder's aimless walker, the binary tree's and sidewinder's
// row-by-row sweep, hunt-and-kill's scans, recursive division's walls splitting open space, the
// growing tree. When a maze is done its solution is traced, then the next begins. Amount =
// algorithm, amount2 = path width, flag = show the algorithm's name.
class MazeGen : public Effect {
  enum { BACKTRACK, PRIM, KRUSKAL, WILSON, ALDOUS, BINTREE, SIDEWINDER, HUNTKILL, DIVISION, GROWING, NALG };
  static const int MAXC = 1400;
  uint8_t *wall = nullptr, *mark = nullptr, *dir = nullptr;  // wall bits (1 N, 2 E, 4 S, 8 W); 1 = walk / frontier
  uint16_t *order = nullptr, *par = nullptr, *edges = nullptr;  // order carved (0 = not yet); union-find / BFS parents
  int16_t *stk = nullptr, *lst = nullptr, *path = nullptr;
  int cw = 0, ch = 0, pitch = 4, ox = 0, oy = 0, total = 0;
  int alg = 0, chosen = -2, sizeSel = -1, carved = 0, nstk = 0, nlst = 0, nedge = 0, npath = 0;
  int cur = -1, walkStart = -1, idx = 0, runStart = 0, huntRow = 0, counter = 0;
  bool hunting = false;  // hunt and kill: scanning for a new start (the highlight sweeps the rows)
  int scanC = 0;         // the cell it is looking at
  bool rowOpen = false;  // this row has a cell not yet in the maze
  bool walking = false;
  int phase = 0;  // 0 building, 1 pause, 2 tracing the solution, 3 showing it, 4 fading
  float pt = 0, budget = 0;
  struct Pal { Col bg, wall, c0, c1, c2, hi, path; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{2, 2, 6}, {16, 16, 26}, {}, {}, {}, {255, 255, 255}, {255, 255, 255}, true},                                       // rainbow
        {{4, 10, 30}, {12, 30, 70}, {30, 70, 190}, {70, 160, 255}, {220, 240, 255}, {255, 200, 60}, {255, 120, 40}, false},  // blueprint
        {{6, 2, 0}, {26, 9, 2}, {120, 20, 0}, {255, 120, 0}, {255, 230, 140}, {120, 220, 255}, {80, 200, 255}, false},      // ember
        {{2, 6, 2}, {10, 24, 10}, {20, 90, 30}, {90, 200, 60}, {220, 255, 170}, {255, 240, 120}, {255, 80, 160}, false},    // moss
        {{4, 2, 8}, {22, 12, 36}, {60, 20, 140}, {170, 70, 255}, {255, 200, 255}, {120, 255, 200}, {60, 255, 160}, false},   // violet
        {{0, 4, 8}, {8, 24, 36}, {0, 80, 120}, {30, 200, 210}, {200, 255, 250}, {255, 140, 60}, {255, 200, 80}, false},     // ocean
        {{6, 2, 4}, {30, 10, 20}, {120, 20, 60}, {255, 90, 140}, {255, 220, 230}, {120, 220, 255}, {100, 255, 220}, false}, // rose
        {{2, 2, 3}, {18, 18, 22}, {60, 60, 70}, {150, 150, 160}, {250, 250, 255}, {255, 60, 60}, {255, 200, 60}, false},    // mono
    };
    return P[i % NUM_PALETTES];
  }
  static const char* name(int a) {
    static const char* N[NALG] = {"RECURSIVE BACKTRACKER", "PRIM", "KRUSKAL", "WILSON", "ALDOUS BRODER", "BINARY TREE",
                                  "SIDEWINDER", "HUNT AND KILL", "RECURSIVE DIVISION", "GROWING TREE"};
    return N[a];
  }
  int nb(int c, int d) const {
    const int x = c % cw, y = c / cw;
    if (d == 0) return y > 0 ? c - cw : -1;
    if (d == 1) return x < cw - 1 ? c + 1 : -1;
    if (d == 2) return y < ch - 1 ? c + cw : -1;
    return x > 0 ? c - 1 : -1;
  }
  void touch(int c) { if (!order[c]) { order[c] = (uint16_t)(++counter); carved++; } }
  void link(int c, int d) {
    const int n = nb(c, d);
    if (n < 0) return;
    wall[c] &= ~(1 << d); wall[n] &= ~(1 << ((d + 2) & 3));
    touch(c); touch(n);
  }
  int randUncarvedNb(int c, int* d_) {
    int opts[4], no = 0;
    for (int d = 0; d < 4; d++) { const int n = nb(c, d); if (n >= 0 && !order[n]) opts[no++] = d; }
    if (!no) return -1;
    *d_ = opts[rng.next() % no];
    return nb(c, *d_);
  }
  int find(int a) { while (par[a] != a) { par[a] = par[par[a]]; a = par[a]; } return a; }
  void begin(int a) {
    alg = a; phase = 0; pt = 0; budget = 0; carved = 0; counter = 0; nstk = nlst = nedge = npath = 0;
    walking = false; cur = -1; idx = 0; runStart = 0; huntRow = 0; hunting = false; scanC = 0; rowOpen = false;
    for (int i = 0; i < total; i++) { wall[i] = 15; order[i] = 0; mark[i] = 0; dir[i] = 0; }
    const int start = (int)(rng.f() * total) % total;
    switch (alg) {
      case BACKTRACK: case GROWING: touch(start); stk[nstk++] = (int16_t)start; break;
      case PRIM:
        touch(start);
        for (int d = 0; d < 4; d++) { const int n = nb(start, d); if (n >= 0) { mark[n] = 1; lst[nlst++] = (int16_t)n; } }
        break;
      case KRUSKAL:
        for (int i = 0; i < total; i++) {
          par[i] = (uint16_t)i;
          if (i % cw < cw - 1) edges[nedge++] = (uint16_t)(i * 2);      // east edge of cell i
          if (i / cw < ch - 1) edges[nedge++] = (uint16_t)(i * 2 + 1);  // south edge
        }
        for (int i = nedge - 1; i > 0; i--) { const int j = rng.next() % (i + 1); uint16_t t = edges[i]; edges[i] = edges[j]; edges[j] = t; }
        break;
      case WILSON: touch(start); break;
      case ALDOUS: case HUNTKILL: touch(start); cur = start; break;
      case DIVISION:  // open space, walls only round the edge; chambers get split
        for (int i = 0; i < total; i++) {
          const int x = i % cw, y = i / cw;
          wall[i] = (y == 0 ? 1 : 0) | (x == cw - 1 ? 2 : 0) | (y == ch - 1 ? 4 : 0) | (x == 0 ? 8 : 0);
          order[i] = 1;
        }
        carved = total; counter = 1;
        lst[0] = 0; lst[1] = 0; lst[2] = (int16_t)cw; lst[3] = (int16_t)ch; nlst = 4;  // chambers as x, y, w, h
        break;
      default: break;
    }
  }
  // one unit of work; returns how much of the frame's budget it used (carving a cell = 1)
  static constexpr float SCAN_COST = 0.5f;  // hunt and kill: a cell looked at while scanning
  float work() {
    switch (alg) {
      case BACKTRACK: case GROWING: {
        if (!nstk) return -1;
        // growing tree: half the time the newest cell (a backtracker), half a random one (Prim-like)
        const int k = alg == GROWING && (rng.next() & 1) ? (int)(rng.next() % nstk) : nstk - 1;
        const int c = stk[k];
        int d, n = randUncarvedNb(c, &d);
        if (n < 0) {
          stk[k] = stk[--nstk];
          // the backtracker walks back a cell at a time to where it can branch: the highlight goes with it
          if (alg == BACKTRACK) { cur = nstk ? stk[nstk - 1] : -1; return 1; }
          return 0.05f;
        }
        link(c, d); stk[nstk++] = (int16_t)n; cur = n;
        return 1;
      }
      case PRIM: {
        if (!nlst) return -1;
        const int k = rng.next() % nlst, c = lst[k];
        lst[k] = lst[--nlst]; mark[c] = 0;
        int opts[4], no = 0;
        for (int d = 0; d < 4; d++) { const int n = nb(c, d); if (n >= 0 && order[n]) opts[no++] = d; }
        if (no) link(c, opts[rng.next() % no]);
        for (int d = 0; d < 4; d++) { const int n = nb(c, d); if (n >= 0 && !order[n] && !mark[n]) { mark[n] = 1; lst[nlst++] = (int16_t)n; } }
        cur = c;
        return 1;
      }
      case KRUSKAL: {
        while (nedge > 0) {
          const int e = edges[--nedge], c = e >> 1, d = (e & 1) ? 2 : 1, n = nb(c, d);
          const int a = find(c), b = find(n);
          if (a == b) continue;
          par[a] = (uint16_t)b; link(c, d); cur = n;
          return 1;
        }
        return -1;
      }
      case WILSON: {
        if (carved >= total) return -1;
        if (!walking) {  // a new walk from a random cell not yet in the maze
          int c = (int)(rng.f() * total) % total;
          while (order[c]) c = (c + 1) % total;
          walkStart = cur = c; mark[c] = 1; walking = true;
          return 0.02f;
        }
        int opts[4], no = 0;
        for (int d = 0; d < 4; d++) if (nb(cur, d) >= 0) opts[no++] = d;
        const int d = opts[rng.next() % no], n = nb(cur, d);
        dir[cur] = (uint8_t)d;
        if (order[n]) {  // reached the maze: carve the (loop-erased) walk into it
          int x = walkStart, guard = 0;
          while (x >= 0 && mark[x] && guard++ < total) { const int dd = dir[x]; mark[x] = 0; link(x, dd); x = nb(x, dd); }
          walking = false; cur = n;
          return 1;
        }
        if (mark[n]) {  // walked into its own path: erase the loop
          int x = nb(n, dir[n]), guard = 0;
          while (x != n && x >= 0 && guard++ < total) { mark[x] = 0; x = nb(x, dir[x]); }
        }
        mark[n] = 1; cur = n;
        return 0.02f;
      }
      case ALDOUS: {
        if (carved >= total) return -1;
        int opts[4], no = 0;
        for (int d = 0; d < 4; d++) if (nb(cur, d) >= 0) opts[no++] = d;
        const int d = opts[rng.next() % no], n = nb(cur, d);
        const bool fresh = !order[n];
        if (fresh) link(cur, d);
        cur = n;
        return fresh ? 1.f : 0.02f;
      }
      case BINTREE: case SIDEWINDER: {
        if (idx >= total) return -1;
        const int c = idx++, x = c % cw, y = c / cw;
        touch(c); cur = c;
        if (alg == BINTREE) {  // north or east
          const bool canN = y > 0, canE = x < cw - 1;
          if (canN && canE) link(c, (rng.next() & 1) ? 0 : 1);
          else if (canN) link(c, 0);
          else if (canE) link(c, 1);
        } else {  // sidewinder: runs east along the row, each closed by one passage north
          if (x == 0) runStart = c;
          if (y == 0) { if (x < cw - 1) link(c, 1); }
          else if (x == cw - 1 || (rng.next() & 1)) {
            const int pick = runStart + (int)(rng.next() % (c - runStart + 1));
            link(pick, 0); runStart = c + 1;
          } else link(c, 1);
        }
        return 1;
      }
      case HUNTKILL: {
        if (!hunting) {
          int d, n = randUncarvedNb(cur, &d);
          if (n >= 0) { link(cur, d); cur = n; return 1; }
          // stuck: hunt, row by row from the first row not yet all in the maze, for a cell not yet
          // in it that touches it
          hunting = true; scanC = huntRow * cw; cur = scanC; rowOpen = false;
          return SCAN_COST;
        }
        if (scanC >= total) { hunting = false; return -1; }
        const int c = scanC;
        cur = c;
        if (!order[c]) {
          rowOpen = true;
          int opts[4], no = 0;
          for (int dd = 0; dd < 4; dd++) { const int m = nb(c, dd); if (m >= 0 && order[m]) opts[no++] = dd; }
          if (no) { link(c, opts[rng.next() % no]); hunting = false; return 1; }
        }
        if (++scanC % cw == 0) {  // end of a row: if all of it is in the maze, later hunts start below it
          if (!rowOpen && huntRow == scanC / cw - 1) huntRow = scanC / cw;
          rowOpen = false;
        }
        return SCAN_COST;
      }
      case DIVISION: {
        while (nlst >= 4) {
          nlst -= 4;
          const int x = lst[nlst], y = lst[nlst + 1], w = lst[nlst + 2], h = lst[nlst + 3];
          if (w < 2 || h < 2) continue;
          const bool horiz = h > w || (h == w && (rng.next() & 1));
          counter++;
          if (horiz) {  // a wall across, between rows y + k - 1 and y + k, with one gap
            const int k = 1 + (int)(rng.next() % (h - 1)), gap = x + (int)(rng.next() % w);
            for (int i = x; i < x + w; i++)
              if (i != gap) { const int c = (y + k - 1) * cw + i; wall[c] |= 4; wall[c + cw] |= 1; }
            for (int yy = y + k; yy < y + h; yy++) for (int i = x; i < x + w; i++) order[yy * cw + i] = (uint16_t)counter;
            lst[nlst++] = (int16_t)x; lst[nlst++] = (int16_t)y; lst[nlst++] = (int16_t)w; lst[nlst++] = (int16_t)k;
            lst[nlst++] = (int16_t)x; lst[nlst++] = (int16_t)(y + k); lst[nlst++] = (int16_t)w; lst[nlst++] = (int16_t)(h - k);
          } else {
            const int k = 1 + (int)(rng.next() % (w - 1)), gap = y + (int)(rng.next() % h);
            for (int j = y; j < y + h; j++)
              if (j != gap) { const int c = j * cw + x + k - 1; wall[c] |= 2; wall[c + 1] |= 8; }
            for (int j = y; j < y + h; j++) for (int i = x + k; i < x + w; i++) order[j * cw + i] = (uint16_t)counter;
            lst[nlst++] = (int16_t)x; lst[nlst++] = (int16_t)y; lst[nlst++] = (int16_t)k; lst[nlst++] = (int16_t)h;
            lst[nlst++] = (int16_t)(x + k); lst[nlst++] = (int16_t)y; lst[nlst++] = (int16_t)(w - k); lst[nlst++] = (int16_t)h;
          }
          return 1.5f;
        }
        return -1;
      }
    }
    return -1;
  }
  void solve() {  // breadth-first from the top-left cell to the bottom-right one
    for (int i = 0; i < total; i++) par[i] = 0xFFFF;
    int head = 0, tail = 0;
    stk[tail++] = 0; par[0] = 0;
    while (head < tail) {
      const int c = stk[head++];
      if (c == total - 1) break;
      for (int d = 0; d < 4; d++) {
        const int n = nb(c, d);
        if (n >= 0 && !(wall[c] & (1 << d)) && par[n] == 0xFFFF) { par[n] = (uint16_t)c; stk[tail++] = (int16_t)n; }
      }
    }
    npath = 0;
    if (par[total - 1] == 0xFFFF) return;
    for (int c = total - 1; npath < MAXC; c = par[c]) { path[npath++] = (int16_t)c; if (!c) break; }
  }
  void layout(int sel) {
    static const int PITCH[5] = {3, 4, 5, 6, 8};
    pitch = PITCH[sel < 0 ? 0 : (sel > 4 ? 4 : sel)];
    cw = (W - 1) / pitch; ch = (H - 1) / pitch;
    while (cw * ch > MAXC) { pitch++; cw = (W - 1) / pitch; ch = (H - 1) / pitch; }
    total = cw * ch;
    ox = (W - (cw * pitch + 1)) / 2; oy = (H - (ch * pitch + 1)) / 2;
  }
  int pickAlg() const { return chosen; }

 public:
  ~MazeGen() { release(); }
  void release() override { free(wall); wall = nullptr; sizeSel = -1; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; sizeSel = -1; chosen = -2;
    if (!wall) {
      wall = (uint8_t*)malloc(MAXC * (3 + 2 * 2 + 3 * 2) + MAXC * 2 * 2);
      if (!wall) return;
      mark = wall + MAXC; dir = mark + MAXC;
      order = (uint16_t*)(dir + MAXC); par = order + MAXC;
      stk = (int16_t*)(par + MAXC); lst = stk + MAXC; path = lst + MAXC;
      edges = (uint16_t*)(path + MAXC);
    }
    alg = (int)(rng.f() * NALG) % NALG;
  }
  bool atBreak() const override { return phase >= 3; }  // built and solved
  int customBase() const override { return 1; }  // custom colours recolour the Blueprint palette (dark to bright)
  void step(float dt, const Params& p) override {
    T += dt;
    if (!wall) return;
    const int sel = (int)(clampf(p.amount2, 0.f, 1.f) * 4.f + 0.5f);
    const int ch_ = optIndex(p.amount, NALG);
    if (sel != sizeSel || ch_ != chosen) {
      sizeSel = sel; chosen = ch_;
      layout(sel);
      begin(chosen);
    }
    pt += dt;
    if (phase == 0) {
      // about 15 s (30 s at 1x) whatever the size; random walks get many cheap moves per cell
      // (the backtracker's steps back count as moves too: every cell is walked into and back out of;
      // hunt and kill's scans come to about as much again)
      const float units = alg == BACKTRACK ? 2.f * total : alg == HUNTKILL ? 1.85f * total : (float)total;
      budget += dt * units / 15.f;
      if (budget > units) budget = units;
      for (int guard = 0; budget > 0 && guard < 60000; guard++) {
        const float u = work();
        if (u < 0) { phase = 1; pt = 0; cur = -1; break; }
        budget -= u;
      }
    } else if (phase == 1 && pt > 1.5f) { solve(); phase = 2; pt = 0; }
    else if (phase == 2 && pt > 2.5f) { phase = 3; pt = 0; }
    else if (phase == 3 && pt > 4.f) { phase = 4; pt = 0; }
    else if (phase == 4 && pt > 1.f) begin(pickAlg());
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg);
    if (!wall || !total) return;
    const float fade = phase == 4 ? 1.f - pt : 1.f;
    auto cellCol = [&](int c) -> Col {
      if (!order[c]) return P.bg;
      const float t = (float)order[c] / (alg == DIVISION ? fmaxf(1.f, (float)counter) : (float)total);
      Col k;
      if (P.rainbow) k = hueCol(t * 0.85f);
      else k = t < 0.5f ? mix(P.c0, P.c1, t * 2.f) : mix(P.c1, P.c2, t * 2.f - 1.f);
      return mul(k, 0.85f);
    };
    // lattice: wall colour everywhere first, then cells and the open passages between them
    for (int y = oy; y <= oy + ch * pitch && y < H; y++)
      for (int x = ox; x <= ox + cw * pitch && x < W; x++) out[y * W + x] = toRGB(P.wall);
    const int in = pitch - 1;
    for (int c = 0; c < total; c++) {
      const int cx = ox + 1 + (c % cw) * pitch, cy = oy + 1 + (c / cw) * pitch;
      Col col = cellCol(c);
      if (mark[c]) col = mix(col, P.hi, 0.6f);
      if (c == cur) col = {255, 255, 255};
      const RGB rc = toRGB(mul(col, fade));
      for (int yy = 0; yy < in; yy++) for (int xx = 0; xx < in; xx++) out[(cy + yy) * W + cx + xx] = rc;
      // passages east and south, in the colour of the later of the two cells
      const int e = nb(c, 1), s = nb(c, 2);
      if (e >= 0 && !(wall[c] & 2)) {
        Col pc = order[e] > order[c] ? cellCol(e) : col;
        if (c == cur || e == cur) pc = {255, 255, 255};
        const RGB rp = toRGB(mul(pc, fade));
        for (int yy = 0; yy < in; yy++) out[(cy + yy) * W + cx + in] = rp;
      }
      if (s >= 0 && !(wall[c] & 4)) {
        Col pc = order[s] > order[c] ? cellCol(s) : col;
        if (c == cur || s == cur) pc = {255, 255, 255};
        const RGB rp = toRGB(mul(pc, fade));
        for (int xx = 0; xx < in; xx++) out[(cy + in) * W + cx + xx] = rp;
      }
      // Wilson's walk in progress: join each step to the next so it reads as a trail
      if (mark[c] && alg == WILSON && c != cur) {
        const int d = dir[c], n = nb(c, d);
        if (n >= 0) {
          const RGB rw = toRGB(mul(mix(P.bg, P.hi, 0.6f), fade));
          const int px = d == 1 ? cx + in : (d == 3 ? cx - 1 : -1), py = d == 2 ? cy + in : (d == 0 ? cy - 1 : -1);
          if (px >= 0) for (int yy = 0; yy < in; yy++) out[(cy + yy) * W + px] = rw;
          if (py >= 0) for (int xx = 0; xx < in; xx++) out[py * W + cx + xx] = rw;
        }
      }
      // corner where four open passages meet (recursive division's open space)
      if (e >= 0 && s >= 0 && !(wall[c] & 2) && !(wall[c] & 4) && !(wall[e] & 4) && !(wall[s] & 2))
        out[(cy + in) * W + cx + in] = rc;
    }
    // the solution, traced from the start
    if (phase >= 2 && npath > 1) {
      const int show = phase == 2 ? (int)(npath * clampf(pt / 2.5f, 0.f, 1.f)) : npath;
      for (int i = npath - 1; i > npath - 1 - show && i > 0; i--) {
        float x0 = ox + (path[i] % cw) * pitch + pitch * 0.5f, y0 = oy + (path[i] / cw) * pitch + pitch * 0.5f;
        float x1 = ox + (path[i - 1] % cw) * pitch + pitch * 0.5f, y1 = oy + (path[i - 1] / cw) * pitch + pitch * 0.5f;
        blendLine(out, W, H, x0, y0, x1, y1, P.path, 0.95f * fade);
      }
    }
    if (p.flag) {  // the algorithm's name, on a dark strip
      const char* nm = name(alg);
      const int len = (int)strlen(nm) * 4;
      for (int y = 0; y < 7; y++) for (int x = 0; x < len + 2 && x < W; x++) blendPx(out, W, H, x, y, {0, 0, 0}, 0.7f);
      tinyText(out, W, H, 1, 1, nm, mul({230, 230, 230}, fade), 1.f);
    }
  }
};

}  // namespace fx

FX_REGISTER(mazegen, fx::effect<fx::MazeGen>("mazegen", "Maze generator")
    .group("computers", 60)
    .amount(44)
    .cycleChoices(30)
    .card(R"card(tog2:'Show the name',cl:['Background','Older cells','Newer cells'],amt:'Algorithm',amtOpts:['Recursive backtracker',"Prim's","Kruskal's","Wilson's",'Aldous-Broder','Binary tree','Sidewinder','Hunt and kill','Recursive division','Growing tree'],amt2:'Path width',amt2Opts:['2 px','3 px','4 px','5 px','7 px'],pals:[['Rainbow','#ff3c3c','#3cc8ff'],['Blueprint','#1e46be','#dcf0ff'],['Ember','#ff7800','#ffe68c'],['Moss','#5ac83c','#dcffaa'],['Violet','#aa46ff','#ffc8ff'],['Ocean','#1ec8d2','#c8fffa'],['Rose','#ff5a8c','#ffdce6'],['Mono','#96969f','#fafaff']])card"));
