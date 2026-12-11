#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Pathfinding
// A search finds its way across a random map, step by step: from the green start to the red goal, round
// rocks, through grass (cheap), mud and water (dearer). The frontier (cells waiting to be looked at) is
// white, the cells already searched take a colour by how far they are from the start; when the goal is
// reached the route is drawn. Then the next search: when the method changes (the cycle through them) it
// runs on the same map, so they can be compared; otherwise, and after a few runs, a new map.
// Amount = method (A*, Dijkstra, breadth-first, greedy best-first), amount2 = cell size, flag = show the
// name, flag3 = diagonal moves, amount3 = map (grass, mud and water; or just floor and walls).
class Pathfinding : public Effect {
  enum { ASTAR, DIJKSTRA, BFS, GREEDY, NALG };
  int cs = 2, GW = 0, GH = 0, N = 0;
  uint8_t* ter = nullptr;    // 0 grass, 1 mud, 2 water, 3 rock
  uint8_t* st = nullptr;     // 0 not seen, 1 frontier, 2 searched, 3 on the route
  float* g = nullptr;        // cost from the start
  float* key = nullptr;      // priority
  uint16_t* par = nullptr;   // where it was reached from
  uint16_t* heap = nullptr;  // priority queue (or the queue, breadth-first)
  uint16_t* hpos = nullptr;  // each cell's place in the heap
  int hn = 0, qh = 0, qt = 0;
  int S = 0, G = 0, alg = 0, runs = 0, phase = 0, routeLen = 0, routeShown = 0;
  bool costs = true, diag = true;
  float acc = 0, ph = 0, gmax = 1, nameT = 0;

  float cost(int i) const { static const float C[3] = {1, 3, 6}; return costs ? C[ter[i] < 3 ? ter[i] : 0] : 1.f; }
  float hdist(int i) const {
    const float dx = fabsf((float)(i % GW - G % GW)), dy = fabsf((float)(i / GW - G / GW));
    return diag ? fmaxf(dx, dy) + 0.414f * fminf(dx, dy) : dx + dy;
  }
  // binary heap on key[]
  void up(int k) {
    const uint16_t v = heap[k];
    while (k > 0) { const int pk = (k - 1) >> 1; if (key[heap[pk]] <= key[v]) break; heap[k] = heap[pk]; hpos[heap[k]] = k; k = pk; }
    heap[k] = v; hpos[v] = k;
  }
  void down(int k) {
    const uint16_t v = heap[k];
    for (;;) {
      int c = 2 * k + 1;
      if (c >= hn) break;
      if (c + 1 < hn && key[heap[c + 1]] < key[heap[c]]) c++;
      if (key[heap[c]] >= key[v]) break;
      heap[k] = heap[c]; hpos[heap[k]] = k; k = c;
    }
    heap[k] = v; hpos[v] = k;
  }
  void push(int i) {
    if (alg == BFS) { heap[qt++] = (uint16_t)i; return; }
    if (st[i] == 1) { up(hpos[i]); return; }
    heap[hn] = (uint16_t)i; hpos[i] = hn; hn++; up(hn - 1);
  }
  int pop() {
    if (alg == BFS) return qh < qt ? heap[qh++] : -1;
    if (!hn) return -1;
    const int v = heap[0];
    heap[0] = heap[--hn]; hpos[heap[0]] = 0;
    if (hn) down(0);
    return v;
  }
  bool reachable() {  // breadth-first flood from the start, ignoring costs
    memset(st, 0, N);
    int h = 0, t = 0;
    heap[t++] = (uint16_t)S; st[S] = 1;
    while (h < t) {
      const int i = heap[h++];
      if (i == G) return true;
      const int x = i % GW, y = i / GW;
      static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
      for (auto& d : D) {
        const int nx = x + d[0], ny = y + d[1];
        if (nx < 0 || ny < 0 || nx >= GW || ny >= GH) continue;
        const int j = ny * GW + nx;
        if (!st[j] && ter[j] != 3) { st[j] = 1; heap[t++] = (uint16_t)j; }
      }
    }
    return false;
  }
  void newMap() {
    for (int tries = 0; tries < 20; tries++) {
      const float ox = rng.f() * 500, oy = rng.f() * 500, ox2 = rng.f() * 500;
      const float sc = 14.f / cs * (H / 64.f);  // features about 14 px across on a 64 px high panel
      for (int y = 0; y < GH; y++)
        for (int x = 0; x < GW; x++) {
          const float a = fbm2(x / sc + ox, y / sc + oy, 3), b = fbm2(x / (sc * 1.3f) + ox2, y / (sc * 1.3f), 3);
          ter[y * GW + x] = a > 0.63f ? 3 : !costs ? 0 : b > 0.66f ? 2 : b > 0.56f ? 1 : 0;
        }
      const int sy = GH / 4 + (int)(rng.f() * GH / 2), gy = GH / 4 + (int)(rng.f() * GH / 2);
      S = sy * GW + 1 + GW / 40; G = gy * GW + GW - 2 - GW / 40;
      for (int k = 0; k < 2; k++) {
        const int e = k ? G : S, ex = e % GW, ey = e / GW;
        for (int y = ey - 2; y <= ey + 2; y++)
          for (int x = ex - 2; x <= ex + 2; x++)
            if (x >= 0 && y >= 0 && x < GW && y < GH) ter[y * GW + x] = 0;
      }
      if (reachable()) break;
      if (tries == 19) {  // carve a way: across on the start's row, then up or down to the goal
        for (int x = S % GW; x <= G % GW; x++) ter[(S / GW) * GW + x] = 0;
        for (int y = S / GW < G / GW ? S / GW : G / GW; y <= (S / GW > G / GW ? S / GW : G / GW); y++) ter[y * GW + G % GW] = 0;
      }
    }
    runs = 0;
  }
  void startSearch() {
    memset(st, 0, N);
    for (int i = 0; i < N; i++) g[i] = 1e9f;
    hn = qh = qt = 0;
    g[S] = 0; key[S] = alg == DIJKSTRA ? 0 : hdist(S);
    push(S); st[S] = 1;
    phase = 0; acc = 0; gmax = 1; routeLen = routeShown = 0; nameT = 0;
    runs++;
  }
  void expand() {
    const int i = pop();
    if (i < 0) { phase = 1; return; }  // nothing left (can't happen: the map is checked)
    if (st[i] == 2) return;
    st[i] = 2;
    if (g[i] > gmax) gmax = g[i];
    if (i == G) {  // found: mark the route
      phase = 1; ph = 0;
      routeLen = 0;
      for (int k = G; k != S && routeLen < N; k = par[k]) routeLen++;
      return;
    }
    const int x = i % GW, y = i / GW;
    for (int dy = -1; dy <= 1; dy++)
      for (int dx = -1; dx <= 1; dx++) {
        if (!dx && !dy) continue;
        if ((dx && dy) && !diag) continue;
        const int nx = x + dx, ny = y + dy;
        if (nx < 0 || ny < 0 || nx >= GW || ny >= GH) continue;
        const int j = ny * GW + nx;
        if (ter[j] == 3 || st[j] == 2) continue;
        if (dx && dy && (ter[y * GW + nx] == 3 || ter[ny * GW + x] == 3)) continue;  // no squeezing between rocks
        if (alg == BFS) {
          if (st[j] == 0) { g[j] = g[i] + 1; par[j] = (uint16_t)i; st[j] = 1; push(j); }
          continue;
        }
        const float ng = g[i] + cost(j) * (dx && dy ? 1.414f : 1.f);
        if (ng < g[j]) {
          g[j] = ng; par[j] = (uint16_t)i;
          key[j] = alg == DIJKSTRA ? ng : alg == GREEDY ? hdist(j) : ng + hdist(j);
          push(j); st[j] = 1;
        }
      }
  }
  struct Pal { Col v0, v1, v2, front, route; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{150, 40, 220}, {40, 120, 255}, {40, 230, 220}, {230, 255, 255}, {255, 215, 40}},   // rainbow
        {{20, 60, 140}, {30, 150, 200}, {140, 230, 240}, {255, 255, 255}, {255, 200, 60}},   // ocean
        {{120, 10, 10}, {230, 90, 10}, {255, 200, 60}, {255, 250, 220}, {120, 230, 255}},    // ember
        {{30, 90, 30}, {120, 190, 40}, {220, 240, 120}, {255, 255, 220}, {255, 120, 200}},   // moss
        {{70, 20, 140}, {170, 60, 220}, {255, 140, 230}, {255, 230, 255}, {120, 255, 200}},  // violet
        {{255, 0, 160}, {0, 200, 255}, {120, 255, 60}, {255, 255, 255}, {255, 240, 0}},      // neon
        {{60, 60, 70}, {140, 140, 150}, {220, 220, 230}, {255, 255, 255}, {255, 70, 70}},    // mono
        {{20, 50, 150}, {60, 120, 220}, {170, 210, 255}, {255, 255, 255}, {255, 255, 255}},  // blueprint
    };
    return P[i % NUM_PALETTES];
  }

 public:
  ~Pathfinding() { release(); }
  void release() override {
    free(ter); free(st); free(g); free(key); free(par); free(heap); free(hpos);
    ter = st = nullptr; g = key = nullptr; par = heap = hpos = nullptr; N = 0;
  }
  bool atBreak() const override { return phase == 2; }
  void reset(int w, int h) override { release(); W = w; H = h; T = 0; cs = 0; }
  void step(float dt, const Params& p) override {
    T += dt; nameT += p.realDt;
    static const int CS[4] = {1, 2, 3, 4};
    const int wantCs = CS[optIndex(p.amount2, 4)];
    const int a = optIndex(p.amount, NALG);
    const bool c2 = optIndex(p.amount3, 2) == 0, d2 = p.flag3;
    if (wantCs != cs) {  // (re)allocate for this cell size
      release();
      cs = wantCs; GW = (W + cs - 1) / cs; GH = (H + cs - 1) / cs; N = GW * GH;
      if (N > 65535) { N = 0; return; }
      ter = (uint8_t*)malloc(N); st = (uint8_t*)malloc(N); g = (float*)malloc(4 * N); key = (float*)malloc(4 * N);
      par = (uint16_t*)malloc(2 * N); heap = (uint16_t*)malloc(2 * N * 8); hpos = (uint16_t*)malloc(2 * N);
      if (!ter || !st || !g || !key || !par || !heap || !hpos) { release(); return; }
      alg = a; costs = c2; diag = d2;
      newMap(); startSearch();
      return;
    }
    if (!N) return;
    if (a != alg || c2 != costs || d2 != diag) {  // another method (or rule): the same map
      const bool other = c2 != costs;
      alg = a; costs = c2; diag = d2;
      if (runs >= 4 || other) newMap();
      startSearch();
      return;
    }
    if (phase == 0) {
      acc += dt * fmaxf(60.f, N / 9.f);  // a search over the whole map takes about 9 s
      int n = (int)acc;
      acc -= n;
      while (n-- > 0 && phase == 0) expand();
    } else if (phase == 1) {
      ph += dt;
      routeShown = (int)(routeLen * fminf(1.f, ph / 1.5f));
      if (ph > 1.5f) { phase = 2; ph = 0; }
    } else if (phase == 2) {
      ph += dt;
      if (ph > 4.f) { phase = 3; ph = 0; }
    } else {
      ph += dt;
      if (ph > 0.8f) { newMap(); startSearch(); }
    }
  }
  void draw(RGB* out, const Params& p) override {
    if (!N) { for (int i = 0; i < W * H; i++) out[i] = {0, 0, 0}; return; }
    const Pal& P = pal(p.palette);
    static const Col TC[4] = {{22, 58, 26}, {78, 56, 30}, {20, 48, 110}, {105, 105, 118}};
    const Col stops[3] = {P.v0, P.v1, P.v2};
    // the route: walk back from the goal, marking as many cells as are shown
    if (routeShown > 0) {
      int k = G, n = 0;
      for (; k != S && n < routeLen - routeShown; n++) k = par[k];
      for (; k != S; k = par[k]) st[k] = 3;
    }
    const float fade = phase == 3 ? fmaxf(0.f, 1.f - ph / 0.8f) : 1.f;
    const float pulse = 0.7f + 0.3f * fsin(T * 6.f);
    for (int cy = 0; cy < GH; cy++)
      for (int cx = 0; cx < GW; cx++) {
        const int i = cy * GW + cx;
        const int t = ter[i];
        Col c = costs ? TC[t] : t == 3 ? Col{120, 120, 134} : Col{14, 14, 18};  // floor and walls: two colours
        if (st[i] == 2) c = mix(c, gradient(stops, 3, g[i] / gmax), 0.6f);
        else if (st[i] == 1) c = P.front;
        else if (st[i] == 3) c = P.route;
        if (i == S) c = {60, 255, 90};
        if (i == G) c = mul({255, 60, 60}, pulse);
        c = mul(c, fade);
        for (int yy = 0; yy < cs; yy++) {
          const int y = cy * cs + yy;
          if (y >= H) break;
          const Col cc = (t == 3 && yy == 0 && cs > 2) ? mul(c, 1.15f) : c;  // rocks lit along the top
          for (int xx = 0; xx < cs; xx++) {
            const int x = cx * cs + xx;
            if (x < W) out[y * W + x] = toRGB(cc);
          }
        }
      }
    if (routeShown > 0) for (int k = G; k != S; k = par[k]) st[k] = 2;  // (back to searched)
    if (p.flag) {
      static const char* NAME[NALG] = {"A*", "DIJKSTRA", "BREADTH FIRST", "GREEDY"};
      const char* nm = NAME[alg];
      const int w = (int)strlen(nm) * 4 + 1;
      for (int y = 0; y < 7; y++)
        for (int x = 0; x < w + 1; x++) blendPx(out, W, H, x, y, {0, 0, 0}, 0.6f * fade);
      tinyText(out, W, H, 1, 1, nm, mul({230, 230, 230}, fade), 1.f);
    }
  }
};

}  // namespace fx

FX_REGISTER(pathfind, fx::effect<fx::Pathfinding>("pathfind", "Pathfinding")
    .group("computers", 65)
    .amount(0)
    .amount2(33)
    .flag(1)
    .amount3(0)
    .flag3(1)
    .cycleChoices(30)
    .card(R"card(tog2:'Show the name',tog4:'Diagonal moves',amt3:'Map',amt3Opts:['Grass, mud and water','Floor and walls'],cl:['Searched','Further','Furthest'],amt:'Search',amtOpts:['A*','Dijkstra','Breadth-first','Greedy best-first'],amt2:'Cell size',amt2Opts:['1 px','2 px','3 px','4 px'],pals:[['Rainbow','#9628dc','#28e6dc'],['Ocean','#143c8c','#8ce6f0'],['Ember','#780a0a','#ffc83c'],['Moss','#1e5a1e','#dcf078'],['Violet','#46148c','#ff8ce6'],['Neon','#ff00a0','#78ff3c'],['Mono','#3c3c46','#dcdce6'],['Blueprint','#143296','#aad2ff']])card"));
